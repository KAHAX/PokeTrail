#pragma once
#import "platform.h"
#include <dlfcn.h>

namespace pt {
struct CursorBackend {
 using Connection=int(*)();
 using Read=int(*)(int,int,CFStringRef,const void**);
 using Write=int(*)(int,int,CFStringRef,const void*);
 using DockOverride=void(*)(int,bool);
 Write write=nullptr;
 DockOverride setDock=nullptr;
 int connection=0;
 const void* original=nullptr;
 static CFStringRef key(){return (__bridge CFStringRef)@"SetsCursorInBackground";}

 bool enableBackground(){
  // Optional, connection-local WindowServer policy. Keep the foreground
  // path usable on systems without these private symbols.
  auto current=(Connection)dlsym(RTLD_DEFAULT,"CGSMainConnectionID");
  auto read=(Read)dlsym(RTLD_DEFAULT,"CGSCopyConnectionProperty");
  write=(Write)dlsym(RTLD_DEFAULT,"CGSSetConnectionProperty");
  if(!current||!read||!write)return false;
  connection=current();
  if(!connection||read(connection,connection,key(),&original)!=0)return false;
  if(write(connection,connection,key(),kCFBooleanTrue)==0){
   // This policy belongs to our connection, for the entire hide session.
   setDock=(DockOverride)dlsym(RTLD_DEFAULT,"CGSSetDockCursorOverride");
   if(!setDock)setDock=(DockOverride)dlsym(RTLD_DEFAULT,"SLSSetDockCursorOverride");
   if(setDock)setDock(connection,true);
   return true;
  }
  if(original)CFRelease(original);
  original=nullptr;
  return false;
 }
 void restoreBackground(){
  if(setDock){setDock(connection,false);setDock=nullptr;}
  write(connection,connection,key(),original?original:kCFBooleanFalse);
  if(original)CFRelease(original);
  original=nullptr;
 }
 bool hide(){return CGDisplayHideCursor(CGMainDisplayID())==0;}
 bool show(){return CGDisplayShowCursor(CGMainDisplayID())==0;}
 bool visible(){return CGCursorIsVisible()!=0;}
};
}
