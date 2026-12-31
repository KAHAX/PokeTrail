#pragma once
#include "pointer.hpp"
namespace trail {
constexpr UINT StateChanged=WM_APP+12;
constexpr const wchar_t* dragClass=L"PokeTrail.V1.Overlay";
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
 double seen=0;
 bool sample(double now,POINT& pos,HCURSOR& shape,bool& hidden){
  CURSORINFO info{sizeof(info)};
  bool ok=!!GetCursorInfo(&info);
  if(ok&&(info.flags&CURSOR_SUPPRESSED)){last=nullptr;lastWindow=nullptr;return false;}
  hidden=!(ok&&info.hCursor&&(info.flags&CURSOR_SHOWING));
  if(!hidden){
   seen=now;lastWindow=GetForegroundWindow();last=shape=info.hCursor;pos=info.ptScreenPos;return true;
  }
  // GetCursorPos also fails on an inaccessible input desktop. Never
  // synthesize a position or reuse coordinates from the last desktop.
  if(!last||!GetCursorPos(&pos)){last=nullptr;lastWindow=nullptr;return false;}
  if(now-seen>.24&&immersiveCursor(pos,lastWindow,last==LoadCursorW(nullptr,IDC_IBEAM)))return false;
  shape=last;return true;
 }
};
struct Region {
 int x=0,y=0,w=0,h=0;
 double smallerAt=0;
 void update(R r,float scale,double now){
  int left=int(floor(r.left*scale))-3,top=int(floor(r.top*scale))-3;
  int right=int(ceilf(r.right*scale))+3,bottom=int(ceilf(r.bottom*scale))+3;
  int reserve=int(ceilf(160*scale));
  int width=max(reserve,right-left),height=max(reserve,bottom-top);
  int ww=(width+63)&~63,hh=(height+63)&~63;
  if(ww>w||hh>h){w=max(w,ww);h=max(h,hh);smallerAt=now;}
  if(w*h>=ww*hh*1.46f){
   if(now-smallerAt>.44){w=ww;h=hh;smallerAt=now;}
  }else smallerAt=now;
  x=(left+right-w)/2;y=(top+bottom-h)/2;
 }
};
struct MouseEvent {Event id;float data;POINT p;};
class Desktop {
 HWND owner=nullptr,layer=nullptr;
 std::thread thread;
 std::mutex mutex;
 Handle changed{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
 std::atomic<bool> want=false,ending=false;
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
  POINT p{};GetCursorPos(&p);
  auto push=[&](Event id,float value=0){if(input.size()<96)input.push_back({id,value,p});};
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
 }
 void present(Surface& s,const Region& r,bool refresh){
  POINT src{0,0},where{r.x,r.y};SIZE size{s.w,s.h};
  BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  if(!UpdateLayeredWindow(layer,nullptr,&where,&size,s.dc,&src,0,&blend,ULW_ALPHA))throw std::runtime_error("Cannot present");
  if(!shown||refresh){
   SetWindowPos(layer,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE|SWP_NOSENDCHANGING);
   shown=true;
  }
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
  std::unique_ptr<Paint> g;
  std::unique_ptr<Surface> s;
  Pet m;m.dizzy.turns.dice=uint32_t(uint64_t(seconds()*1.e7));
  m.dblTime=clamp(GetDoubleClickTime()*.001f,.2f,.81f);
  Region region;
  bool enabled=false,kept=false,prevKeep=false;
  int pinTheme=-1;
  double metricsAt=0;
  bool lkey=false,rkey=false,mkey=false,suspend=true;
  HMONITOR monitor=nullptr;
  float scale=1,rate=120;
  double last=seconds(),due=0,raise=0,beat=0,checkStack=0;
  CursorSample cursor;
  HWND previousRoot=nullptr;
  bool sleepMode=false;
  auto report=[&](bool active,bool keep=false,int error=0){
   notify(active,keep,lease.restoreError()?5:error);
  };
  auto stop=[&](){
   input.clear();hide();if(registered)raw(false);lease.release();enabled=false;
   suspend=true;cursor={};report(false);
  };
  auto keys=[&](int i){return (GetAsyncKeyState(i)&0x8000)!=0;};
  auto setKeeps=[&](){
   prevKeep=m.cfg.keep;pinTheme=m.cfg.theme;
   if(prevKeep){lease.release();kept=true;}else kept=!lease.acquire(m.cfg.colors());
   m.cfg.keep=kept;
  };
  while(!ending){
   dispatch();if(ending)break;
   bool dirty=WaitForSingleObject(changed,0)==WAIT_OBJECT_0;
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
     if(!g){g=std::make_unique<Paint>();}
     if(!s)s=std::make_unique<Surface>();s->create(*g,192,192);
     region=Region{};raw(true);setKeeps();enabled=true;report(true,kept,!registered?2:0);suspend=true;due=0;
    }catch(...){stop();g.reset();s.reset();want=false;report(false,false,1);continue;}
   }else if(dirty&&(m.cfg.keep!=prevKeep||(!kept&&m.cfg.theme!=pinTheme))){
    setKeeps();report(true,kept);suspend=true;
   }else m.cfg.keep=kept;
   double now=seconds();
   if(now<due&&!dirty&&input.empty()&&!sleepMode){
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
   if(good&&owner&&IsWindowVisible(owner)&&!IsIconic(owner)){
    RECT rect{};GetWindowRect(owner,&rect);
    if(PtInRect(&rect,pos)){
     HWND target=WindowFromPoint(pos);
     if(target==owner||GetAncestor(target,GA_ROOT)==owner)good=false;
    }
   }
   bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
   bool lb=keys(swapped?VK_RBUTTON:VK_LBUTTON),rb=keys(swapped?VK_LBUTTON:VK_RBUTTON),mb=keys(VK_MBUTTON);
   if(!good){
    hide();input.clear();suspend=true;lkey=lb;rkey=rb;mkey=mb;
    due=now+.055;sleepMode=true;continue;
   }
   auto mon=MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST);
   if(mon!=monitor||now>=metricsAt){
    metricsAt=now+2.25;
    monitor=mon;MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);
    UINT dx=96,dy=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy);
    float k=clamp(dx/96.f,.83f,4.f);
    if(abs(k-scale)>.05f){suspend=true;scale=k;}
    auto& r=mi.rcMonitor;m.screen={r.left/scale,r.top/scale,r.right/scale,r.bottom/scale};
    rate=float(monitorHz(mon));
   }
   bool link=shape==LoadCursorW(nullptr,IDC_HAND);
   bool classic=shape==LoadCursorW(nullptr,IDC_ARROW);
   bool busy=shape==LoadCursorW(nullptr,IDC_WAIT)||shape==LoadCursorW(nullptr,IDC_APPSTARTING);
   bool text=shape==LoadCursorW(nullptr,IDC_IBEAM);
   Pin edge=systemEdge(shape);
   bool drawPin=!kept&&(busy||text||resizePin(edge)||(hidden&&(classic||link)));
   bool precise=text||resizePin(edge);
   if(!classic&&!link&&!busy&&!precise){
    for(auto id:{IDC_CROSS,IDC_NO,IDC_UPARROW})
     if(shape==LoadCursorW(nullptr,id)){precise=true;break;}
   }
   m.cfg.keep=kept||(!classic&&!link&&!busy&&!text&&!resizePin(edge));
   V p={pos.x/scale,pos.y/scale};
   if(suspend){
    m.rebase(p,lb);suspend=false;last=now-1.0/rate;input.clear();lkey=lb;rkey=rb;mkey=mb;
   }
   float elapsed=float(now-last);last=now;
   m.advance(p,elapsed,link,precise,busy,text,edge);
   // Preserve the departing contour while it contracts into the
   // native dot. Never paint over an application's private pointer.
   drawPin|=!kept&&((classic&&m.letter.u>0)||((classic||link)&&m.waiting.visible()));
   bool seenL=false,seenR=false,seenM=false;
   while(!input.empty()){
    auto event=input.front();input.pop_front();
    if(event.id==Event::Down||event.id==Event::Up)seenL=true;
    if(event.id==Event::Right||event.id==Event::RightUp)seenR=true;
    if(event.id==Event::Middle||event.id==Event::MiddleUp)seenM=true;
    V q={event.p.x/scale,event.p.y/scale};
    m.eventAt(event.id,event.data,(q-p).len2()<sq(330)?q:p);
   }
   if(!seenL&&lb!=lkey&&lb!=m.down)m.event(lb?Event::Down:Event::Up);
   if(!seenR&&rb!=rkey&&rb!=m.rightDown)m.event(rb?Event::Right:Event::RightUp);
   if(!seenM&&mb!=mkey)m.event(mb?Event::Middle:Event::MiddleUp);
   if(!mb&&m.middleDown&&m.midAge>.105f)m.event(Event::MiddleUp);
   if(!lb&&m.down&&m.held>.105f)m.event(Event::Up);
   if(!rb&&m.rightDown&&m.rightAge>.105f)m.event(Event::RightUp);
   lkey=lb;rkey=rb;mkey=mb;
   if(m.opacity<.002f){
    hide();sleepMode=true;due=now+.034;continue;
   }
   try{
    region.update(m.bounds(),scale,now);
    if(region.w!=s->w||region.h!=s->h)s->create(*g,region.w,region.h);
    g->begin(scale,.5f-float(region.x),.5f-float(region.y));g->clear();
    m.paint(*g,!drawPin);check(g->end());
    // A taskbar, popup or always-on-top surface may move above a
    // WS_EX_TOPMOST layer. Recover on entry without hide/show cycling.
    bool refresh=false;
    if(now>=checkStack){
     checkStack=now+.044;
     HWND front=GetWindow(layer,GW_HWNDPREV);
     HWND root=front?GetAncestor(WindowFromPoint(pos),GA_ROOT):nullptr;
     if(root&&root!=layer&&(GetWindowLongPtrW(root,GWL_EXSTYLE)&WS_EX_TOPMOST))
      refresh=root!=previousRoot||now-raise>.28;
     previousRoot=root;
    }
    present(*s,region,refresh);
    if(refresh)raise=now;
   }catch(...){
    stop();g.reset();s.reset();want=false;report(false,false,3);continue;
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
