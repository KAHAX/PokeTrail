#pragma once

// A separate process owns the hide count. Closing its input pipe, including
// when the parent crashes, makes it restore the cursor before it exits.
#ifndef PT_CROSS
#include <dlfcn.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern char **environ;

namespace cursor_guard {
using Connection = int (*)();
using Property = int (*)(int, int, CFStringRef, CFTypeRef);

inline double monotonicSeconds() {
 timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);
 return t.tv_sec+t.tv_nsec*1e-9;
}
inline int serve() {
 [NSApplication sharedApplication];
 [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
 void *lib=dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight",RTLD_LAZY);
 auto connection=lib ? (Connection)dlsym(lib,"CGSMainConnectionID") : nullptr;
 auto property=lib ? (Property)dlsym(lib,"CGSSetConnectionProperty") : nullptr;
 int conn=connection ? connection() : 0;
 bool configured=connection && property && property(conn,conn,CFSTR("SetsCursorInBackground"),kCFBooleanTrue)==0;
 bool ownsHide=configured && CGDisplayHideCursor(kCGDirectMainDisplay)==kCGErrorSuccess;
 using ConnectionCursor = int (*)(int);
 auto hide=lib ? (ConnectionCursor)dlsym(lib,"SLSHideCursor") : nullptr;
 auto show=lib ? (ConnectionCursor)dlsym(lib,"SLSShowCursor") : nullptr;
 if(lib && (!hide || !show)) {
  hide=(ConnectionCursor)dlsym(lib,"CGSHideCursor");
  show=(ConnectionCursor)dlsym(lib,"CGSShowCursor");
 }
 bool connectionHidden=ownsHide && hide && show && hide(conn)==0;

 if(ownsHide)
  [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.15]];
 char result=ownsHide && !CGCursorIsVisible() ? (connectionHidden ? 'C' : 'H') : 'F';
 // If the parent has already gone away, SIGPIPE must not interrupt cleanup.
 signal(SIGPIPE,SIG_IGN);
 bool sent=write(STDOUT_FILENO,&result,1)==1;
 if(result!='F' && sent) {
  pollfd input{STDIN_FILENO,POLLIN|POLLHUP,0};
  double fastUntil=0;
  for(;;) {
   // Some foreground apps reset cursor visibility on mouse-down or when
   // their field editor becomes key. Keep ownership of the hide count in
   // this process and reapply it promptly when WindowServer shows it.
   int n=poll(&input,1,monotonicSeconds()<fastUntil ? 16 : 80);
   if(n<0 && errno==EINTR) continue;
   if(n<0 || (input.revents&(POLLHUP|POLLERR|POLLNVAL))) break;
   if(n>0 && (input.revents&POLLIN)) {
    char c;
    if(read(STDIN_FILENO,&c,1)<=0) break;
    if(c=='R')fastUntil=monotonicSeconds()+.8;
   }
   if(ownsHide && CGCursorIsVisible()) {
    if(connectionHidden) {
     if(show(conn)==0)connectionHidden=false;
     if(!connectionHidden)connectionHidden=hide(conn)==0;
    }
    CGDisplayShowCursor(kCGDirectMainDisplay);
    ownsHide=false;
    property(conn,conn,CFSTR("SetsCursorInBackground"),kCFBooleanTrue);
    ownsHide=CGDisplayHideCursor(kCGDirectMainDisplay)==kCGErrorSuccess;
    if(!ownsHide) break;
   }
  }
 }
 if(connectionHidden)show(conn);
 if(ownsHide) CGDisplayShowCursor(kCGDirectMainDisplay);
 if(configured) property(conn,conn,CFSTR("SetsCursorInBackground"),kCFBooleanFalse);
 if(lib) dlclose(lib);
 return result!='F' ? 0 : 1;
}

class Client {
 int input=-1;
 pid_t child=-1;
public:
 bool start() {
  if(child>0) return alive();
  uint32_t size=0;
  _NSGetExecutablePath(nullptr,&size);
  char path[4096];
  if(size>sizeof(path) || _NSGetExecutablePath(path,&size)!=0) return false;
  int commands[2],reply[2];
  if(pipe(commands)!=0) return false;
  if(pipe(reply)!=0) {close(commands[0]);close(commands[1]);return false;}
  for(int fd:{commands[0],commands[1],reply[0],reply[1]}) fcntl(fd,F_SETFD,FD_CLOEXEC);
  posix_spawn_file_actions_t actions;
  if(posix_spawn_file_actions_init(&actions)!=0) {
   close(commands[0]);close(commands[1]);close(reply[0]);close(reply[1]);return false;
  }
  int err=posix_spawn_file_actions_adddup2(&actions,commands[0],STDIN_FILENO);
  if(!err) err=posix_spawn_file_actions_adddup2(&actions,reply[1],STDOUT_FILENO);
  char flag[]="--cursor-guard";
  char *args[]={path,flag,nullptr};
  pid_t pid=-1;
  if(!err) err=posix_spawn(&pid,path,&actions,nullptr,args,environ);
  posix_spawn_file_actions_destroy(&actions);
  close(commands[0]);close(reply[1]);
  if(err) {close(commands[1]);close(reply[0]);return false;}
  input=commands[1];child=pid;
  fcntl(input,F_SETNOSIGPIPE,1);
  int flags=fcntl(input,F_GETFL);
  if(flags>=0)fcntl(input,F_SETFL,flags|O_NONBLOCK);
  pollfd response{reply[0],POLLIN|POLLHUP,0};
  int ready;
  do {ready=poll(&response,1,3000);} while(ready<0 && errno==EINTR);
  char result=0;
  if(ready>0 && (response.revents&POLLIN)) read(reply[0],&result,1);
  close(reply[0]);
  if(result!='H' && result!='C') {stop();return false;}
  return true;
 }
 void refresh() {
  // A missed notification is harmless because the guard also polls.
  if(input>=0) {char command='R';(void)write(input,&command,1);}
 }
 bool alive() {
  if(child<=0) return false;
  int status;
  pid_t result=waitpid(child,&status,WNOHANG);
  if(result==child || (result<0 && errno==ECHILD)) {
   child=-1;
   if(input>=0) close(input);
   input=-1;
   return false;
  }
  return true;
 }
 void stop() {
  if(input>=0) {close(input);input=-1;}
  if(child>0) {
   int status;
   while(waitpid(child,&status,0)<0 && errno==EINTR) {}
   child=-1;
  }
 }
 ~Client() {stop();}
};
}
#else
// The Windows cross-build uses the public cursor API.
namespace cursor_guard {
inline int serve() {return 1;}
class Client {
 bool owned=false;
public:
 bool start(){if(!owned) owned=CGDisplayHideCursor(CGMainDisplayID())==0;return owned;}
 bool alive(){return owned;}
 void refresh(){}
 void stop(){if(owned){CGDisplayShowCursor(CGMainDisplayID());owned=false;}}
};
}
#endif
