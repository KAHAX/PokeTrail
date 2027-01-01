#pragma once
#include "qa.hpp"
namespace trail {
namespace planecheck {
// Read back Windows' actual cursor bitmap, never the 3D scene's bounds.
// Measurements use unscaled physical pixels around the true hotspot.
struct Extent {
 int side=0,rows=0,hot=0,innerPixels=0,body=0,span=0;
 POINT origin{};
 C center=0;
 bool read(HCURSOR h){
  *this={};
  ICONINFO info{};if(!h||!GetIconInfo(h,&info))return false;
  BITMAP b{};bool ok=info.hbmColor&&GetObjectW(info.hbmColor,sizeof(b),&b)&&
           b.bmWidth>0&&b.bmHeight>0&&b.bmWidth<=PreviewBitmap::maxEdge&&b.bmHeight<=PreviewBitmap::maxEdge&&
           info.xHotspot<DWORD(b.bmWidth)&&info.yHotspot<DWORD(b.bmHeight);
  if(ok){
   side=b.bmWidth;rows=b.bmHeight;
   int x=int(info.xHotspot),y=int(info.yHotspot);
   origin={x,y};hot=max(abs(x-side/2),abs(y-rows/2));
   BITMAPINFO fmt{};auto& hdr=fmt.bmiHeader;
   hdr.biSize=sizeof(hdr);hdr.biWidth=side;hdr.biHeight=-rows;hdr.biBitCount=32;hdr.biPlanes=1;
   vector<C> p(side*rows);auto dc=CreateCompatibleDC(nullptr);
   ok=GetDIBits(dc,info.hbmColor,0,rows,p.data(),&fmt,DIB_RGB_COLORS)==rows;
   DeleteDC(dc);
   center=p[y*side+x];
   for(int j=0;j<rows;j++)for(int i=0;i<side;i++){
    int alpha=p[j*side+i]>>24,d=max(abs(i-x),abs(j-y));
    // Automatic reading opacity is 32%. Check that even this dimmed
    // silhouette survives, separately from the fully opaque contact.
    if(d>20&&alpha>=64)body++;
    if(alpha<128)continue;
    span=max(span,2*d+1);
    if(d<=6)innerPixels++;
   }
  }
  if(info.hbmColor)DeleteObject(info.hbmColor);
  if(info.hbmMask)DeleteObject(info.hbmMask);
  return ok;
 }
};
inline void baseQA(){
 int n=0,smallest=4096;
 for(int id=0;id<Count;id++)for(float dpi:{1.f,1.25f,1.5f,1.75f,2.f,3.f,4.f}){
  Stencil stencil(dpi);
  for(int i=0;i<cursorRoles;i++){
   HCURSOR h=stencil.base(i,themes[id]);
   Extent e;bool ok=e.read(h);
   if(h)DestroyCursor(h);
   require(ok&&e.side==stencil.n&&!e.hot,"invalid base cursor bounds or hotspot");
   require(e.span>=(i<2?10:8)*dpi,"tiny native pointer without overlay");
   if(i>=waitRole)require(e.center==0,"loading ring acquired a dot");
   else if(i!=1)require(e.center==(0xff000000u|themes[id].accent),"wrong native accent");
   if(i==0)smallest=min(smallest,e.span);
   ++n;
  }
 }
 printf("native baseline %d Win32 images, 100-400%% DPI, minimum arrow %d physical px\n",n,smallest);
}
// Probe each animation in both directions at the system's real size.
// The active cursor must never include the pet-sized transparent margins.
inline void contactQA(){
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 PointerLease lease;int samples=0;
 {
  DesktopFrames frames;
  Pet m;m.cfg.theme=Bulb;m.cfg.size=50;m.screen={0,0,2020,1080};m.reset({500,500});
  for(float scale:{1.f,1.25f,1.5f,1.75f,2.f,3.f,4.f}){
   require(lease.acquire(themes[Bulb],scale),"size change");
   PreviewCursor pin;double now=0;
   for(int j=2;j<=waitRole;j++)for(int k=0;k<22;k++){
    float u=(k<11?k:21-k)*.1f;
    int role=k<11?j:0;
    m.tip={float(520+k*5)/scale,float(540+k*3)/scale};
    m.waiting={};m.letter={};
    if(j==waitRole){m.waiting.progress=u;m.waiting.phase=-.8f+k*.06f;}
    else{m.letter.form=j==2?Pin::Beam:edgePin(j-3);m.letter.u=u;}
    auto dot=Region::contact(m.tip,scale);
    auto& tile=frames.contact(m,dot,scale);
    auto present=[&](){
     return pin.compose(lease,tile,int(round(m.tip.x*scale))-dot.x,int(round(m.tip.y*scale))-dot.y,
                        role,now+=1./144,lease.pinSize());
    };
    require(present(),"failed to upload morphed pin");
    Extent e;int count=scheme.writes;
    require(e.read(scheme.slots[role])&&!e.hot&&e.side==lease.pinSize()&&e.span>=scale*8,
            "incorrect, clipped or small native glyph");
    if(j==waitRole&&u==1)require(!e.center,"waiting glyph acquired a dot");
    require(present()&&count==scheme.writes,"repeated a static pin");
    samples++;
   }
  }
  lease.release();
 }
 probe::trial=nullptr;
 printf("native transitions: %d frames, no reduced pins, offsets or duplicate writes\n",samples);
}
struct Fixture {
 probe::TrialScheme scheme;
 HWND regular=nullptr,game=nullptr,dialog=nullptr,full=nullptr;
 std::atomic<bool> done{false};
 static constexpr int period=16;
 int tick=0,plainFrames=0,nativeFrames=0,hiddenFrames=0,duplicates=0,failed=0,refused=0;
 int x=0,y=0,blockedWrites=0,scaled=0;
 void step(){
  if(done)return;
  int j=tick++;
  if(j){
   int phase=(j-1)/period;
   int role=phase==3?1:phase==4?2:phase==5?3:0;
   bool locked=phase==6||phase==7||phase==11;
   bool native=(phase>=2&&phase<=5)||phase==9||phase==13||phase==16;
   Extent e;
   bool valid=e.read(scheme.slots[role]);
   if(phase==11){
    if(!valid||scheme.writes!=blockedWrites)failed++;
    hiddenFrames++;
   }else if(native){
    if(!valid||e.innerPixels<21||e.body<90||!probe::transparentFrame)failed++;
    if(role<2){
     Extent sibling;
     if(!sibling.read(scheme.slots[role^1])||sibling.body!=e.body||sibling.hot!=e.hot||
        sibling.side!=e.side||sibling.span!=e.span||sibling.center!=e.center)failed++;
    }
    nativeFrames++;
   }else{
    if(!valid||e.hot||e.side>128||e.span<9)failed++;
    if(locked)hiddenFrames++;
    else{
     plainFrames++;
     // The pet can cross the hotspot. A second marker would have
     // the same unshaded centre ink as the installed native contact.
     if(probe::transparentFrame||probe::centerInk==e.center)duplicates++;
    }
   }
   if(phase==14&&scheme.failuresLeft==0)refused++;
   if(phase==18&&!scheme.shrinkOnce)scaled++;
  }
  if(j>=period*20){done=true;return;}
  int phase=j/period;
  probe::foreground=phase<=1||phase==12||phase==15||phase==17||phase==19?regular:
                    (phase>=2&&phase<=5)||phase==9||phase==13||phase==14||phase==16||phase==18?
                    dialog:phase==10?full:game;
  probe::taskTarget=probe::foreground;
  probe::mouseX=x+int(24*sin(.067f*j));probe::mouseY=y+int(12*cos(.053f*j));
  probe::overLink=phase==3;probe::textArea=phase==4;probe::sized=phase==5?0:-1;
  probe::misses=phase==6?1:0;
  probe::confined=phase==7;
  probe::denyPosition=phase==11;
  if(j==period*11)blockedWrites=scheme.writes;
  if(j==period*14){scheme.delayRole=0;scheme.failuresLeft=1;probe::mouseX+=18;}
  if(j==period*18)scheme.shrinkOnce=true;
 }
};
inline Fixture* running=nullptr;
inline void routeQA(){
 baseQA();contactQA();
 Fixture f;
 MONITORINFO mi{sizeof(mi)};
 auto mon=MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY);
 GetMonitorInfoW(mon,&mi);RECT r=mi.rcMonitor;
 f.x=(r.left+r.right)/2;f.y=(r.top+r.bottom)/2;
 auto mod=GetModuleHandleW(nullptr);
 WNDCLASSW wc{};wc.hInstance=mod;wc.lpszClassName=L"GLFW30";wc.lpfnWndProc=DefWindowProcW;
 require(RegisterClassW(&wc)!=0,"private GLFW fixture");
 auto fixture=[&](LPCWSTR name,bool fullscreen=false){
  HWND h=CreateWindowExW(WS_EX_TOOLWINDOW,name,L"",WS_POPUP,fullscreen?r.left:f.x-190,
     fullscreen?r.top:f.y-160,fullscreen?r.right-r.left:380,fullscreen?r.bottom-r.top:320,
     nullptr,nullptr,mod,nullptr);
  require(h&&!IsWindowVisible(h),"hidden fixture");return h;
 };
 f.game=fixture(wc.lpszClassName);f.regular=fixture(L"STATIC");
 f.dialog=fixture(L"#32770");f.full=fixture(L"STATIC",true);
 require(ForegroundSurface::classify(L"LWJGL")==ForegroundSurface::Game&&
         ForegroundSurface::classify(L"OperationStatusWindow")==ForegroundSurface::Dialog,
         "legacy game or file operation");
 ForegroundSurface dialog;
 dialog.update(f.dialog,seconds());
 Pet edge;
 edge.placed={float(f.x-198),float(f.y-30)};
 edge.body.outlineBox=around(V{},24,26);edge.opacity=1;
 require(dialog.priority({f.x-250,f.y},edge,1),"body-only overlap missed before a modal edge");
 edge.placed.x-=160;
 require(!dialog.priority({f.x-250,f.y},edge,1)&&dialog.priority({f.x-198,f.y},edge,1),
         "file dialog missed pin edge or extended across desktop");
 // The first raise is attempted once. An actual blocker at the feet or
 // marker qualifies the next frame, an unrelated transparent host does not.
 struct Stack{
  HWND item;
  bool next(HWND& h,RECT& r){if(!item)return false;h=item;item=nullptr;r={0,0,90,90};return true;}
  bool cloaked(HWND){return false;}
 };
 LayerOrder order;RECT b{30,30,70,70};
 probe::taskTarget=f.regular;
 require(order.check(Stack{f.regular},b,b)&&!order.blocks({45,45}),"first topmost repair");
 require(!order.check(Stack{f.regular},b,b)&&order.blocks({45,45}),"covered pin was ignored");
 probe::taskTarget=f.dialog;
 require(!order.blocks({45,45})&&!order.check(Stack{},b,b)&&!order.persistent,"stale layer");
 f.scheme.reset(0);running=&f;
 probe::desktopTrial=&f.scheme;probe::beforeSample=[](){running->step();};
 Settings cfg;cfg.theme=Bulb;cfg.size=50;cfg.distance=MaxDistance;
 Desktop d;d.configure(cfg);d.start(nullptr);d.enable(true);
 double timeout=seconds()+22;
 while(!f.done&&seconds()<timeout)Sleep(8);
 d.shutdown();
 probe::desktopTrial=nullptr;probe::beforeSample=nullptr;running=nullptr;
 probe::taskTarget=probe::foreground=nullptr;probe::denyPosition=probe::confined=false;
 for(HWND h:{f.game,f.dialog,f.regular,f.full})DestroyWindow(h);
 UnregisterClassW(wc.lpszClassName,mod);
 printf("window routes: %d normal, %d native, %d protected/locked, %d rejected-driver frames, %d resized, %d invalid, %d duplicates\n",
        f.plainFrames,f.nativeFrames,f.hiddenFrames,f.refused,f.scaled,f.failed,f.duplicates);
 require(f.done&&f.nativeFrames==7*f.period&&f.hiddenFrames==3*f.period&&f.refused==f.period&&f.scaled==f.period,
         "incomplete window transitions");
 require(!f.failed&&!f.duplicates,"lost, reduced or duplicate system cursor");
 require(probe::getCenter(f.scheme.slots[0])==probe::savedArrow,"user cursor not restored");
}
}
}
