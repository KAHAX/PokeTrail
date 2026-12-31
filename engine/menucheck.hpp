#pragma once
#include "layercheck.hpp"
namespace trail::menucheck {
// These are hidden local windows. Only the class, rectangle and synthetic
// cursor observations reach the real desktop loop.
inline void timing(HWND window,POINT home,POINT centre){
 probe::foreground=probe::taskTarget=window;
 int total=0;
 for(int hz:{30,60,75,90,120,144,165,240}){
  CursorSample cursor;
  HCURSOR shape=nullptr;POINT p{};bool hidden=false;
  double t=1,dt=1./hz;
  auto at=[&](POINT pt,double elapsed,bool absent=false){
   probe::mouseX=pt.x;probe::mouseY=pt.y;probe::misses=absent;
   t+=elapsed;total++;
   return cursor.sample(t,p,shape,hidden);
  };
  require(at(home,dt)&&cursor.scene.menu(),"menu not recognized");
  for(int pass=0;pass<20;pass++){
   int frames=max(2,int(.042*hz));
   for(int i=0;i<frames;i++){
    require(at(centre,dt,true)&&hidden&&cursor.bridge,"brief menu handoff suspended");
    require(p.x==home.x&&p.y==home.y,"hidden camera warp reached pursuit");
   }
   require(at(home,dt)&&!hidden&&!cursor.bridge,"failed to resume menu motion");
   require(!at(centre,dt)&&cursor.defer,"accepted an isolated view-centre warp");
   require(at(home,dt)&&p.x==home.x,"stale warp on return");
  }
  require(!at(centre,dt)&&cursor.defer&&at(centre,dt)&&p.x==centre.x,"genuine move to centre rejected");
  require(at(home,dt),"return from centre");
  probe::positionMiss=1;probe::missInfo=true;
  require(!at(centre,dt)&&cursor.defer&&!cursor.blocked,"brief loss of both samples");
  probe::missInfo=false;
  require(at(home,dt),"did not resume after a read failure");
  // A slow previous frame cannot be counted as time already locked.
  for(double interval:{dt,dt*1.38,.055}){
   for(bool missing:{false,true}){
    probe::confined=true;probe::missInfo=missing;
    require(!at(centre,interval)&&cursor.defer,"single or uncertain clip reset the pet");
    probe::confined=false;probe::missInfo=false;
    require(at(home,dt)&&!cursor.defer,"visible clip persisted");
   }
   POINT corner{cursor.scene.bounds.left,cursor.scene.bounds.top};
   require(!at(centre,interval)&&cursor.defer&&!at(corner,interval)&&cursor.defer,
           "two distinct temporary positions confirmed each other");
   require(at(home,dt)&&p.x==home.x&&p.y==home.y,"wrong position after two warps");
  }
  probe::confined=true;
  require(!at(centre,.005)&&cursor.defer&&!at(centre,.022)&&!cursor.defer,
          "sustained visible lock not released");
  probe::confined=false;
  require(at(home,dt)&&!cursor.defer,"sustained lock persisted after release");
  probe::confined=true;
  require(!at(centre,.005,true)&&!cursor.defer,"locked camera still has a pet");
  probe::confined=false;
  require(at(home,dt)&&!at(centre,.090,true)&&!cursor.defer,"sustained hide ignored");
  require(at(home,dt),"menu did not resume");
  probe::denyPosition=true;
  require(!at(home,.002)&&!cursor.defer&&cursor.blocked,"blocked input desktop bridged");
  probe::denyPosition=false;
  require(at(home,dt),"secure input did not recover");
  probe::suppressed=true;
  require(!at(home,.002)&&!cursor.defer,"touch suppression ignored");
  probe::suppressed=false;
 }
 printf("menu sample timing %d observations, 30-240 Hz, stable handoffs and prompt capture release\n",total);
}
struct Replay {
 probe::TrialScheme scheme;
 POINT origin{},centre{};
 std::atomic<bool> done{false};
 static constexpr int length=380;
 int step=0,prior=0,edges=0,gaps=0,blanks=0,presents=0;
 int initial=0,changes=0,shows=0;
 V last{};float distance=0;
 void paint(POINT origin,HDC dc,int width,int height){
  ++presents;
  BITMAP b{};
  if(probe::transparentFrame||!GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(b),&b)||!b.bmBits){
   ++blanks;return;
  }
  // The DIB contains the body only. Its centroid in screen coordinates
  // reveals teleports even when both surrounding frames are non-empty.
  double count=0,x=0,y=0;
  const C* ptr=static_cast<const C*>(b.bmBits);
  for(int j=0;j<height;j++)for(int i=0;i<width;i++){
   int alpha=*ptr++>>24;if(alpha<55)continue;
   count+=alpha;x+=alpha*i;y+=alpha*j;
  }
  if(count<60*255){++blanks;return;}
  V current{float(x/count+origin.x),float(y/count+origin.y)};
  if(presents>1)distance=max(distance,(current-last).len());
  last=current;
 }
 void next(){
  if(done)return;
  int n=step++;
  if(n>=length){changes=scheme.writes;shows=probe::showCalls;done=true;return;}
  if(n==19)initial=scheme.writes;
  int k=n-20,mode=0;
  if(k>=0&&k<90)mode=(k/3)%2;
  if(k>=90&&k<180)mode=((k-90)/4)%2?2:0;
  if(k>=180&&k<270)mode=(k-180)%9==5?3:0;
  if(k>=270){
   int i=k-270;mode=i%11==6?4:i%11==7?3:(i/5)%2;
  }
  if(mode!=prior){
   ++edges;
   // Between WM_SETCURSOR and the NEXT presentation there must already
   // be a visible companion. End-of-frame tests alone miss this gap.
   if(probe::transparentFrame||probe::showCalls!=1||!presents)++gaps;
  }
  prior=mode;
  probe::overLink=mode==1;
  probe::applicationShape=mode==2?probe::baseline(nullptr,IDC_ARROW):nullptr;
  probe::misses=mode==3;probe::missInfo=mode==4;
  probe::mouseX=mode>=3?centre.x:origin.x+int(115*sin(.035*n));
  probe::mouseY=mode>=3?centre.y:origin.y+int(18*cos(.07*n));
 }
};
inline Replay* playing=nullptr;
inline void replay(HWND window,POINT home,POINT centre,int id,int size,int spacing){
 Replay trace;
 trace.origin=home;trace.centre=centre;trace.scheme.reset(0);
 probe::foreground=probe::taskTarget=window;probe::desktopTrial=&trace.scheme;
 probe::transparentFrame=false;probe::showCalls=0;
 playing=&trace;
 probe::beforeSample=[](){playing->next();};
 probe::overlayFrame=[](POINT p,HDC dc,int w,int h){playing->paint(p,dc,w,h);};
 Desktop desktop;Settings cfg;cfg.theme=id;cfg.distance=spacing;cfg.size=size;
 desktop.configure(cfg);desktop.start(nullptr);desktop.enable(true);
 double end=seconds()+20;
 while(!trace.done&&seconds()<end)Sleep(8);
 desktop.shutdown();
 probe::beforeSample=nullptr;probe::overlayFrame=nullptr;probe::desktopTrial=nullptr;
 probe::foreground=probe::taskTarget=nullptr;playing=nullptr;
 probe::misses=0;probe::missInfo=false;probe::applicationShape=nullptr;probe::overLink=false;
 printf("menu pet %d at %d+%d, %d presents, %d transitions, %d inter-frame gaps, %d blank bodies, %d shows, %d role writes, peak step %.2f px\n",
  id,size,spacing,trace.presents,trace.edges,trace.gaps,trace.blanks,trace.shows,trace.changes,trace.distance);
 require(trace.done&&trace.presents>=Replay::length&&trace.edges>100,"incomplete replay");
 require(trace.shows==1&&!trace.gaps&&!trace.blanks&&trace.distance<36,"menu flashed or jumped");
 require(trace.initial>=cursorRoles&&trace.changes==trace.initial,"game button rewrote a system cursor");
 require(probe::getCenter(trace.scheme.slots[0])==probe::savedArrow,"menu shutdown left an override");
}
// Exclusive D3D is the exception. The normal overlay may be absent
// from that output, so inspect both cursor roles BEFORE every switch.
struct Exclusive {
 probe::TrialScheme scheme;
 POINT origin{};
 std::atomic<bool> done{false};
 int tick=0,changes=0,failures=0,pairs=0,prior=0;
 void step(){
  if(done)return;
  int n=tick++,role=(n/2)&1;
  if(n){
   planecheck::Extent a,b;
   bool ready=a.read(scheme.slots[role])&&b.read(scheme.slots[role^1])&&
              a.body>90&&a.body==b.body&&a.side==b.side&&a.center==b.center&&
              a.hot==b.hot&&probe::transparentFrame;
   if(!ready)failures++;
   if(role!=prior)changes++;
   pairs++;
  }
  if(n>=100){done=true;return;}
  prior=role;
  probe::overLink=role!=0;
  probe::misses=n%16==5?1:0;
  probe::mouseX=origin.x+n;probe::mouseY=origin.y+int(32*sin(.08*n));
 }
};
inline Exclusive* testPair=nullptr;
inline void exclusiveQA(HWND w,POINT home){
 probe::modeChecks=0;probe::exclusive=true;
 ForegroundSurface scene;
 for(int k=0;k<240;k++){
  probe::exclusive=k<70||k>120;
  scene.update(w,1.+k/240.);
  require(scene.exclusive,"exclusive display mode flapped");
 }
 require(probe::modeChecks<=3,"polling the shell at the display refresh rate");
 probe::exclusive=false;scene.update(w,3.);
 require(!scene.exclusive,"exclusive cursor persisted after mode change");
 probe::exclusive=true;
 Exclusive trace;trace.origin=home;trace.scheme.reset(0);
 probe::foreground=probe::taskTarget=w;probe::desktopTrial=&trace.scheme;
 probe::transparentFrame=false;probe::showCalls=0;
 testPair=&trace;probe::beforeSample=[](){testPair->step();};
 Desktop desktop;Settings s;s.size=50;s.theme=Bulb;s.distance=MaxDistance;
 desktop.configure(s);desktop.start(nullptr);desktop.enable(true);
 double end=seconds()+12;
 while(!trace.done&&seconds()<end)Sleep(8);
 desktop.shutdown();
 probe::beforeSample=nullptr;probe::desktopTrial=nullptr;testPair=nullptr;
 probe::foreground=probe::taskTarget=nullptr;probe::misses=0;probe::overLink=false;probe::exclusive=false;
 printf("exclusive fallback %d pairs, %d early role switches, %d mismatches\n",
        trace.pairs,trace.changes,trace.failures);
 require(trace.done&&!trace.failures&&trace.changes==50&&trace.pairs==100,"exclusive companion gap");
 require(probe::getCenter(trace.scheme.slots[0])==probe::savedArrow&&
         probe::getCenter(trace.scheme.slots[1])==probe::savedHand,"exclusive handoff not restored");
}
inline void refusalQA(){
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 PointerLease lease;DesktopFrames frames;
 Pet m;m.cfg.theme=Pika;m.cfg.size=Smallest;m.cfg.distance=MaxDistance;
 m.screen=rect(0,0,1920,1080);m.reset({350,408});m.advance(m.tip,.016f);
 for(float scale:{1.f,1.25f,1.5f,2.f,3.f,4.f}){
  require(lease.acquire(themes[Pika],scale),"pair lease failed");
  Region tile;tile.update(m,scale,1);
  auto& frame=frames.draw(m,tile,scale,false);
  int x=int(round(m.tip.x*scale))-tile.x,y=int(round(m.tip.y*scale))-tile.y;
  for(int role:{0,1}){
   PreviewCursor cursor;
   scheme.delayRole=role^1;scheme.failuresLeft=1;
   require(!cursor.compose(lease,frame,x,y,role,1.,0,true)&&cursor.failed&&
          !scheme.failuresLeft&&!lease.onPreview(),"partial mirror failed to roll back");
   planecheck::Extent a,b;
   require(a.read(scheme.slots[0])&&b.read(scheme.slots[1])&&a.span>=scale*10&&b.span>=scale*11&&
           !a.hot&&!b.hot&&a.side==lease.pinSize()&&b.side==lease.pinSize(),"full-size contact lost on rollback");
   cursor.reset();
   require(cursor.compose(lease,frame,x,y,role,1.1,0,true)&&cursor.image.intact(scheme.slots[0])&&
           cursor.image.intact(scheme.slots[1])&&lease.finishPreview(),"paired cursor did not recover");
  }
 }
 lease.release();probe::trial=nullptr;
 puts("paired native fallback 12 rejected secondary roles, recovered at 100-400% DPI");
}
inline void run(){
 refusalQA();
 auto module=GetModuleHandleW(nullptr);
 MONITORINFO info{sizeof(info)};
 GetMonitorInfoW(MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY),&info);
 RECT r=info.rcMonitor;
 POINT centre{(r.left+r.right)/2,(r.top+r.bottom)/2},home{r.left+(r.right-r.left)/4,r.top+(r.bottom-r.top)/3};
 for(auto name:{L"UnrealWindow",L"GLFW30",L"Trail.Test.Fullscreen"}){
  WNDCLASSW type{};type.hInstance=module;type.lpszClassName=name;type.lpfnWndProc=DefWindowProcW;
  require(RegisterClassW(&type)!=0,"cannot register menu fixture");
  int inset=!wcscmp(name,L"GLFW30")?46:0;
  HWND w=CreateWindowExW(WS_EX_TOOLWINDOW,name,L"",WS_POPUP,r.left+inset,r.top+inset,
                        r.right-r.left-2*inset,r.bottom-r.top-2*inset,nullptr,nullptr,module,nullptr);
  require(w&&!IsWindowVisible(w),"game fixture must be hidden");
  printf("%ls\n",name);
  timing(w,home,centre);
  if(!wcscmp(name,L"UnrealWindow")){
   replay(w,home,centre,Pika,Smallest,MaxDistance);
   replay(w,home,centre,Bulb,50,MaxDistance);
   exclusiveQA(w,home);
  }else if(inset){
   replay(w,home,centre,Turtle,DefaultSize,0);
   replay(w,home,centre,Karp,Smallest,0);
  }else{
   replay(w,home,centre,Mew,Biggest,MaxDistance);
   replay(w,home,centre,Ember,DefaultSize,18);
  }
  DestroyWindow(w);UnregisterClassW(name,module);
 }
}
}
