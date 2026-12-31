#pragma once
#include "thumbnail.hpp"
namespace trail {
constexpr UINT StateChanged=WM_APP+12,CaptureFailed=WM_APP+13;
constexpr const wchar_t* dragClass=L"PokeTrail.V1.Overlay";
// Apply capture policy only to our transparent top-level companion.
// Earlier Windows builds interpret exclusion as an opaque rectangle.
inline bool captureExclusionAvailable(){
 OSVERSIONINFOEXW v{};v.dwOSVersionInfoSize=sizeof(v);v.dwBuildNumber=19041;
 return !!VerifyVersionInfoW(&v,VER_BUILDNUMBER,VerSetConditionMask(0,VER_BUILDNUMBER,VER_GREATER_EQUAL));
}
inline bool excludeCompanion(HWND overlay,bool exclude){
 if(exclude&&!captureExclusionAvailable())return false;
 DWORD wanted=exclude?WDA_EXCLUDEFROMCAPTURE:WDA_NONE;
 if(!SetWindowDisplayAffinity(overlay,wanted))return false;
 DWORD value=0;
 if(GetWindowDisplayAffinity(overlay,&value)&&value!=wanted){
  SetWindowDisplayAffinity(overlay,WDA_NONE);
  return false;
 }
 return true;
}
inline double monitorHz(HMONITOR monitor){
 MONITORINFOEXW mi{};mi.cbSize=sizeof mi;
 DEVMODEW dm{};dm.dmSize=sizeof dm;
 if(GetMonitorInfoW(monitor,&mi)&&EnumDisplaySettingsW(mi.szDevice,ENUM_CURRENT_SETTINGS,&dm)&&dm.dmDisplayFrequency>1)
  return clamp(double(dm.dmDisplayFrequency),60.,240.);
 return 120.;
}
// A foreground app may explicitly capture/hide the pointer in a game
// or presentation. Ordinary typing and shell hand-offs only temporarily
// hide the system shape. Neither changes the pointer's screen position.
inline bool immersiveCursor(POINT pt,HWND previous=nullptr,bool wasText=false){
 RECT bounds{},clip{};MONITORINFO mon{sizeof(mon)};
 auto window=GetForegroundWindow();
 if(GetClipCursor(&clip)&&(clip.right-clip.left<=2||clip.bottom-clip.top<=2))return true;
 if(!window||!GetWindowRect(window,&bounds)||!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon))return false;
 const RECT& r=mon.rcMonitor;
 if(bounds.left>r.left||bounds.top>r.top||bounds.right<r.right||bounds.bottom<r.bottom||
    (GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION))return false;
 // Windows can switch focus to a monitor-sized shell window while an
 // Explorer menu opens. This is not immersive mouse capture.
 wchar_t klass[64]{};
 if(window==GetShellWindow()||(GetClassNameW(window,klass,64)&&
    (!wcscmp(klass,L"WorkerW")||!wcscmp(klass,L"Progman")||!wcscmp(klass,L"Shell_TrayWnd")||
     !wcscmp(klass,L"Shell_SecondaryTrayWnd")||!wcscmp(klass,L"CabinetWClass"))))return false;
 // Full-screen editors can hide the OS cursor for the entire time the
 // user types. Keep the I-beam in its own window, never across an app
 // switch or a pointer lock. A native edit may also have the mouse
 // parked outside its text area. No keyboard monitoring is needed.
 if(window==previous){
  if(wasText)return false;
  GUITHREADINFO info{sizeof(info)};
  if(GetGUIThreadInfo(0,&info)&&info.hwndCaret)return false;
 }
 return true;
}
struct CursorSample {
 HCURSOR last=nullptr;
 HWND lastWindow=nullptr;
 double seen=0,textUntil=0,pointAt=-1;
 bool defer=false;
 bool sample(double now,POINT& pos,HCURSOR& shape,bool& hidden){
  defer=false;
  CURSORINFO info{sizeof(info)};
  bool ok=!!GetCursorInfo(&info);
  if(ok&&(info.flags&CURSOR_SUPPRESSED)){*this={};return false;}
  hidden=!(ok&&info.hCursor&&(info.flags&CURSOR_SHOWING));
  // A shell hand-off can supply a role from an older mouse event. Don't
  // jump to its ptScreenPos or reset the pet. Briefly keep the last front
  // buffer, but never do this for touch or an inaccessible input desktop.
  if(!GetCursorPos(&pos)){
   if(!hidden&&last&&now-pointAt<=.05){defer=true;return false;}
   *this={};return false;
  }
  pointAt=now;
  if(!hidden){
   HWND active=GetForegroundWindow();
   if(active!=lastWindow)textUntil=0;
   seen=now;lastWindow=active;last=shape=info.hCursor;
   if(last==LoadCursorW(nullptr,IDC_IBEAM))textUntil=now+.112;
   else if(last!=LoadCursorW(nullptr,IDC_ARROW)&&last!=LoadCursorW(nullptr,IDC_HAND))textUntil=0;
   return true;
  }
  if(!last)return false;
  // A text editor can report one arrow frame immediately before hiding
  // its pointer on a key repeat. Carry the I-beam through that gap.
  if(textUntil>seen&&lastWindow==GetForegroundWindow())last=LoadCursorW(nullptr,IDC_IBEAM);
  if(now-seen>.24&&immersiveCursor(pos,lastWindow,last==LoadCursorW(nullptr,IDC_IBEAM)))return false;
  shape=last;return true;
 }
};
// Keep the physical window and its contents in the same coordinate
// system across role changes. Recentring a fixed window only when the
// pet crosses its rim used to move the HWND by tens of pixels in one
// frame and move the ink by the opposite amount. Instead, both endpoints
// contribute continuously. Leave enough room for both close-up poses
// and the full running stride so ordinary motion never reallocates a DIB.
struct Region {
 int x=0,y=0,w=0,h=0;
 double smallerAt=0;
 void update(const Pet& m,float scale,double now){
  auto r=m.bounds(false);
  int left=int(floor(r.left*scale))-3,top=int(floor(r.top*scale))-3;
  int right=int(ceil(r.right*scale))+3,bottom=int(ceil(r.bottom*scale))+3;
  // Up to four body lengths of separation, one body envelope,
  // the 18/14 px margins in Pet::bounds and a guard on both sides.
  // Reserve the full gap range once. A slider step or a button press
  // must not move the window origin by half a tile.
  float half=((4.f+1.32f)*m.drawSize()+32.f+MaxDistance)*scale*.5f+3;
  int reserve=int(ceil(half*2));
  int ww=(max(reserve,right-left)+31)&~31,hh=(max(reserve,bottom-top)+31)&~31;
  if(ww>w||hh>h){w=max(w,ww);h=max(h,hh);smallerAt=now;}
  if(ww<w||hh<h){
   if(now-smallerAt>.85){w=ww;h=hh;smallerAt=now;}
  }else smallerAt=now;
  V center=(m.anchor+m.tip)*(.5f*scale);
  // An extra strip used by a fast flick must not shift the origin by
  // half a tile as the backing store grows/shrinks.
  x=clamp(int(round(center.x-half)),min(left,right-reserve),left);
  y=clamp(int(round(center.y-half)),min(top,bottom-reserve),top);
 }
 // A click can be hundreds of pixels behind the mouse during a drag.
 // Never position the HWND from a departing mark. Fade each one at
 // its original click point before reaching the edge, even on reversals.
 void fadeMarks(Pet& m,float scale)const{
  for(auto& mark:m.sparks){
   V t=mark.p*scale-V{float(x),float(y)};
   float room=min(min(t.x,w-t.x),min(t.y,h-t.y))/scale;
   mark.visibility=min(mark.visibility,smooth(33.f,75.f,room));
  }
 }
};
struct MouseEvent {Event id;float data;POINT p;bool located;};
// Only reorder our own surface for an actual overlap. Looking up the
// window under the pointer misses tooltips over the pet and frequently
// returns the taskbar even when our entire overlay is already in front.
struct WindowsAbove {
 HWND current;
 int budget=48;
 bool next(HWND& h,RECT& bounds){
  while(budget-- > 0){
   HWND other=GetWindow(current,GW_HWNDPREV);
   if(!other||other==current)break;
   current=other;
   if(!IsWindowVisible(other)||IsIconic(other))continue;
   if(!(GetWindowLongPtrW(other,GWL_EXSTYLE)&WS_EX_TOPMOST))continue;
   if(GetWindowRect(other,&bounds)){h=other;return true;}
  }
  return false;
 }
 bool cloaked(HWND h)const{
  DWORD hidden=0;
  return SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&hidden,sizeof hidden))&&hidden!=0;
 }
};
struct LayerOrder {
 // Some system surfaces always stay above application windows. Request
 // placement once per encounter, never fight these windows on a timer.
 array<HWND,12> tried{};
 template<class List> bool check(List list,const RECT& pet,const RECT& pin){
  array<HWND,12> next{};size_t n=0;
  bool refresh=false;HWND h;
  RECT r{},part{};
  while(n<next.size()&&list.next(h,r)){
   if(r.right-r.left<=1||r.bottom-r.top<=1)continue;
   // Reused shell tooltip HWNDs can move away and re-enter. Remember
   // only windows still near the front of the pet, with hysteresis.
   bool known=std::find(tried.begin(),tried.end(),h)!=tried.end();
   if(known)InflateRect(&r,12,12);
   if(!IntersectRect(&part,&r,&pet)&&!IntersectRect(&part,&r,&pin))continue;
   if(known){
    next[n++]=h;continue;
   }
   if(list.cloaked(h))continue;
   next[n++]=h;refresh=true;
  }
  tried=next;return refresh;
 }
 bool covered(HWND layer,const Pet& m,float scale){
  auto pixels=[&](V p,R box)->RECT{
   return {LONG(floor((p.x+box.left)*scale)),LONG(floor((p.y+box.top)*scale)),
           LONG(ceil((p.x+box.right)*scale)),LONG(ceil((p.y+box.bottom)*scale))};
  };
  RECT pin=m.cfg.keep?RECT{}:pixels(m.tip,around(V{},13.f));
  RECT pet=pixels(m.placed,m.body.outlineBox);
  // Repair before the first covered frame, not after the body vanishes.
  int margin=int(ceil(8*scale));InflateRect(&pet,margin,margin);
  return check(WindowsAbove{layer},pet,pin);
 }
};
// Draw a whole frame off to the side before publishing it. Neither a
// contour change nor a resize can clear the last published surface.
struct DesktopFrames {
 struct Frame {
  Paint paint;
  Surface surface;
  void ensure(int w,int h){
   if(w!=surface.w||h!=surface.h)surface.create(paint,w,h);
  }
 };
 Frame pair[2];
 int next=0;
 Surface& draw(Pet& m,const Region& region,float scale,bool privateCursor){
  auto& frame=pair[next];
  frame.ensure(region.w,region.h);
  auto& g=frame.paint;
  g.begin(scale,.5f-float(region.x),.5f-float(region.y));g.clear();
  region.fadeMarks(m,scale);
  m.paint(g,privateCursor);check(g.end());
  next^=1;
  return frame.surface;
 }
};
class Desktop {
 HWND owner=nullptr,layer=nullptr;
 std::thread thread;
 std::mutex mutex;
 Handle changed{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
 std::atomic<bool> want=false,ending=false;
 // Session only. Never persist or transfer the recording override.
 std::atomic<int> recording{-1}; // unsupported, excluded (0), allowed (1)
 std::atomic<bool> changeRecording{false};
 Settings desired;
 bool shown=false,registered=false,moved=false;
 std::deque<MouseEvent> input;
 static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
  auto* that=reinterpret_cast<Desktop*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
  if(msg==WM_NCCREATE){
   that=(Desktop*)((CREATESTRUCT*)l)->lpCreateParams;
   SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)that);
  }
  if(msg==WM_NCHITTEST)return HTTRANSPARENT;
  if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
  if(msg==WM_ERASEBKGND)return 1;
  if(msg==WM_INPUT&&that)that->readInput((HRAWINPUT)l);
  if(msg==WM_CLOSE&&that){that->want=false;SetEvent(that->changed);return 0;}
  return DefWindowProcW(hwnd,msg,w,l);
 }
 bool raw(bool enable){
  RAWINPUTDEVICE r={0x01,0x02,DWORD(enable?RIDEV_INPUTSINK:RIDEV_REMOVE),enable?layer:nullptr};
  auto ok=RegisterRawInputDevices(&r,1,sizeof(r));registered=enable&&ok;
  return !!ok;
 }
 void readInput(HRAWINPUT h){
  RAWINPUT packet={};UINT n=sizeof packet;
  if(GetRawInputData(h,RID_INPUT,&packet,&n,sizeof(RAWINPUTHEADER))==UINT(-1)||packet.header.dwType!=RIM_TYPEMOUSE)return;
  auto& mouse=packet.data.mouse;
  if(mouse.lLastX||mouse.lLastY)moved=true;
  USHORT f=mouse.usButtonFlags;if(!f)return;
  POINT p{};bool located=!!GetCursorPos(&p);
  auto push=[&](Event id,float value=0){if(input.size()<96)input.push_back({id,value,p,located});};
  bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
  if(f&RI_MOUSE_LEFT_BUTTON_DOWN)push(swapped?Event::Right:Event::Down);
  if(f&RI_MOUSE_RIGHT_BUTTON_DOWN)push(swapped?Event::Down:Event::Right);
  if(f&RI_MOUSE_MIDDLE_BUTTON_DOWN)push(Event::Middle);
  if(f&RI_MOUSE_MIDDLE_BUTTON_UP)push(Event::MiddleUp);
  if(f&RI_MOUSE_LEFT_BUTTON_UP)push(swapped?Event::RightUp:Event::Up);
  if(f&RI_MOUSE_RIGHT_BUTTON_UP)push(swapped?Event::Up:Event::RightUp);
  if(f&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL))push(Event::Wheel,short(mouse.usButtonData)/120.f);
 }
 void hide(){
  if(shown){ShowWindow(layer,SW_HIDE);shown=false;}
 }
 void notify(bool enabled,bool kept=false,int error=0)const{
  if(owner)PostMessageW(owner,StateChanged,WPARAM(enabled),LPARAM(error*2+int(kept)));
 }
 void open(){
  WNDCLASSEXW wc={sizeof(wc)};
  wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.lpszClassName=dragClass;
  RegisterClassExW(&wc);
  DWORD ex=WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;
  layer=CreateWindowExW(ex,dragClass,L"PokéTrail",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,this);
  if(!layer)throw std::runtime_error("Overlay creation failed");
  // Let Explorer preview other windows, but never fade the companion
  // to glass along with ordinary desktop windows during that preview.
  keepDuringPeek(layer);
  if(excludeCompanion(layer,true))recording=0;
 }
 void present(Surface& s,const Region& r,bool refresh,bool native=false){
  POINT src{0,0},where{r.x,r.y};SIZE size{s.w,s.h};
  BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(native?0:255),AC_SRC_ALPHA};
  constexpr UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_NOSENDCHANGING;
  if(shown&&refresh)SetWindowPos(layer,HWND_TOPMOST,0,0,0,0,flags);
  if(!UpdateLayeredWindow(layer,nullptr,&where,&size,s.dc,&src,0,&blend,ULW_ALPHA))throw std::runtime_error("Cannot present");
  if(!shown&&SetWindowPos(layer,HWND_TOPMOST,0,0,0,0,flags|SWP_SHOWWINDOW))shown=true;
 }
 void dispatch(){
  MSG msg{};int n=0;
  while(n++<512&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
   if(msg.message==WM_QUIT){ending=true;break;}
   TranslateMessage(&msg);DispatchMessageW(&msg);
  }
 }
 void run(){
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  try{
   open();
   loop();
  }catch(...){want=false;notify(false,false,3);}
  if(registered)raw(false);
  if(layer)DestroyWindow(layer);
  UnregisterClassW(dragClass,GetModuleHandleW(nullptr));
  CoUninitialize();
 }
 void loop(){
  PointerLease lease;
  Handle timer=preciseTimer();
  std::unique_ptr<DesktopFrames> frames;
  Pet m;m.dizzy.turns.dice=uint32_t(uint64_t(seconds()*1.e7));
  m.dblTime=clamp(GetDoubleClickTime()*.001f,.2f,.81f);
  Region region;
  bool enabled=false,kept=false,prevKeep=false;
  int pinTheme=-1;
  double metricsAt=0;
  bool lkey=false,rkey=false,mkey=false,suspend=true;
  HMONITOR monitor=nullptr;
  float scale=1,rate=120;
  double last=seconds(),due=0,beat=0;
  CursorSample cursor;
  LayerOrder order;
  TaskPreview preview;
  PreviewCursor front;
  bool transferred=false;
  bool sleepMode=false;
  auto report=[&](bool active,bool keep=false,int error=0){
   notify(active,keep,lease.restoreError()?5:error);
  };
  auto stop=[&](){
   input.clear();hide();if(registered)raw(false);lease.release();enabled=false;
   suspend=true;cursor={};order={};preview={};front.reset();transferred=false;report(false);
  };
  auto keys=[&](int i){return (GetAsyncKeyState(i)&0x8000)!=0;};
  auto setKeeps=[&](){
   front.reset();
   prevKeep=m.cfg.keep;pinTheme=m.cfg.theme;
   if(prevKeep){lease.release();kept=true;}else kept=!lease.acquire(m.cfg.colors());
   m.cfg.keep=kept;
  };
  auto leavePreview=[&](){
   front.reset();
   if(!lease.finishPreview()){
    lease.release();kept=true;m.cfg.keep=true;report(true,true,4);
   }
  };
  while(!ending){
   dispatch();if(ending)break;
   bool dirty=WaitForSingleObject(changed,0)==WAIT_OBJECT_0;
   if(changeRecording.exchange(false)&&recording>=0){
    bool exclude=recording==1;
    if(excludeCompanion(layer,exclude))recording=exclude?0:1;
    else if(owner)PostMessageW(owner,CaptureFailed,0,0);
   }
   if(!want){
    if(enabled)stop();
    if(ending)break;
    HANDLE wake[]={changed};
    MsgWaitForMultipleObjectsEx(1,wake,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    continue;
   }
   if(!enabled||dirty){
    std::lock_guard<std::mutex> lock(mutex);m.cfg=desired;
   }
   if(!enabled){
    try{
     if(!frames)frames=std::make_unique<DesktopFrames>();
     for(auto& f:frames->pair)f.ensure(192,192);
     region=Region{};raw(true);setKeeps();enabled=true;report(true,kept,!registered?2:0);suspend=true;due=0;
    }catch(...){stop();frames.reset();want=false;report(false,false,1);continue;}
   }else if(dirty&&(m.cfg.keep!=prevKeep||(!kept&&m.cfg.theme!=pinTheme))){
    setKeeps();report(true,kept);
   }else m.cfg.keep=kept;
   double now=seconds();
   if(now<due&&!dirty&&(input.empty()||cursor.defer)&&!sleepMode){
    double dt=due-now;
    if(timer.h){
     armTimer(timer,dt);HANDLE wait[]={timer,changed};
     auto code=MsgWaitForMultipleObjectsEx(2,wait,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
     if(code==WAIT_OBJECT_0+1)SetEvent(changed);
    }else MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ceil(dt*1000)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    continue;
   }
   if(now<due&&sleepMode&&!moved&&input.empty()&&!dirty){
    HANDLE handle[]={changed};
    DWORD code=MsgWaitForMultipleObjectsEx(1,handle,DWORD(ceil((due-now)*1000)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    if(code==WAIT_OBJECT_0)SetEvent(changed);
    if(code!=WAIT_OBJECT_0+1)continue;
    dispatch();now=seconds();
   }
   if(!want||ending)continue;
   moved=false;
   if(now-beat>.85){
    beat=now;
    if(!lease.safe()){lease.release();kept=true;m.cfg.keep=true;report(true,true,4);}
   }
   POINT pos{};HCURSOR shape=nullptr;bool hidden=false;
   bool good=cursor.sample(now,pos,shape,hidden);
   if(!good&&cursor.defer){
    due=now+1./rate;sleepMode=false;continue;
   }
   // Crossing our own panel, a popup or a child control is not a
   // suspension. The same Pet owns the on-screen pose across all of them.
   bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
   bool lb=keys(swapped?VK_RBUTTON:VK_LBUTTON),rb=keys(swapped?VK_LBUTTON:VK_RBUTTON),mb=keys(VK_MBUTTON);
   if(!good){
    leavePreview();
    transferred=false;
    hide();order={};preview={};input.clear();suspend=true;lkey=lb;rkey=rb;mkey=mb;
    due=now+.055;sleepMode=true;continue;
   }
   auto mon=MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST);
   if(mon!=monitor||now>=metricsAt){
    if(mon!=monitor)preview={};
    metricsAt=now+2.25;
    monitor=mon;MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);
    UINT dx=96,dy=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy);
    float k=clamp(dx/96.f,.83f,4.f);
    if(abs(k-scale)>.05f){suspend=true;scale=k;preview={};}
    auto& r=mi.rcMonitor;m.screen={r.left/scale,r.top/scale,r.right/scale,r.bottom/scale};
    preview.monitor(r,mi.rcWork);
    rate=float(monitorHz(mon));
   }
   bool link=shape==LoadCursorW(nullptr,IDC_HAND);
   bool classic=shape==LoadCursorW(nullptr,IDC_ARROW);
   bool busy=shape==LoadCursorW(nullptr,IDC_WAIT)||shape==LoadCursorW(nullptr,IDC_APPSTARTING);
   bool text=shape==LoadCursorW(nullptr,IDC_IBEAM);
   Pin edge=systemEdge(shape);
   bool precise=text||resizePin(edge);
   if(!classic&&!link&&!busy&&!precise){
    for(auto id:{IDC_CROSS,IDC_NO,IDC_UPARROW})
     if(shape==LoadCursorW(nullptr,id)){precise=true;break;}
   }
   // An application-specific cursor controls only who draws the tip.
   // It must never change the grip offset or the saved pointer mode.
   bool privateCursor=!classic&&!link&&!busy&&!text&&!resizePin(edge);
   V p={pos.x/scale,pos.y/scale};
   if(suspend){
    m.rebase(p,lb);suspend=false;last=now-1.0/rate;input.clear();lkey=lb;rkey=rb;mkey=mb;
   }
   // Resume the same pose after a slow app switch. Only an explicit
   // suspension, device change or teleport should recenter the pet.
   float elapsed=min(.05f,float(now-last));last=now;
   m.advance(p,elapsed,link,precise,busy,text,edge);
   bool seenL=false,seenR=false,seenM=false;
   while(!input.empty()){
    auto event=input.front();input.pop_front();
    if(event.id==Event::Down||event.id==Event::Up)seenL=true;
    if(event.id==Event::Right||event.id==Event::RightUp)seenR=true;
    if(event.id==Event::Middle||event.id==Event::MiddleUp)seenM=true;
    V q={event.p.x/scale,event.p.y/scale};
    m.eventAt(event.id,event.data,event.located&&(q-p).len2()<sq(330)?q:p);
   }
   if(!seenL&&lb!=lkey&&lb!=m.down)m.event(lb?Event::Down:Event::Up);
   if(!seenR&&rb!=rkey&&rb!=m.rightDown)m.event(rb?Event::Right:Event::RightUp);
   if(!seenM&&mb!=mkey)m.event(mb?Event::Middle:Event::MiddleUp);
   if(!mb&&m.middleDown&&m.midAge>.105f)m.event(Event::MiddleUp);
   if(!lb&&m.down&&m.held>.105f)m.event(Event::Up);
   if(!rb&&m.rightDown&&m.rightAge>.105f)m.event(Event::RightUp);
   lkey=lb;rkey=rb;mkey=mb;
   try{
    region.update(m,scale,now);
    Surface& frame=frames->draw(m,region,scale,privateCursor);
    // Measure the painted body, not last frame's pivot. The dot can be
    // on a resize border or text while a foot is still over the strip.
    int role=-1;
    if(lease.inUse()&&!hidden&&preview.sample(m,scale,now)&&!privateCursor){
     if(classic)role=0;
     else if(link)role=1;
     else if(text)role=2;
     else for(int i=3;i<cursorRoles;i++)if(systemShape(i)==shape){role=i;break;}
    }
    bool native=role>=0&&front.compose(lease,frame,pos.x-region.x,pos.y-region.y,role,now);
    if(!kept&&!lease.inUse()){kept=true;m.cfg.keep=true;report(true,true,4);}
    // One visible copy. Leave the normal HWND alive but transparent
    // behind the preview. Continue simulating from exactly the same pose.
    if(!native||!transferred||!shown)
     present(frame,region,!native&&shown&&order.covered(layer,m,scale),native);
    // On exit put the fully drawn window back before retiring the
    // cursor. On entry the complete cursor was already published above.
    if(role<0)leavePreview();
    transferred=native;
   }catch(...){
    stop();frames.reset();want=false;report(false,false,3);continue;
   }
   sleepMode=m.idle>1.10f&&!m.down&&!m.rightDown&&!m.middleDown&&input.empty()
             &&!m.activeDetail()&&!m.letter.changing()&&!m.wheel.active()&&!m.path.movingHome
             &&m.anim.type==Act::None&&m.pace<.012f&&abs(m.path.yaw.v)<.12f;
   float fps=!sleepMode?rate:min(rate,m.nap>1.6f?30.f:60.f);
   double span=1.0/fps;
   due=(abs(due-now)<span*.46?due:now)+span;
  }
  hide();if(registered)raw(false);lease.release();
 }
public:
 Desktop()=default;
 int recordingMode()const{return recording.load();}
 void toggleRecording(){changeRecording=true;SetEvent(changed);}
 void start(HWND parent){owner=parent;thread=std::thread([this]{run();});}
 void configure(const Settings& s){
  {std::lock_guard<std::mutex> lock(mutex);desired=s;}
  SetEvent(changed);
 }
 void enable(bool active){want=active;SetEvent(changed);}
 bool requested()const{return want;}
 void shutdown(){ending=true;SetEvent(changed);if(thread.joinable())thread.join();}
 ~Desktop(){shutdown();}
};
}
