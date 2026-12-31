#pragma once
#import "platform.h"
#include "../engine/manifest.hpp"
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

// This is deliberately a native, unprivileged updater. Never run a script,
// accept a server-selected URL, change security settings or remove quarantine.
namespace pt::upgrade {
using namespace trail::releases;
inline bool authentic(const uint8_t* message,size_t size,const uint8_t* signature){
 constexpr auto der=hexBytes(publisherDER);
 NSData* pub=[NSData dataWithBytes:der.data() length:der.size()];
 NSDictionary* attributes=@{(__bridge id)kSecAttrKeyType:(__bridge id)kSecAttrKeyTypeRSA,
                             (__bridge id)kSecAttrKeyClass:(__bridge id)kSecAttrKeyClassPublic};
 SecKeyRef key=SecKeyCreateWithData((__bridge CFDataRef)pub,(__bridge CFDictionaryRef)attributes,nullptr);
 if(!key)return false;
 NSData* payload=[NSData dataWithBytes:message length:size];
 NSData* proof=[NSData dataWithBytes:signature length:signatureSize];
 bool ok=SecKeyVerifySignature(key,kSecKeyAlgorithmRSASignatureMessagePSSSHA256,
                         (__bridge CFDataRef)payload,(__bridge CFDataRef)proof,nullptr);
 CFRelease(key);return ok;
}
inline bool parseFeed(NSData* bytes,Release& result){
 return readFeed(static_cast<const uint8_t*>([bytes bytes]),[bytes length],result,authentic);
}
inline NSString* label(int v){return [NSString stringWithFormat:@"%d.%d.%d",v/1000000,v/1000%1000,v%1000];}
inline NSString* join(NSString* dir,NSString* name){return [dir stringByAppendingPathComponent:name];}
inline const char* path(NSString* s){return [s fileSystemRepresentation];}
inline NSString* installed(){return [[NSBundle mainBundle]bundlePath];}
inline bool directory(NSString* p,bool privateDir=false){
 struct stat st{};
 return p&&lstat(path(p),&st)==0&&S_ISDIR(st.st_mode)&&
        (!privateDir||(st.st_uid==getuid()&&(st.st_mode&077)==0));
}
inline NSData* bounded(NSString* file,size_t limit){
 struct stat st{};
 if(!file||lstat(path(file),&st)||!S_ISREG(st.st_mode)||st.st_size<=0||uint64_t(st.st_size)>limit)return nil;
 NSData* data=[NSData dataWithContentsOfFile:file];
 return [data length]==NSUInteger(st.st_size)?data:nil;
}
inline bool matches(NSData* data,const Package& package){
 Digest hash{};
 return package.size&&[data length]==package.size&&CC_SHA256([data bytes],package.size,hash.data())&&hash==package.hash;
}
inline bool tokenOK(const char* token){
 return token&&strlen(token)==32&&strspn(token,"0123456789abcdef")==32;
}
inline NSString* stage(NSString* token){
 auto target=installed();
 if(![[target lastPathComponent]isEqualToString:@"PokeTrail.app"]||!directory(target)||
    !tokenOK(path(token)))return nil;
 return join([target stringByDeletingLastPathComponent],[NSString stringWithFormat:@".PokeTrail-%@",token]);
}
inline void discard(NSString* dir){
 if(directory(dir,true))[[NSFileManager defaultManager]removeItemAtPath:dir error:nullptr];
}
inline bool marker(NSString* dir,NSString* name){
 int fd=open(path(join(dir,name)),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
 if(fd<0)return false;
 return close(fd)==0;
}
inline bool marked(NSString* dir,NSString* file){
 return access(path(join(dir,file)),F_OK)==0;
}
inline NSTask* launch(NSString* tool,NSArray* args){
 auto task=[NSTask new];
 [task setExecutableURL:[NSURL fileURLWithPath:tool]];[task setArguments:args];
 return [task launchAndReturnError:nullptr]?task:nil;
}
inline bool run(NSString* tool,NSArray* args){
 auto process=launch(tool,args);
 if(!process)return false;
 [process waitUntilExit];
 return [process terminationStatus]==0;
}
inline NSString* prepare(NSData* feed,NSData* data){
 Release release;
 if(!parseFeed(feed,release)||release.version<=current||!matches(data,release.mac))return nil;
 uint8_t random[16]{};arc4random_buf(random,sizeof(random));
 char identifier[33]{};
 for(int i=0;i<16;i++)snprintf(identifier+2*i,3,"%02x",unsigned(random[i]));
 auto token=[NSString stringWithUTF8String:identifier];
 auto dir=stage(token);
 if(!dir||mkdir(path(dir),0700)!=0)return nil;
 if([feed writeToFile:join(dir,@"release.bin") atomically:YES]&&
    [data writeToFile:join(dir,@"release.zip") atomically:YES]){
  // Use the already running version as the helper, outside of AppKit.
  auto helper=launch([[NSBundle mainBundle]executablePath],
                     @[@"--prepare-update",token,[NSString stringWithFormat:@"%d",getpid()]]);
  for(int i=0;helper&&[helper isRunning]&&i<1200;i++){
   if(marked(dir,@"ready"))return token;
   usleep(50000);
  }
 }
 discard(dir);return nil;
}
inline bool exchange(NSString* old,NSString* candidate){
 return renamex_np(path(old),path(candidate),RENAME_SWAP)==0;
}
inline bool runningAt(NSString* bundle){
 auto apps=[NSRunningApplication runningApplicationsWithBundleIdentifier:@"space.poketrail.cursor"];
 for(NSUInteger i=0;i<[apps count];++i){
  NSRunningApplication* app=[apps objectAtIndex:i];
  if([app processIdentifier]!=getpid()&&[[[app bundleURL]path]isEqualToString:bundle])return true;
 }
 return false;
}
inline int worker(NSString* token,pid_t parent){
 if(parent<=1||getppid()!=parent)return 10;
 char executable[4096]{};
 struct stat origin{},self{};
 if(proc_pidpath(parent,executable,sizeof(executable))<=0||stat(executable,&origin)||
    stat(path([[NSBundle mainBundle]executablePath]),&self)||
    origin.st_dev!=self.st_dev||origin.st_ino!=self.st_ino)return 10;
 auto dir=stage(token);
 if(!directory(dir,true)||marked(dir,@"ready")||marked(dir,@"commit"))return 11;
 auto original=installed(),candidate=join(dir,@"PokeTrail.app"),archive=join(dir,@"release.zip");
 Release release{};
 if(!parseFeed(bounded(join(dir,@"release.bin"),feedLimit),release)||release.version<=current||
    !matches(bounded(archive,release.mac.size),release.mac))return 12;
 if(!run(@"/usr/bin/ditto",@[@"-x",@"-k",archive,dir])||!directory(candidate)||
    !run(@"/usr/bin/codesign",@[@"--verify",@"--strict",candidate]))return 13;
 auto info=[NSDictionary dictionaryWithContentsOfFile:join(candidate,@"Contents/Info.plist")];
 if(![[info objectForKey:@"CFBundleIdentifier"]isEqualToString:@"space.poketrail.cursor"]||
    ![[info objectForKey:@"CFBundleShortVersionString"]isEqualToString:label(release.version)]||
    ![[info objectForKey:@"CFBundleExecutable"]isEqualToString:@"PokeTrail"]||
    !marker(dir,@"ready"))return 14;

 // Wait for explicit user-authorized commit and normal shutdown. Until this
 // point the original bundle and its login item have not been touched.
 for(int i=0;i<1200&&getppid()==parent;i++)usleep(50000);
 if(getppid()==parent||!marked(dir,@"commit")){
  discard(dir);return 15;
 }
 int flags=int(marked(dir,@"enabled"))+2*int(marked(dir,@"visible"));
 auto start=[&](bool rollback){
  return run(@"/usr/bin/open",@[@"-n",original,@"--args",rollback?@"--update-restored":@"--update-complete",
                     token,[NSString stringWithFormat:@"%d",flags]]);
 };
 bool changed=exchange(original,candidate);
 if(changed&&start(false)){
  for(int i=0;i<1200;i++){
   if(marked(dir,@"started")){discard(dir);return 0;}
   if(marked(dir,@"failed"))break;
   usleep(50000);
  }
  // Allow a failed application to release the login item. If Launch Services
  // blocked startup, restore the old bundle. Do not replace a running app.
  usleep(500000);
  if(marked(dir,@"started")){discard(dir);return 0;}
  if(runningAt(original))return 16;
 }
 if(changed&&!exchange(original,candidate))return 17; // preserve both bundles
 if(!start(true))return 18;
 for(int i=0;i<1200;i++){
  if(marked(dir,@"started")){discard(dir);return 0;}
  usleep(50000);
 }
 return 19;
}
inline int restartFlags=-1;
inline NSString* restartDir=nil;
inline bool restored=false;
inline void resume(const char* token,const char* flags,bool rollback){
 if(!tokenOK(token)||strlen(flags)!=1||flags[0]<'0'||flags[0]>'3')return;
 auto dir=stage([NSString stringWithUTF8String:token]);
 if(!directory(dir,true)||!marked(dir,@"commit"))return;
 restartFlags=flags[0]-'0';restartDir=dir;restored=rollback;
}
}

// Reject redirects, including redirects to another HTTPS host. Both resource
// URLs are constructed locally, exclusively from the authenticated version.
@interface PTUpdateDelegate:NSObject<NSURLSessionTaskDelegate>
@end
@implementation PTUpdateDelegate
-(void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task
 willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request
 completionHandler:(void (^)(NSURLRequest*))completion{completion(nil);}
@end
