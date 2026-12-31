#pragma once
#include "qa.hpp"
namespace trail {
namespace wait_probe {
inline std::atomic<int> ring{0},steady{0},holes{0},releaseWrites{-1};
inline std::atomic<bool> finishRequested{false};
inline float scale=1;
inline void sample(HCURSOR pin){
 // Draw exactly the submitted Windows cursor, at its own native size.
 ICONINFO ii{};require(GetIconInfo(pin,&ii)!=0,"missing native wait cursor");
 BITMAP b{};
 require(GetObjectW(ii.hbmColor,sizeof(b),&b)!=0&&b.bmWidth>0&&b.bmWidth<=128,"bad wait size");
 DeleteObject(ii.hbmColor);DeleteObject(ii.hbmMask);
 thread_local Paint g;thread_local Surface pic;
 int w=b.bmWidth,h=b.bmHeight;
 if(pic.w!=w||pic.h!=h)pic.create(g,w,h);
 require(ii.xHotspot==w/2&&ii.yHotspot==h/2,"wait hotspot moved");
 memset(pic.bits,0,size_t(w)*h*4);
 require(DrawIconEx(pic.dc,0,0,pin,w,h,0,nullptr,DI_NORMAL)!=0,"wait image unreadable");GdiFlush();
 auto data=reinterpret_cast<const C*>(pic.bits);
 int count=0;int cx=w/2,cy=h/2;
 int r=int(ceil(10*scale));
 for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){
  if(x+cx<0||x+cx>=w||y+cy<0||y+cy>=h)continue;
  float d=(x*x+y*y)/(scale*scale);if(d<29||d>97)continue;
  C pixel=data[(cy+y)*w+cx+x];
  if((pixel>>24)>220&&(pixel&0xffffff)==themes[Turtle].accent)count++;
 }
 bool arc=count>10*scale*scale;
 if(arc)ring++;
 if(steady&&(!arc||(data[cy*w+cx]>>24)))holes++;
 // Commit the simulated arrow between two submitted frames. Changing
 // loading from the driver thread mid-render can count the final busy
 // frame as an extra restoration, even when only one restore was sent.
 if(finishRequested.exchange(false)){
  probe::loading=0;
  releaseWrites=probe::waitWrites.load();
 }
}
inline void run(){
 auto await=[](auto ready,const char* fault){
  double end=seconds()+7;
  while(!ready()&&seconds()<end)Sleep(2);
  require(ready(),fault);
 };
 auto mon=MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(mon,&info);
 UINT x=96,y=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&x,&y);scale=clamp(x/96.f,.83f,4.f);
 probe::mouseX=(info.rcMonitor.left+info.rcMonitor.right)/2;
 probe::mouseY=(info.rcMonitor.top+info.rcMonitor.bottom)/2;
 Desktop desktop;Settings cfg;cfg.theme=Turtle;cfg.size=50;
 probe::checkPin=sample;
 desktop.configure(cfg);desktop.start(nullptr);desktop.enable(true);
 await([](){return probe::frame>=3&&probe::waitWrites==2;},"wait roles not acquired");
 probe::loading=1;
 await([](){return ring>=16;},"no native wait ring");
 Sleep(310);steady=1;
 for(int i=0;i<10;i++){
  int n=probe::frame;probe::loading=2-(i%2);
  await([&](){return probe::frame>=n+5;},"stalled wait animation");
 }
 steady=0;finishRequested=true;
 await([](){return releaseWrites>=0;},"wait exit not presented");
 int writes=releaseWrites;
 require(!holes&&writes>2&&writes<probe::frame+18,"busy-to-working gap or duplicate refresh");
 int n=probe::frame;
 await([&](){return probe::frame>=n+8;},"arrow stalled");
 Sleep(440);
 int total=ring; n=probe::frame;
 await([&](){return probe::frame>=n+4;},"stalled return");
 require(ring==total&&probe::waitWrites==writes+1,"orphaned ring or inactive wait role");
 desktop.enable(false);
 await([](){return probe::waitRestores==2;},"busy cursor restoration");
 probe::failWait=OCR_APPSTARTING;desktop.enable(true);
 await([](){return probe::waitRestores>=4;},"busy cursor rollback");
 desktop.shutdown();probe::checkPin=nullptr;
 require(probe::waitWrites==writes+2&&probe::restore==2&&!probe::wrongRestores,"incomplete load lease");
 printf("PASS Windows wait / working, %d ring frames, %d gaps, release and partial rollback\n",int(ring),int(holes));
}
}
// Check the actual output surface as well as the curve and joint data.
inline void waitingQA(){
 Waiting drop;
 float worst=0;int samples=0;
 for(int hz:{30,60,144,240}){
  drop={};V prev[Waiting::vertices]{};float last=0;
  for(int frame=0;frame<5*hz;frame++){
   float t=frame/float(hz),dt=1.f/hz;
   bool on=(t>=.1f&&t<1.3f)||(t>=1.35f&&t<2)||(t>=2.2f&&t<3.6f);
   drop.advance(on,true,dt);
   if(t>.53f&&t<1.9f)require(drop.amount()>.999f,"short load gap restarted the ring");
   if(t>4.18f)require(!drop.visible(),"wait cursor did not return to a dot");
   if(!drop.visible()){last=0;continue;}
   V path[Waiting::vertices];
   int n=drop.contour({},path);
   require(n==Waiting::vertices,"bad liquid path length");
   float area=0;
   for(int j=0;j<n;j++){
    float r=path[j].len();
    area+=path[j].perp().dot(path[(j+1)%n]);
    if(last>.003f)worst=max(worst,(path[j]-prev[j]).len()/dt);
    require(r<=11.7f,"wait cursor escaped hotspot bounds");
    if(drop.amount()>.999f)require(r>3.1f,"solid spinner");
    prev[j]=path[j];
   }
   require(area>45&&area<330,"degenerate liquid outline");
   last=drop.amount();samples++;
  }
 }
 printf("liquid motion: %d samples, max vertex speed %.1f px/s\n",samples,worst);
 require(worst<260,"discontinuous contour");
 // A single sample, a brief interruption, and crossing from an edge
 // or I-beam on a moving pointer must all retain the actual hotspot.
 for(int hz:{60,120,240}){
  Waiting flash;
  flash.advance(true,true,1.f/hz);
  require(!flash.visible()&&!flash.busy,"one-frame busy flash");
  for(int input=1;input<=6;input++){
   Pet pet;V p{330,260};pet.reset(p);
   float dt=1.f/hz;
   for(int i=0;i<3*hz;i++){
    p.x+=.15f;
    bool on=i>=hz&&i<2*hz;
    pet.advance(p,dt,false,!on,on,!on&&input==1,!on&&input>=2?Pin(input):Pin::Dot);
    require((pet.tip-p).len2()==0,"moving wait hotspot slipped");
    require(!pet.waiting.visible()||pet.letter.u<=0,"overlapping shape transitions");
    if(i==hz-1||i==3*hz-1)require(pet.letter.form==Pin(input)&&pet.letter.u>=.999f,"edge or beam did not recover");
    if(i==2*hz-1)require(pet.waiting.amount()>.999f,"wait after edge");
   }
  }
 }
 printf("PASS 18 moving edge/text to wait round trips, no one-frame busy flashes\n");
 Paint paint;Surface page;page.create(paint,1188,528);
 paint.begin(4.f);paint.clear(0xffffff,1);
 for(int id=0;id<Count;id++){
  Waiting w;
  for(int tick=0,col=0;tick<=280;tick++){
   w.advance(tick>=5&&tick<238,true,1.f/120);
   for(int frame:{1,15,21,28,37,54,84,120,242,253,262,278})if(tick==frame){
    V p{12.5f+col*24.7f,11.f+id*22.f};col++;
    paint.fill(around(p,12.5f,11.1f),id%2?0x26272c:0xf6f7f7);
    w.paint(paint,p,themes[id].accent);
   }
  }
 }
 check(paint.end());snap(L"../checks/liquid.png",page);
 Surface panel;panel.create(paint,640,460);
 int gestures=0;
 for(int id=0;id<Count;id++){
  V fixed{128,117};float lo=0,hi=0;
  Pet pose;pose.cfg.theme=id;pose.cfg.size=108;pose.screen=rect(0,0,320,230);pose.reset(fixed);
  for(int tick=1;tick<670;tick++){
   pose.advance(fixed,1.f/120,false,false,tick>38&&tick<502);
   require((pose.tip-fixed).len2()<.0001f,"wait cursor drift");
   if(tick>=110&&tick<472){
    require(pose.waiting.amount()>.999f,"missing ring");
    lo=min(lo,pose.view.headYaw);hi=max(hi,pose.view.headYaw);
   }
   if(tick==123||tick==271){
    paint.begin(2);paint.clear(id%2?0x292933:0xf7f7f7,1);pose.paint(paint);check(paint.end());
    snap((L"../checks/loading"+std::to_wstring(id)+L"-"+std::to_wstring(tick)+L".png").c_str(),panel);
   }
  }
  require(!pose.waiting.visible(),"loading left an orphaned ring");
  require(lo<-.04f&&hi>.04f,"no two-sided glance");
  Pet pet;pet.cfg.theme=id;pet.reset({600,420});
  for(int k=0;k<900;k++)pet.advance({600,420},1.f/60,false,false,true);
  require(pet.nap==0&&pet.activeDetail()&&pet.waiting.visible(),"sleep during long load");
  for(int k=0;k<90;k++)pet.advance({600,420},1.f/60,false,false,false,true);
  require(!pet.waiting.visible()&&pet.letter.form==Pin::Beam&&pet.letter.u==1,"wait to I-beam");
  gestures++;
 }
 printf("PASS %d waiting poses, long loads, automatic entry and text exit\n",gestures);
 wait_probe::run();
}
}
