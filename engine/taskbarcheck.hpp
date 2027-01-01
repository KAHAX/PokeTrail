#pragma once
#include "layercheck.hpp"

namespace trail::taskbarcheck {
// Play the 2.3.6 report through the actual Desktop loop with private
// handles. Only the hotspot grazes the upper-right corner of a preview.
// The body is clear, so a compositor scaling oversized cursors should
// never have a pet image to magnify. Do not resize the test desktop.
struct Replay {
 probe::TrialScheme scheme;
 std::atomic<bool> done{false};
 HWND host=nullptr,bar=nullptr;
 RECT preview{};
 int tick=0,baseWrites=0,writes=0,oversized=0,gaps=0,swaps=0,thin=0;
 int pinSide=0,priorMode=-1;
 static constexpr int frames=126;
 HWND hit(POINT p)const{
  if(tick>frames-12)return nullptr;
  if(tick%33==16||tick%33==17)return nullptr;
  if(PtInRect(&preview,p))return host;
  return p.y>=preview.bottom?bar:nullptr;
 }
 void advance(){
  if(done)return;
  int n=tick++;
  if(!n){
   planecheck::Extent e;
   if(!e.read(scheme.slots[0])){gaps++;done=true;return;}
   pinSide=e.side;baseWrites=scheme.writes;
  }
  else{
   planecheck::Extent e;
   if(!e.read(scheme.slots[probe::sampledRole])){gaps++;done=true;return;}
   if(e.side>pinSide)oversized++;
   if(e.span<9||e.side<pinSide)thin++;
   if(probe::transparentFrame)gaps++;
   if(!probe::transparentFrame&&e.side>pinSide)gaps++;
   if(priorMode!=-1&&priorMode!=int(probe::transparentFrame))swaps++;
   priorMode=int(probe::transparentFrame);
   writes=scheme.writes-baseWrites;
   if(n>=frames){done=true;return;}
  }
  probe::mouseX=preview.right+int(3*sin(.29*n));
  probe::mouseY=preview.top+3+int(3*cos(.24*n));
  probe::overLink=n>52&&n<92&&(n/4)%2;
  if(n>54&&n<98&&n%15==0)probe::misses=1;
 }
};
inline Replay* active=nullptr;
inline HWND makeWindow(const wchar_t* name,RECT box){
 auto mod=GetModuleHandleW(nullptr);
 WNDCLASSW wc{};wc.hInstance=mod;wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=name;
 require(RegisterClassW(&wc)!=0,"cannot register taskbar test window");
 auto w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,L"",WS_POPUP,box.left,box.top,
                         box.right-box.left,box.bottom-box.top,nullptr,nullptr,mod,nullptr);
 require(w&&!IsWindowVisible(w),"taskbar fixture must stay hidden");return w;
}
inline void replay(bool classic){
 Replay r;
 MONITORINFO info{sizeof(info)};
 GetMonitorInfoW(MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY),&info);
 auto m=info.rcMonitor;
 int x=(m.right+m.left)/2,y=m.bottom-190;
 r.preview={x-211,y,x,y+140};
 const wchar_t* name=classic?L"TaskListThumbnailWnd":L"XamlExplorerHostIslandWindow";
 r.host=makeWindow(name,classic?r.preview:m);
 r.bar=makeWindow(L"Shell_TrayWnd",{m.left,y+140,m.right,m.bottom});
 r.scheme.reset(0);
 active=&r;probe::shellTarget=r.bar;probe::desktopTrial=&r.scheme;
 probe::beforeSample=[](){active->advance();};
 probe::taskHit=[](POINT p){return active->hit(p);};
 probe::transparentFrame=false;probe::showCalls=0;
 Settings cfg;cfg.theme=Ember;cfg.distance=MaxDistance;cfg.size=Biggest;
 Desktop d;d.configure(cfg);d.start(nullptr);d.enable(true);
 double end=seconds()+10;
 while(!r.done&&seconds()<end)Sleep(5);
 d.shutdown();
 probe::shellTarget=nullptr;probe::desktopTrial=nullptr;probe::beforeSample=nullptr;
 probe::taskHit=nullptr;probe::overLink=false;probe::misses=0;active=nullptr;
 DestroyWindow(r.host);DestroyWindow(r.bar);
 UnregisterClassW(name,GetModuleHandleW(nullptr));
 UnregisterClassW(L"Shell_TrayWnd",GetModuleHandleW(nullptr));
 printf("%s, hot spot only: %d frames, %d oversized, %d layer changes, %d hidden/duplicate, %d tiny, %d system writes\n",
        classic?"Win32":"XAML",r.tick-1,r.oversized,r.swaps,r.gaps,r.thin,r.writes);
 require(r.done&&probe::showCalls==1&&r.baseWrites>=cursorRoles,"incomplete taskbar replay");
 require(!r.oversized&&!r.gaps&&!r.thin&&!r.writes,"oversized cursor for a pin-only hit");
 require(probe::getCenter(r.scheme.slots[0])==probe::savedArrow,"taskbar test shutdown");
}
// Sample between consecutive presentations as Explorer changes roles,
// not just the final DIB. Unknown reads are injected separately from
// real hides. Rotate between roles before the renderer can see the next one.
struct Inside {
 probe::TrialScheme scheme;
 HWND window=nullptr;
 POINT home{};
 std::atomic<bool> done{false};
 int tick=0,wrong=0,swaps=0,roleChanges=0,unknown=0,writes=0;
 int latchWrites=-1,checked=0,restaged=0,earlyRestore=0,restores=0;
 bool rejected=false,fast=false;
 probe::PrivateRole isolated{0x121212};
 int priorRole=0,priorHeight=0,priorSize=0,hotChanges=0,sizeChanges=0;
 POINT priorHot{};
 bool priorMode=false;
 int frames=178;
 void step(){
  if(done)return;
  int n=tick++;
  int role=(n/4)%2;
  bool active=(n>=14&&n<128)||(rejected&&n>=176&&n<222);
  if(n){
   planecheck::Extent a,b;
   bool mode=probe::transparentFrame;
   if(mode!=priorMode)swaps++;
   priorMode=mode;
   if(rejected&&n>=41&&n<=128){
    if(latchWrites<0)latchWrites=scheme.writes;
    if(mode||scheme.writes!=latchWrites||!a.read(scheme.slots[role])||
       a.side>128||a.hot||a.span<9)wrong++;
    checked++;
   }else if(rejected&&n>=177&&n<=222){
    if(!mode||!a.read(scheme.slots[role])||a.body<200)wrong++;
    restaged++;
   }else if(n>=15&&n<=128){
    bool ok=a.read(scheme.slots[role])&&b.read(scheme.slots[role^1])&&mode&&
             a.body>200&&a.body==b.body&&a.center==b.center&&a.side==b.side&&a.rows==b.rows&&
             a.origin.x==b.origin.x&&a.origin.y==b.origin.y;
    if(!ok)wrong++;
    if(priorRole!=role)roleChanges++;
    if(a.body>200){
     if(priorSize&&(priorHot.x!=a.origin.x||priorHot.y!=a.origin.y))hotChanges++;
     if(priorSize&&(a.side!=priorSize||a.rows!=priorHeight))sizeChanges++;
     priorHot=a.origin;priorSize=a.side;priorHeight=a.rows;
    }
   }
   writes=scheme.writes;
   if(n==frames){done=true;return;}
  }
  if(rejected&&n==40){
   auto resized=static_cast<HCURSOR>(CopyImage(scheme.slots[role],IMAGE_CURSOR,32,32,0));
   require(resized!=nullptr,"create delayed resize during shell replay");
   scheme.replace(role,resized);
  }
  if(rejected){
   // A rejected composite must not be armed again by a real hide or
   // by a custom application pointer inside the same shell encounter.
   bool test=n>42&&n<127;
   probe::applicationShape=test&&n%9==1?isolated.h:nullptr;
   probe::misses=test&&n%9==5?1:0;
  }
  priorRole=role;
  probe::taskTarget=active&&n%29>1?window:nullptr;
  probe::overLink=role!=0;
  // Cross several thumbnail widths, including a short hold before exit.
  int stroke=clamp(n-19,0,90);
  probe::mouseX=home.x+(fast?int(139*sin(tau*stroke/30.)):int(4*sin(.079*n)));
  probe::mouseY=home.y+(fast?int(15*sin(tau*stroke/45.)):int(2*cos(.072*n)));
  probe::missInfo=active&&n%13==6;
  if(active&&n==71)probe::positionMiss=1; // simultaneous role + position outage
  if(probe::missInfo)unknown++;
 }
};
inline Inside* inner=nullptr;
inline void crossing(bool reject=false,bool fast=false){
 Inside f;inner=&f;
 f.fast=fast;f.rejected=reject;if(reject)f.frames=274;
 // Measure *between* presents as well as after them: retiring the last
 // combined role before the layered window is back exposes a blank pet.
 if(reject)f.scheme.beforeWrite=[](int role){
  if(inner->tick==41&&role<2){
   inner->restores++;
   if(probe::transparentFrame)inner->earlyRestore++;
  }
 };
 MONITORINFO info{sizeof(info)};
 GetMonitorInfoW(MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY),&info);
 auto r=info.rcMonitor;
 f.home={(r.right+r.left)/2,r.bottom-127};
 auto cls=L"XamlExplorerHostIslandWindow";
 f.window=makeWindow(cls,r);
 f.scheme.reset(0);probe::shellTarget=f.window;probe::desktopTrial=&f.scheme;
 probe::beforeSample=[](){inner->step();};
 probe::showCalls=0;probe::transparentFrame=false;
 Settings s;s.theme=Ember;s.size=fast?55:Biggest;s.distance=MaxDistance;if(fast)s.power=0;
 Desktop desktop;desktop.configure(s);desktop.start(nullptr);desktop.enable(true);
 double end=seconds()+12;while(!f.done&&seconds()<end)Sleep(5);
 desktop.shutdown();
 probe::taskTarget=probe::shellTarget=nullptr;probe::desktopTrial=nullptr;probe::beforeSample=nullptr;
 probe::overLink=probe::missInfo=false;probe::positionMiss=0;probe::misses=0;probe::applicationShape=nullptr;inner=nullptr;
 DestroyWindow(f.window);UnregisterClassW(cls,GetModuleHandleW(nullptr));
 if(reject){
  printf("XAML rejected plane: %d stable fallback frames, %d on return, %d handoffs, %d errors\n",
         f.checked,f.restaged,f.swaps,f.wrong);
  printf("Restoration order: %d early of %d pin writes at the rejection boundary\n",f.earlyRestore,f.restores);
  require(!f.earlyRestore&&f.restores==2,"native role retired before pet layer appeared");
  require(f.done&&f.checked==88&&f.restaged==46&&f.swaps==4&&!f.wrong,"retried changed size without leaving or never recovered");
  require(probe::getCenter(f.scheme.slots[0])==probe::savedArrow,"rejection shutdown");
  return;
 }
 printf("XAML %s: %d switches with %d unknown samples, %d route transitions, %d lost pairs, %d hotspot and %d size changes, %d writes\n",
        fast?"fast sweep":"crossing",f.roleChanges,f.unknown,f.swaps,f.wrong,f.hotChanges,f.sizeChanges,f.writes);
 require(f.done&&probe::showCalls==1&&f.roleChanges>24&&f.unknown>=8,"incomplete crossing replay");
 require(f.swaps==2&&!f.wrong,"blank on a taskbar role change");
 require(!f.hotChanges&&!f.sizeChanges,"hotspot or canvas was walking during a hover");
 require(probe::getCenter(f.scheme.slots[0])==probe::savedArrow,"crossing test shutdown");
}
// Delayed display changes were invisible to an immediate post-write
// GetIconInfo. Replace a *private test* handle between frames, then
// check the real renderer has left the visible pin in both roles.
inline void delayedResize(){
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 int cases=0;
 {
  PointerLease lease;
  for(float dpi:{1.f,1.25f,1.5f,1.75f,2.f,3.f,4.f}){
   require(lease.acquire(themes[Ember],dpi),"DPI lease");
   DesktopFrames desktop;Pet pet;pet.cfg.theme=Ember;pet.cfg.size=50;pet.cfg.distance=MaxDistance;
   pet.reset({564,484});pet.advance(pet.tip,.016f);
   Region tile;tile.update(pet,dpi,0);
   int x=int(round(pet.tip.x*dpi))-tile.x,y=int(round(pet.tip.y*dpi))-tile.y;
   auto& dib=desktop.draw(pet,tile,dpi,false);
   for(int role:{0,1})for(int changed:{role,role^1})for(float factor:{.5f,1.5f}){
    PreviewCursor front;
    auto paint=[&](double t){return front.compose(lease,dib,x,y,role,t,0,true,PreviewCursor::reach(pet,dpi));};
    require(paint(0)&&front.paired,"could not publish initial cursor pair");
    int side=int(round(front.image.size()*factor));
    auto altered=static_cast<HCURSOR>(CopyImage(scheme.slots[changed],IMAGE_CURSOR,side,side,0));
    require(altered!=nullptr,"create scaled private cursor");
    scheme.replace(changed,altered);
    require(!paint(.007)&&front.failed&&!lease.onPreview(),"did not reject a late cursor resize");
    int writes=scheme.writes;
    for(int k=1;k<=24;k++)require(!paint(.007+k/144.),"rapidly retried incompatible plane");
    require(writes==scheme.writes,"reinstalled same failed cursor");
    for(int r:{0,1}){
     planecheck::Extent e;
     require(e.read(scheme.slots[r])&&!e.hot&&e.side==lease.pinSize()&&e.span>=9*dpi,
             "missing full size native pin after late resize");
    }
    front.reset();
    require(paint(1)&&lease.finishPreview(),"next encounter did not recover");
    ++cases;
   }
  }
  lease.release();
 }
 probe::trial=nullptr;
 printf("Late contract changes: %d enlarged/shrunk private cursors, both roles restored, no retry loops\n",cases);
}
inline void recoverPublicPins(){
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 probe::PrivateRole application(0x080808);
 int checks=0;
 {
  PointerLease lease;
  for(float dpi:{1.f,1.25f,1.5f,1.75f,2.f,3.f,4.f}){
   require(lease.acquire(themes[Ember],dpi),"cannot install private test pins");
   for(int role:{0,1}){
    auto old=probe::baseline(nullptr,MAKEINTRESOURCEW(cursorRole(role)));
    auto reset=[&]{scheme.replace(role,duplicateCursor(old));};
    auto inspect=[&](double t){lease.maintainPin(role,scheme.slots[role],t);};
    int writes=scheme.writes;
    for(int j=0;j<400;j++)inspect(j/240.);
    require(writes==scheme.writes,"ordinary hover did system writes");
    // A private black arrow, another theme, and one missing sample are
    // not a license to set the public role, even if the scheme changed.
    scheme.replace(role,duplicateCursor(application.h));
    inspect(2);inspect(2.25);
    reset();
    lease.maintainPin(-1,application.h,2.50);
    lease.maintainPin(role,application.h,2.6);
    inspect(2.7);lease.maintainPin(-1,nullptr,2.71);
    inspect(3);
    require(scheme.writes==writes,"took ownership of a private or unconfirmed arrow");
    inspect(3.005);
    require(scheme.writes==writes,"single observation rewrote the system role");
    inspect(3.025);
    planecheck::Extent e;
    require(scheme.writes==writes+1&&e.read(scheme.slots[role])&&e.side==lease.pinSize()&&
            !e.hot&&e.span>=9*dpi,"failed to restore a public dot");
    for(int j=0;j<350;j++)inspect(3.05+j/144.);
    require(scheme.writes==writes+1,"extra write for recovered role");
    reset();
    for(int j=0;j<420;j++)inspect(5.55+j/60.);
    require(scheme.writes==writes+1,"fought a repeated scheme change");
    checks++;
   }
   lease.release();
   require(probe::getCenter(scheme.slots[0])==probe::savedArrow,"scheme not restored");
  }
 }
 probe::trial=nullptr;
 printf("Public pin recovery: %d single repairs, no private, noisy or repeated overwrites\n",checks);
}
// Repeat a small idle sway across monitor densities, at the shortest
// and longest distance. Include a negative desktop origin and a different
// DPI per monitor. Read the HCURSOR back, not just the source 3D bounds.
inline void sweep(){
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 int checked=0,rotations=0,drift=0,growth=0,skipped=0,maxSide=0;
 double peak=0;
 vector<double> normal,large;
 DWORD objects=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 {
  PointerLease lease;
  for(int id=0;id<Count;id++)for(float scale:{1.f,1.25f,1.5f,1.75f,2.f,3.f,4.f}){
   require(lease.acquire(themes[id],scale),"cannot install DPI test pins");
   for(int size:{Smallest,Biggest})for(int distance:{0,MaxDistance}){
    Pet p;p.cfg.theme=id;p.cfg.size=size;p.cfg.distance=distance;
    p.screen={-2560,0,0,1440};p.reset({-1200,1180});
    Region tile;DesktopFrames frames;PreviewCursor cursor;
    POINT prev{};int side=0,rows=0;
    double now=.01;
    for(int n=0;n<10;++n){
     int role=(n/2)%2;
     float dt=1.f/(n%2==0?60:165);
     now+=dt;
     int x=int(round((-1200+2*sin(n*.7f))*scale)),y=int(round((1180+2*cos(n*.8f))*scale));
     p.advance({x/scale,y/scale},dt,role==1);
     tile.update(p,scale,now);
     auto& dib=frames.draw(p,tile,scale,false);
     auto start=seconds();
     bool success=cursor.compose(lease,dib,x-tile.x,y-tile.y,role,now,0,true,PreviewCursor::reach(p,scale));
     double ms=(seconds()-start)*1000;
     (scale<=2.f?normal:large).push_back(ms);
     peak=max(peak,ms);
     if(!success){skipped++;break;}
     POINT hot=cursor.image.hot();
     if(n&&(prev.x!=hot.x||prev.y!=hot.y)){
      if(drift<4)printf("drift %d scale %.2f size %d gap %d n %d hot %ld %ld -> %ld %ld\n",
                        id,scale,size,distance,n,prev.x,prev.y,hot.x,hot.y);
      drift++;
     }
     if(n&&(side!=cursor.image.size()||rows!=cursor.image.height()))growth++;
     require(cursor.image.intact(scheme.slots[role])&&cursor.image.intact(scheme.slots[role^1]),
             "inconsistent dimensions after rotation");
     prev=hot;side=cursor.image.size();rows=cursor.image.height();maxSide=max(maxSide,max(side,rows));checked++;
    }
    require(lease.finishPreview(),"DPI test restore");
    rotations++;
   }
   lease.release();
  }
 }
 probe::trial=nullptr;
 scheme.reset(0);
 auto delta=long(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS))-long(objects);
 printf("Hover matrix: %d cases, %d frames, max native side %d, %d missed, %d hotspot shifts, %d size changes, peak submit %.3f ms, GDI delta %ld\n",
        rotations,checked,maxSide,skipped,drift,growth,peak,delta);
 for(auto set:{&normal,&large}){
  std::sort(set->begin(),set->end());
  printf("Native compose %s p50 %.3f p95 %.3f p99 %.3f ms\n",set==&normal?"100-200%":"300-400%",
     (*set)[set->size()/2],(*set)[set->size()*95/100],(*set)[set->size()*99/100]);
 }
 require(!skipped&&!drift&&!growth,"hover geometry at nondefault scale");
 require(delta<8,"GDI growth during DPI sweep");
}
// Windows can move the last cursor image several times between two
// rendered frames. A world-space comparison once per frame completely
// misses the correction in the opposite direction at publication.
inline void travel(){
 auto quantile=[](vector<float> x,float q){
  std::sort(x.begin(),x.end());return x[size_t((x.size()-1)*q)];
 };
 int paths=0,hits=0;
 for(int hz:{30,60,75,90,120,144,165,240}){
  vector<float> baseline,proposed;
  float worst=0,residual=0;
  for(int id=0;id<Count;id++)for(int gap:{0,MaxDistance})for(int route=0;route<3;++route){
   Pet a,b;
   a.cfg.theme=id;a.cfg.power=route==2?100:0;a.cfg.distance=gap;a.cfg.size=55;
   b.cfg=a.cfg;
   auto point=[&](float t){
    float phase=tau*min(max(t-.12f,0.f),2.f);
    float x=route==0?147.f*sin(phase*2):route==1?113.f*sin(phase):7.f*sin(phase*3);
    float y=route==0?18.f*sin(phase*3):route==1?3.f*cos(phase):74.f*sin(phase*2);
    return V{round(880.f+x),round(780.f+y)};
   };
   a.reset(point(0));b.reset(point(0));
   int steps=0;
   for(int n=1;n<=hz*5;n++){
    float t=float(n)/hz;
    V p=point(t),dp=p-b.tip;
    V prevA=a.anchor-a.tip,prevB=b.anchor-b.tip;
    // Real handover, movement and stop, including a full walk home.
    b.path.carried=t>=.05f&&t<=4.7f;
    a.advance(p,1.f/hz);b.advance(p,1.f/hz);
    require((p-b.tip).len2()==0,"native smoothing moved the hotspot");
    if(t<2.12f&&dp.len2()>=4){
     float old=max(0.f,(prevA-(a.anchor-p)).dot(dp.unit()));
     float next=max(0.f,(prevB-(b.anchor-p)).dot(dp.unit()));
     baseline.push_back(old);proposed.push_back(next);worst=max(worst,next);
     hits++;
    }
    if(t>.3f&&t<2.05f&&b.pace>.12f)steps++;
   }
   residual=max(residual,(b.anchor-a.anchor).len());
   require(steps>=hz/2,"native presentation froze the gait");
   paths++;
  }
  float before=quantile(baseline,.95f),after=quantile(proposed,.95f);
  printf("%3d Hz p95 reverse displacement %.2f -> %.2f px, peak %.2f, rest difference %.2f\n",
         hz,before,after,worst,residual);
  require(after<before*.42f&&after*hz<360,"backward corrections while carried");
  require(residual<5.f,"pet did not walk back to its normal resting place");
 }
 printf("Native motion: %d paths, %d moving samples, no hotspot lag\n",paths,hits);
}
inline void confirmedRim(){
 // Simulate a genuine above-window using a private Win32 handle.
 // The shape of the visible part can change while z-order stays fixed.
 auto name=L"TaskListThumbnailWnd";
 HWND host=makeWindow(name,{100,100,300,260});
 struct Stack {
  HWND target;
  bool next(HWND& h,RECT& r){
   if(!target)return false;h=target;target=nullptr;r={100,100,300,260};return true;
  }
  bool cloaked(HWND)const{return false;}
 };
 Pet pet;pet.placed={302,165};pet.body.outlineBox=around(V{},24,27);pet.opacity=1.f;
 probe::taskHit=[](POINT p)->HWND{
  return p.x<300&&p.x>=100&&p.y>=100&&p.y<260?probe::taskTarget:nullptr;
 };
 int scans=0;
 for(int hz:{30,60,75,90,120,144,165,240}){
  LayerOrder order;
  auto bounds=physicalBounds(pet.placed,pet.body.outlineBox,1);
  probe::taskTarget=host;
  require(order.check(Stack{host},bounds,{})&&!order.coversBody(pet,1,0),"single hit forced a transfer");
  for(int i=1;i<=hz*2;++i){
   double now=i/double(hz);
   probe::taskTarget=i%5==0?nullptr:host;
   require(!order.check(Stack{host},bounds,{}),"re-raised a covered HWND");
   require(order.coversBody(pet,1,now),"dropped through a one-frame preview hole");
   scans++;
  }
  probe::taskTarget=nullptr;
  order.check(Stack{nullptr},bounds,{});
  require(!order.coversBody(pet,1,2.10),"held an old occluder after exit");
  probe::taskTarget=host;
  order.check(Stack{host},bounds,{});order.check(Stack{host},bounds,{});
  require(order.coversBody(pet,1,2.2),"did not re-enter");
  pet.placed.x+=110;
  require(!order.coversBody(pet,1,2.201),"dragged contact onto a clear desktop");
  pet.placed.x-=110;
 }
 probe::taskTarget=nullptr;probe::taskHit=nullptr;
 DestroyWindow(host);UnregisterClassW(name,GetModuleHandleW(nullptr));
 printf("Confirmed Win32 edges: %d hit tests, no repeated raise or missed single-frame gaps\n",scans);
}
// Cross two independently hosted cards, their transparent gutter and
// the top edge. A holder can walk above the cards while its contact
// remains on them. Read the private public-role pair BEFORE each input.
struct Cards {
 probe::TrialScheme scheme;
 HWND first=nullptr,second=nullptr;
 int x=0,y=0;
 std::atomic<bool> done{false};
 int tick=0,changes=0,late=0,blank=0,hidden=0,wasPrivate=0,wasBusy=0,cleared=0;
 int clearDuringCard=0,exit=0;
 bool prior=false;
 probe::PrivateRole isolated{0x121212};
 HWND at(POINT p)const{
  if(tick<=8||tick>254||p.y<y||p.y>y+135)return nullptr;
  if(p.x>=x-220&&p.x<x-6)return first;
  if(p.x>=x+6&&p.x<x+225)return second;
  return nullptr;
 }
 void step(){
  if(done)return;
  int n=tick++;
  if(n){
   bool full=probe::transparentFrame;
   if(full!=prior){if(n>16&&n<=254)late++;changes++;}
   prior=full;
   if(n>18&&n<=254){
    planecheck::Extent a,b;
    if(!a.read(scheme.slots[0])||!b.read(scheme.slots[1])||a.body<120||b.body<120||
       a.center!=b.center||a.side!=b.side||a.rows!=b.rows||
       a.origin.x!=b.origin.x||a.origin.y!=b.origin.y){
     blank++;if(probe::applicationShape)wasPrivate++;
     if(probe::loading)wasBusy++;
    }
    if(!full)hidden++;
   }
   if(n>=300&&!full)exit++;
   if(n==318){done=true;return;}
  }
  int a=n<42?-100:n<130?int(125*sin(.102*(n-42))):n<169?74:n<199?0:int(130*sin(.085*(n-199)));
  probe::mouseX=x+a;
  probe::mouseY=y+(n<130||n>=214?90:1);
  probe::overLink=(n/3)%2!=0;
  probe::misses=(n==26||n==60||n==91||n==220)?1:0;
  probe::missInfo=n==112||n==224;
  probe::applicationShape=n==66||n==86?isolated.h:nullptr;
  probe::loading=n>=100&&n<106?1:0;
 }
};
inline Cards* runCards=nullptr;
inline void cards(){
 Cards t;runCards=&t;
 MONITORINFO info{sizeof(info)};
 GetMonitorInfoW(MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY),&info);
 auto screen=info.rcMonitor;t.x=(screen.left+screen.right)/2;t.y=screen.bottom-195;
 auto one=L"XamlExplorerHostIslandWindow",two=L"Xaml_WindowedPopupClass";
 t.first=makeWindow(one,screen);t.second=makeWindow(two,screen);
 t.scheme.reset(0);
 t.scheme.beforeWrite=[](int slot){
  auto& tr=*runCards;
  if(slot<2&&tr.tick>18&&tr.tick<=254){
   // A second role must already contain a pet during a role handover.
   planecheck::Extent a;
   if(!a.read(tr.scheme.slots[slot^1])||a.body<120)tr.clearDuringCard++;
  }
 };
 probe::shellTarget=t.first;probe::desktopTrial=&t.scheme;
 probe::taskHit=[](POINT p){return runCards->at(p);};
 probe::beforeSample=[](){runCards->step();};
 probe::transparentFrame=false;probe::showCalls=0;
 Settings s;s.theme=Turtle;s.size=55;s.power=0;s.distance=MaxDistance;
 Desktop d;d.configure(s);d.start(nullptr);d.enable(true);
 double end=seconds()+14;while(!t.done&&seconds()<end)Sleep(5);
 d.shutdown();
 probe::taskTarget=probe::shellTarget=nullptr;probe::desktopTrial=nullptr;probe::beforeSample=nullptr;
 probe::taskHit=nullptr;probe::overLink=probe::missInfo=false;probe::misses=0;probe::loading=0;
 probe::applicationShape=nullptr;runCards=nullptr;
 DestroyWindow(t.first);DestroyWindow(t.second);
 for(auto name:{one,two})UnregisterClassW(name,GetModuleHandleW(nullptr));
 printf("Sibling cards: %d samples, %d transitions, %d internal, %d pin-only, %d unpaired during writes, %d private, %d busy, %d overlay, %d settled outside\n",
  t.tick-1,t.changes,t.late,t.blank,t.clearDuringCard,t.wasPrivate,t.wasBusy,t.hidden,t.exit);
 require(t.done&&t.exit>=10,"did not leave a closed card strip");
 require(t.changes==2&&!t.late&&!t.blank&&!t.clearDuringCard&&!t.hidden,"role or display blink inside adjacent cards");
 require(probe::getCenter(t.scheme.slots[0])==probe::savedArrow,"card shutdown");
}
// Even if both cards are different top-level windows, retain the
// carrier until both the silhouette and its contact leave the strip.
inline void gutter(){
 Cards t;runCards=&t;t.x=985;t.y=1140;t.tick=35;
 auto one=L"XamlExplorerHostIslandWindow",two=L"Xaml_WindowedPopupClass";
 RECT bounds{0,0,2240,1440};
 t.first=makeWindow(one,bounds);t.second=makeWindow(two,bounds);
 probe::shellTarget=t.first;
 probe::taskHit=[](POINT p){return runCards->at(p);};
 int routes=0,early=0,dropped=0,stale=0,samples=0;
 for(int hz:{30,60,75,90,120,144,165,240})for(float dpi:{1.f,1.25f,1.5f,2.f}){
  TaskPreview strip;Pet m;
  m.screen={0,0,2240/dpi,1440/dpi};
  m.cfg.size=55;m.currentSize=55;m.body.outlineBox=around(V{},21,22);m.opacity=1;
  m.tip={875/dpi,1141/dpi};m.placed=m.tip+V{50,-60};
  if(strip.sample(m,dpi,0))early++;
  m.placed=m.tip+V{22,38};
  require(strip.sample(m,dpi,.02),"missed initial body overlap");
  double now=.02;
  for(int k=1;k<=hz*2;++k){
   float phase=k/float(hz);
   float x=phase<.6f?-105.f:phase<1.4f?0.f:99.f;
   m.tip={(t.x+x)/dpi,(t.y+2)/dpi};m.placed=m.tip+V{42,-66};now+=1./hz;
   if(!strip.sample(m,dpi,now))dropped++;
   samples++;
  }
  t.tick=280;
  if(strip.sample(m,dpi,now+.155))stale++;
  t.tick=35;routes++;
 }
 probe::shellTarget=nullptr;probe::taskHit=nullptr;runCards=nullptr;
 DestroyWindow(t.first);DestroyWindow(t.second);
 for(auto name:{one,two})UnregisterClassW(name,GetModuleHandleW(nullptr));
 printf("Rim and gutter: %d paths, %d samples, %d premature, %d dropped, %d stale\n",
   routes,samples,early,dropped,stale);
 require(!early&&!dropped&&!stale,"pointer-only entry, internal release or stale thumbnail");
}
// Classic cards participate only after confirmed obstruction, then
// enjoy the same uninterrupted trip across the top edge.
inline void leaving(){
 Cards t;runCards=&t;t.x=985;t.y=1140;t.tick=35;
 auto name=L"TaskListThumbnailWnd";
 t.first=makeWindow(name,{765,1140,979,1275});
 probe::shellTarget=t.first;probe::taskHit=[](POINT p){return runCards->at(p);};
 Pet m;m.screen={0,0,2240,1440};m.placed={906,1187};m.tip={870,1205};
 m.body.outlineBox=around(V{},23,25);m.opacity=1;
 TaskPreview strip;
 require(!strip.sample(m,1,.10),"classic card was acquired on class alone");
 LayerOrder order;order.persistent=true;order.confirmed[0]=t.first;
 require(order.coversBody(m,1,.11,&strip)&&strip.card==t.first,"did not recognize a confirmed classic card");
 m.tip={856,1144};m.placed={903,1070};
 require(strip.sample(m,1,.33),"classic card lost when the body walked above it");
 probe::taskHit=nullptr;probe::shellTarget=nullptr;runCards=nullptr;
 DestroyWindow(t.first);UnregisterClassW(name,GetModuleHandleW(nullptr));
 require(!strip.sample(m,1,.55),"closed classic preview still active");
 puts("Classic preview: no acquisition on class alone, stable rim after proof, released on close");
}
inline void siblings(){
 cards();gutter();leaving();
}
inline void run(){
 replay(true);
 replay(false);
 confirmedRim();
 crossing();
 crossing(false,true);
 crossing(true);
 delayedResize();
 recoverPublicPins();
}
}
