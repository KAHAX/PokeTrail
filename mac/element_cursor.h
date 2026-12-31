#pragma once
#ifndef PT_CROSS
#include <ApplicationServices/ApplicationServices.h>
#include <dispatch/dispatch.h>
#include <atomic>
#include <dlfcn.h>

namespace element_cursor {
// Accessibility hit testing can wait on another application. Keep it off the
// rendering thread and permit only one outstanding request.
class Inspector {
 using System = AXUIElementRef (*)();
 using Hit = AXError (*)(AXUIElementRef,float,float,AXUIElementRef*);
 using Attribute = AXError (*)(AXUIElementRef,CFStringRef,CFTypeRef*);
 using Timeout = AXError (*)(AXUIElementRef,float);
 using Trusted = Boolean (*)();
 using Prompt = Boolean (*)(CFDictionaryRef);
 void *library=nullptr;
 System system=nullptr;
 Hit hit=nullptr;
 Attribute attribute=nullptr;
 Timeout timeout=nullptr;
 Trusted trusted=nullptr;
 Prompt prompt=nullptr;
 dispatch_queue_t queue;
 std::atomic<bool> pending{false};
 std::atomic<int> role{0};
 std::atomic<double> sampledX{0},sampledY{0};
 // Inspect metadata only. Never fetch the text value or selected text.
 bool supports(AXUIElementRef element,CFStringRef key) {
  CFTypeRef value=nullptr;
  AXError error=attribute(element,key,&value);
  if(value)CFRelease(value);
  return error==kAXErrorSuccess;
 }
 int inspect(float x,float y) {
  AXUIElementRef root=system(),element=nullptr;
  if(!root) return 0;
  if(timeout) timeout(root,.12f);
  AXError error=hit(root,x,y,&element);
  CFRelease(root);
  int result=0;
  bool staticText=false, selectable=false, web=false, blocked=false;
  for(int depth=0;error==kAXErrorSuccess && element && depth<12;depth++) {
   CFTypeRef value=nullptr;
   if(attribute(element,CFSTR("AXRole"),&value)!=kAXErrorSuccess || !value) {
    if(value)CFRelease(value);
    break;
   }
   auto is=[&](CFStringRef role){return CFEqual(value,role);};
   if(is(CFSTR("AXLink"))) result=7;
   if(is(CFSTR("AXTextField")) || is(CFSTR("AXTextArea")) ||
      is(CFSTR("AXComboBox")) || is(CFSTR("AXTextEntryArea")) ||
      is(CFSTR("AXSearchField")) || is(CFSTR("AXSecureTextField"))) result=1;
   if(is(CFSTR("AXStaticText"))) {
    staticText=true;
    selectable |= supports(element,CFSTR("AXSelectedTextRange"));
    // WebKit and Chromium may expose text markers for static text
    // instead of the text-control selection range.
    selectable |= supports(element,CFSTR("AXStartTextMarker")) &&
                  supports(element,CFSTR("AXEndTextMarker"));
   }
   if(is(CFSTR("AXWebArea")))web=true;
   if(is(CFSTR("AXButton")) || is(CFSTR("AXCheckBox")) ||
      is(CFSTR("AXRadioButton")) || is(CFSTR("AXMenuItem")) ||
      is(CFSTR("AXPopUpButton")) || is(CFSTR("AXTab")))blocked=true;
   bool boundary=is(CFSTR("AXWindow")) || is(CFSTR("AXApplication"));
   CFRelease(value);
   if(result || blocked || boundary)break;
   CFTypeRef parent=nullptr;
   error=attribute(element,CFSTR("AXParent"),&parent);
   CFRelease(element);
   element=parent && CFGetTypeID(parent)==AXUIElementGetTypeID() ? (AXUIElementRef)parent : nullptr;
   if(parent && !element) CFRelease(parent);
  }
  if(element) CFRelease(element);
  if(result==7)return 7;
  if(blocked)return 0;
  return result ? result : staticText && selectable && web ? 1 :
         staticText && selectable ? 1 : 0;
 }
public:
 Inspector():queue(dispatch_queue_create("space.poketrail.cursor-inspection",DISPATCH_QUEUE_SERIAL)) {
  library=dlopen("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",RTLD_LAZY);
  if(!library) return;
  system=(System)dlsym(library,"AXUIElementCreateSystemWide");
  hit=(Hit)dlsym(library,"AXUIElementCopyElementAtPosition");
  attribute=(Attribute)dlsym(library,"AXUIElementCopyAttributeValue");
  timeout=(Timeout)dlsym(library,"AXUIElementSetMessagingTimeout");
  trusted=(Trusted)dlsym(library,"AXIsProcessTrusted");
  prompt=(Prompt)dlsym(library,"AXIsProcessTrustedWithOptions");
 }
 bool available() const {return system && hit && attribute && trusted && trusted();}
 void requestOnce() {
  if(available() || !prompt) return;
  // Prompt once per process. Ad-hoc builds can lose their previous grant
  // after rebuilding, so a preference from an older build is insufficient.
  static bool prompted=false;
  if(prompted) return;
  prompted=true;
  NSDictionary *options=@{(__bridge NSString*)CFSTR("AXTrustedCheckOptionPrompt"):@YES};
  prompt((__bridge CFDictionaryRef)options);
 }
 int sample(float x,float y) {
  if(!available()) {role.store(0);return 0;}
  if(!pending.exchange(true)) {
   dispatch_async(queue, ^{
    int found=inspect(x,y);
    sampledX.store(x);sampledY.store(y);role.store(found);pending.store(false);
   });
  }
  // Discard answers from a previously hovered control after a large move.
  if(std::abs(sampledX.load()-x)>18 || std::abs(sampledY.load()-y)>18) return 0;
  return role.load();
 }
};
// The queue may still have an outstanding request during app termination.
inline Inspector& inspector() {static Inspector *instance=new Inspector;return *instance;}
}
#else
namespace element_cursor {
struct Inspector {
 bool available()const{return false;}
 void requestOnce(){}
 int sample(float,float){return 0;}
};
inline Inspector& inspector(){static Inspector instance;return instance;}
}
#endif
