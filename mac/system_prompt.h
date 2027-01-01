#pragma once
#import "platform.h"

namespace pt {
inline bool promptHost(NSString* bundle){
 static NSArray* ids=@[@"com.apple.tcc.AuthorizationPromptService",@"com.apple.SecurityAgent",
  @"com.apple.LocalAuthentication.UIAgent",@"com.apple.LocalAuthenticationRemoteService",
  @"com.apple.accessibility.universalAccessAuthWarn",@"com.apple.NetAuthAgent",@"com.apple.EscrowSecurityAlert"];
 return bundle&&[ids containsObject:bundle];
}
inline bool systemFront(NSString* bundle){
 return [bundle isEqualToString:@"com.apple.screencaptureui"]||
        [bundle isEqualToString:@"com.apple.loginwindow"]||promptHost(bundle);
}
inline bool visiblePrompt(NSArray* windows){
 static NSArray* hosts=@[@"AuthorizationPromptService",@"SecurityAgent",@"coreautha",
  @"LocalAuthenticationRemoteService",@"universalAccessAuthWarn",@"NetAuthAgent",
  @"EscrowSecurityAlert",@"UserNotificationCenter",@"CoreServicesUIAgent"];
 for(NSUInteger i=0;i<[windows count];i++){
  NSDictionary* w=[windows objectAtIndex:i];
  id alpha=[w objectForKey:(__bridge NSString*)kCGWindowAlpha];
  if(alpha&&[alpha doubleValue]<=0)continue;
  NSDictionary* r=[w objectForKey:(__bridge NSString*)kCGWindowBounds];
  if(!r||[[r objectForKey:@"Width"]doubleValue]<2||[[r objectForKey:@"Height"]doubleValue]<2)continue;
  NSString* owner=[w objectForKey:(__bridge NSString*)kCGWindowOwnerName];
  if(owner&&[hosts containsObject:owner])return true;
 }
 return false;
}
struct SystemPrompt {
 double nextScan=0;
 bool panel=false;
 void invalidate(){nextScan=0;}
 bool active(NSRunningApplication* front,double t){
  if(systemFront([front bundleIdentifier])){invalidate();return true;}
  if(t>=nextScan){
   nextScan=t+.12;
   NSArray* windows=(__bridge_transfer NSArray*)CGWindowListCopyWindowInfo(
      kCGWindowListOptionOnScreenOnly|kCGWindowListExcludeDesktopElements,0);
   if(windows)panel=visiblePrompt(windows);
  }
  return panel;
 }
};
}
