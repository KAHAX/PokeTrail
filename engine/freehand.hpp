#pragma once
#include "gesturescheck.hpp"
namespace trail {
// Physical pointer positions only. The centre drifts with the wrist, each
// lap has a different radius, and reports are rounded on the display grid.
inline void windingQA(){
 int wrong=0;
 for(float period:{.213f,.39f,.576f,.715f,.78f,.98f,1.24f}){
  int total=0,hits=0;
  float first=10,last=0;
  for(int hz:{30,60,144,240})for(int sign:{-1,1})for(int variety=0;variety<3;variety++)for(float r:{25.f,43.f,73.f,108.f,152.f}){
   float dpi=variety?1.5f:1.f,t=0;int n=0;
   V c{-200,600},prev{};Winding w;
   while(t<5.44f*period){
    float dt=(1+.19f*sin(n*1.715f))/hz;t+=dt;n++;
    float u=min(t/period,5.42f);
    float a=variety*.9f+sign*(u*tau+.22f*sin(tau*2*u)+.098f*sin(tau*3.1f*u));
    float reach=r*(1+(variety+1)*(.055f*sin(tau*1.76f*u)+.018f*sin(tau*3.42f*u)));
    V ray=dir(a)*reach;ray.y*=.93f-.123f*variety;
    V q=c+ray+V{11.f*variety,-5.f*variety}*u;
    q=V{round(q.x*dpi),round(q.y*dpi)}/dpi;
    if(w.add(q,dt,n==1?1:(prev-q).len(),0,62)){
     if(w.arc.laps*sign>0||t/period<w.target-.20f)wrong++;
     hits++;first=min(t,first);last=max(t,last);break;
    }
    prev=q;
   }
   total++;
   if(period<.8f&&abs(w.completed)<w.target-.0002f){
    printf("winding miss %.3fs Hz%d d%d r%.0f variety%d laps%.2f\n",period,hz,sign,r,variety,w.completed);
   }
  }
  printf("winding %.3fs %d/%d triggered at %.2f..%.2fs, wrong %d\n",period,hits,total,first,last,wrong);
  require(hits==(period<.8f?total:0)&&!wrong,"ellipse direction or speed classification");
 }
}
// Normal use must never claim an orbit. Give the detector a diagonal
// sawtooth, a figure-eight, single laps, tiny jitter, a reversal,
// separate gestures, a straight run into a slow loop, and a scribble.
inline void unrelatedQA(){
 int cases=0,bad=0,failures[11]{};
 for(int hz:{30,60,125,165,240})for(int d:{-1,1})for(float radius:{22.f,53.f,108.f,155.f})
 for(int mode=0;mode<11;mode++)for(int k=0;k<5;k++)for(uint32_t dice:{0x6d2b79f5u,0x9e3779b8u,0x51f15eu}){
  Winding w;w.dice=dice;V prior{0,0};
  float phase=k*1.2f,duration=.27f+.085f*k;
  for(int i=0;i<=int(2.66f*hz);i++){
   float t=float(i)/hz,turns=t/duration,u=d*tau*turns;
   V v{};
   switch(mode){
   case 0:v={sin(u),.033f*cos(u)};break;
   case 1:v={sin(u),.60f*sin(2*u)};break;
   case 2:v=dir(d*tau*min(1.08f,turns));break;
   case 3:v=dir(u)*(5.f/radius);break;
   case 4:v=dir(d*tau*(1.05f-abs(1.05f-min(2.1f,turns))));break;
   case 5:v=dir(d*tau*(min(1.f,turns)+clamp((t-duration-.24f)/duration,0.f,1.f)));break;
   case 6:v=t<.5f?V{(t-.5f)*20,0}:dir(d*tau*(t-.5f)/1.1f);break;
   case 7:v={sin(u),.19f*sin(1.898f*u)};break;
   case 8:v={sin(2*u),sin(u)};break;
   case 9:v=dir(min(1.17f,turns)*tau*d)*(1.f-.7f*min(1.f,turns));break;
   case 10:v={1.1f*turns,.91f*sin(u)};break;
   }
   V p=rot(v,phase)*radius;
   p.x=round(p.x);p.y=round(p.y);
   if(w.add(p,1.f/hz,(p-prior).len(),0,62)){if(bad<4)printf("unwanted %d %dHz d%d r%.0f v%d age%.3f laps%.3f\n",mode,hz,d,radius,k,w.arc.age,w.completed);bad++;failures[mode]++;break;}
   prior=p;
  }
  cases++;
 }
 for(int i=0;i<11;i++)if(failures[i])printf("mode %d x%d\n",i,failures[i]);
 printf("non-gesture %d false positives in %d cases\n",bad,cases);
 require(!bad,"unrelated gesture activated the fall");
}
// Test the outgoing desktop layer itself, including antialiasing at the
// user's effective DPI. The golden star colour must remain visible during
// the second half of an overrun, then completely disappear on recovery.
struct TumbleAudit{
 std::atomic<bool> done{false};
 double epoch=0,clock=0,since=0,until=0;
 int count=0,shown=0,missing=0,faults=0;
 float dpi=1,sign=1,scale=56;
 V mid;
 POINT next(){
  if(epoch==0)epoch=seconds();
  clock=seconds()-epoch;
  float lap=clamp(float(clock-.15)/.589f,0.f,6.1f);
  float a=pi+sign*(tau*lap+.134f*sin(2*tau*lap));
  V v=dir(a)*(1+.133f*sin(1.42f*tau*lap));
  v.y*=.764f;
  V at=mid+(v*(scale*1.82f)+V{8,-5}*lap)*dpi;
  return {LONG(round(at.x)),LONG(round(at.y))};
 }
 void present(HDC dc,int w,int h){
  if(clock>7.58){done=true;return;}
  BITMAP b{};
  if(!GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(b),&b)||!b.bmBits||
     b.bmWidth!=w||b.bmHeight!=h||b.bmWidthBytes!=4*w){faults++;return;}
  const auto* px=static_cast<const C*>(b.bmBits);int gold=0,solid=0;
  for(int j=0;j<w*h;j++){
   if(px[j]==0xfff5a608)gold++;
   if((px[j]>>24)>180)solid++;
  }
  count++;
  if(solid<120)missing++;
  if(gold>2){shown++;if(!since)since=clock;until=clock;}
 }
};
inline TumbleAudit* tumbleFrame=nullptr;
inline void tumbleOverlayQA(){
 auto mon=MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY);
 UINT x=96,y=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&x,&y);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(mon,&info);
 auto r=info.rcMonitor;
 for(int dir:{-1,1}){
  TumbleAudit audit;
  audit.mid={float((r.left+r.right)/2),float((r.top+r.bottom)/2)};
  audit.dpi=float(x)/96.f;audit.sign=float(dir);audit.scale=dir>0?62.f:56.f;
  tumbleFrame=&audit;probe::syntheticMouse=[](){return tumbleFrame->next();};
  probe::overlayFrame=[](POINT,HDC h,int w,int y){tumbleFrame->present(h,w,y);};
  Desktop d;Settings s;s.theme=Turtle;s.size=int(audit.scale);
  d.configure(s);d.start(nullptr);d.enable(true);
  double end=seconds()+8;
  while(!audit.done&&seconds()<end)Sleep(5);
  d.shutdown();
  probe::overlayFrame=nullptr;probe::syntheticMouse=nullptr;tumbleFrame=nullptr;
  printf("overlay %d px sign %d: gold in %d/%d frames at %.2f..%.2f s, missing %d, faults %d\n",
   s.size,dir,audit.shown,audit.count,audit.since,audit.until,audit.missing,audit.faults);
  require(audit.done&&!audit.missing&&!audit.faults&&audit.shown>17&&
      audit.since>1.83&&audit.until<7.25&&audit.until-audit.since>1.0,"desktop tumble not clearly visible");
 }
}
inline void twoWaysQA(){
 Paint g;Surface s;s.create(g,936,681);
 g.begin();g.clear(0xffffff,1);
 for(int id=0;id<Count;id++)for(int k=0;k<4;k++){
  bool little=(k%2)!=0;float size=little?56.f:112.f;
  int side=k<2?-1:1;
  Pet m;m.cfg.size=int(size);m.cfg.theme=id;
  V point{78.f+156*id,84.f+170*k};
  g.fill(around(point,77,84),little?0x202126:themes[id].paper);
  V c=point+V{0,.12f*size};
  auto target=[&](float t){
   V r=dir(pi+tau*side*min(t/.61f,5.09f))*(size*.69f);
   r.y*=.74f;return c+r;
  };
  m.reset(target(0));
  for(int j=1;j<=336;j++)m.advance(target(j/60.f),1.f/60);
  require(m.dizzy.down>.99f&&m.dizzy.side*side<0,"incomplete mirrored fall");
  m.paint(g);
 }
 check(g.end());snap(L"../checks/compare.png",s);
}
// A standalone loop of the same path as the play button. Open on the
// expression so a static thumbnail still shows the concealed response.
inline void tumbleReel(bool audit){
 constexpr float scale=1.5f;
 constexpr int cycle=370,lead=252,steps=2;
 if(!audit)_setmode(_fileno(stdout),_O_BINARY);
 Paint g;Surface s;s.create(g,672,372);
 Pet m;m.cfg.theme=Turtle;m.cfg.size=119;m.screen=rect(0,0,448,248);
 auto c=palette(Turtle,false);
 V middlePoint{224,136};
 m.reset(Studio::demoPoint(0,middlePoint,119));
 int n=0,visible=0,clipped=0,wrong=0;
 vector<V> first,last;vector<int> parts;
 for(int f=0;f<=cycle;f++){
  int tick=(cycle+lead+f)*steps;
  while(n<=tick){
   float t=(n%(cycle*steps))*.01f;
   // Match the animation phase of the breathing clip. Pointer motion,
   // skeleton updates, gesture recognition and recovery stay at 100 Hz.
   float idle=model(Turtle).clip(0).duration;
   float trim=round(cycle*.02f/idle)*idle-cycle*.02f;
   m.time+=trim*(smooth(.38f,1.19f,t)-smooth(.38f,1.19f,t-.01f));
   if(n%(cycle*steps)==15){m.life.turn=6;m.dizzy.turns.dice=0x51f15e;}
   m.advance(Studio::demoPoint(t,middlePoint,119),.01f);
   n++;
  }
  if(audit&&(f==0||f==cycle))fprintf(stderr,"seam t%.4f idle%.4f act%d flip%d life%d yaw%.4f pos%.2f/%.2f g%.4f age%.4f lead%.4f dur%.4f\n",
    m.time,m.idle,int(m.anim.type),int(m.life.side),m.life.turn,m.view.yaw,m.anchor.x,m.anchor.y,m.gait,m.dizzy.age,m.dizzy.leadTime,model(Turtle).clip(0).duration);
  if(f==0)landmarks(m,first,parts);
  if(f==cycle){landmarks(m,last,parts);break;}
  if(m.dizzy.down>.90f)visible++;
  g.begin(scale);g.clear(0xdaf3ff,1);
  ball(g,{22.5f,22.5f},8.6f,c.deep,0x59cbfb,White);
  g.text(L"杰尼龟",{38,22.3f},14,c.deep,1,Paint::Title);
  g.text(L"转晕彩蛋",{89,22.3f},12.4f,c.deep,.69f,Paint::Medium);
  auto& d=m.dizzy;
  float t=float((f+lead)%cycle)/50.f;
  auto caption=d.active()?(d.age<.15f?L"原地打转":d.age<1.53f?L"转晕了":L"慢慢起身"):
       (t<2.68f?L"快速绕圈":L"恢复跟随");
  g.fill(rect(355,11,80,24),White,.72f,12);
  g.text(caption,{395,22.6f},12.2f,c.deep,1,Paint::Title,.5f);
  g.text(L"松开按键，同向快速画圈，随机在第 3～5 圈转晕",{224,226},12.3f,c.deep,.89f,Paint::Medium,.5f);
  m.paint(g,false,7);
  check(g.end());
  auto b=m.body.outlineBox;
  if(m.placed.y+b.top<5||m.placed.y+b.bottom>214||m.placed.x+b.left<10||m.placed.x+b.right>438)clipped++;
  auto ink=reinterpret_cast<const C*>(s.bits)[int(m.tip.y*scale)*s.w+int(m.tip.x*scale)];
  if((ink&0xffffff)!=themes[Turtle].accent)wrong++;
  if(audit){
   if(f==0||f==48||f==79||f==127||f==153||f==187||f==199||f==213||f==cycle-1)
    snap((L"../checks/tumble"+std::to_wstring(f)+L".png").c_str(),s);
  }else{
   size_t bytes=size_t(s.w)*s.h*4;
   if(fwrite(s.bits,1,bytes,stdout)!=bytes)throw std::runtime_error("gif encoder unavailable");
  }
 }
 float error=0;
 for(int j=0;j<int(first.size());++j)error=max(error,(first[j]-last[j]).len());
 fprintf(stderr,"Tumble loop %d frames, %d down, %d clipped, %d marker errors, max joint seam %.4f px\n",
    cycle,visible,clipped,wrong,error);
 require(visible>=56&&!clipped&&!wrong&&error<.4f,"tumble presentation");
}
inline void panelOrbitQA(){
 int falls=0,touched=0,visible=0;
 for(int id=0;id<Count;id++)for(int hz:{60,144})for(int direction:{-1,1})
 for(float r:{26.f,64.f,98.f,138.f,155.f}){
  Studio u;u.cfg.theme=id;u.cfg.size=56;u.nativePin=true;
  float caught=0,seen=0;bool gaveUp=false;
  V center{360,184};
  auto path=[&](float time){
   float a=pi+tau*direction*min(5.12f,time/.585f);
   V q=center+dir(a)*r;
   return V{round(q.x),round(q.y)};
  };
  u.point(path(0));u.tick(.04f);
  for(int i=1;i<7.95f*hz;i++){
   float t=float(i)/hz;
   V p=path(t);
   if(t>3.12f)p={-999,-999};
   u.point(p);
   u.tick(1.f/hz);
   if(u.live())require(u.pet.tip.x==p.x&&u.pet.tip.y==p.y,"panel cursor lag");
   if(t<2.98f&&!u.live())touched++;
   if(u.pet.dizzy.active()&&caught<=0)caught=t;
   if(u.pet.dizzy.down>.90f&&u.liveEase>.985f)seen+=1.f/hz;
   if(t>3.12f&&u.live())gaveUp=true;
  }
  if(caught>0)falls++;
  if(seen>1.02f)visible++;
  if(caught<=0||seen<=1.02f)printf("panel missed #%d %dHz d%d r%.1f onset %.2f down %.2f\n",id,hz,direction,r,caught,seen);
  require(!gaveUp&&!u.previous&&!u.playing&&u.liveEase<.01f,"preview kept control on exit");
 }
 printf("panel: %d triggers, %d fully visible, %d input samples brushing rim\n",falls,visible,touched);
 require(falls==Count*20&&visible==falls&&touched>0,"preview lost wide loops");
}
inline void demoQA(){
 int hit=0,recover=0,events=0,plays=0;
 Paint g;Surface surf;surf.create(g,720,634);
 for(int id=0;id<Count;id++)for(int hz:{30,60,144,240}){
  Studio u;u.cfg.theme=id;u.cfg.night=hz==144;u.cfg.size=hz==30?32:hz==240?112:62;
  u.cfg.power=hz==30?0:hz==240?100:56;
  u.cfg.keep=hz==144;u.cfg.effects=hz!=30;
  auto initial=u.cfg;
  u.onSwitch=[&]{events++;};u.onChange=[&]{events++;};
  V play=middle(u.box(ShowDizzy));
  require(u.which(play)==ShowDizzy&&u.which({245,27})==TitleBar,"demo or drag area not reachable");
  u.tick(1.f/hz);
  auto draw=[&](wstring name){
   g.begin();u.render(g);check(g.end());
   snap((L"../checks/"+name+L".png").c_str(),surf);
  };
  if(id==Turtle&&hz==60)draw(L"panel");
  u.press(play,1,false);u.release(play,1);
  require(u.playing&&!u.live(),"demo button failed");
  float visible=0,stars=0,rotation=0;
  bool fell=false,awake=false;
  for(int j=1;j<int(hz*7.54f);j++){
   float sec=float(j)/hz;
   if(j==hz/2)u.point({-999,-999});
   if(j==hz)u.point({360,184});
   float prior=u.pet.view.yaw;
   u.tick(1.f/hz);
   if(u.playing){
    require(!u.live()&&u.pet.id==id,"demo broke on hover or exit");
    const auto& d=u.pet.dizzy;
    if(d.down>.90f){visible+=1.f/hz;fell=true;}
    if(d.lights>.8f&&u.pet.cfg.effects)stars+=1.f/hz;
    if(fell&&!d.active())awake=true;
    if(d.down<.12f&&!fell)rotation+=wrap(u.pet.view.yaw-prior);
    if((hz==60&&j==303)||(id==Turtle&&hz==144&&j==728))draw(L"drop"+std::to_wstring(id)+L"-"+std::to_wstring(hz));
   }
  }
  if(fell)hit++;if(awake)recover++;plays++;
  require(visible>1.f&&awake&&abs(rotation)>tau*5.6f&&stars>=(initial.effects?1.03f:0.f),"missing or too short demo");
  require(!u.playing&&u.live()&&u.pet.cfg.size==initial.size&&u.pet.id==id,"preview control did not return");
  require(u.cfg.keep==initial.keep&&u.cfg.power==initial.power&&u.cfg.size==initial.size&&u.cfg.effects==initial.effects,"demo altered user settings");
  u.act(ShowDizzy);u.tick(.06f);u.act(ShowDizzy);
  require(u.playing&&u.demoTime<.001f,"replay failed");
  u.press({310,179},1,false);u.tick(.03f);
  require(!u.playing&&u.live()&&u.pet.down,"stage cannot reclaim the preview");
  u.release({310,179},1);
 }
 require(!events&&hit==plays&&recover==plays,"preview modified desktop");
 printf("demo button %d/%d complete falls, %d natural recoveries, %d settings or desktop changes\n",hit,plays,recover,events);
}
inline void freehandQA(){
 for(float period:{.39f,.576f,.715f,.98f,1.24f}){
  int triggers=0,falls=0,tests=0,bad=0;
  float first=10,last=0,shortest=10,fast=0;
  for(int hz:{60,144})for(int sign:{-1,1})for(int variety=0;variety<3;variety++)for(float r:{25.f,43.f,73.f,108.f,152.f}){
   Pet p;p.cfg.theme=Turtle;p.cfg.size=62;
   float dpi=variety?1.5f:1.f,dt=1.f/hz,t=0;
   V c{520,360};
   float init=variety*.9f;
   auto position=[&](float t){
    float u=min(t/period,5.32f);
    float a=init+sign*(u*tau+.22f*sin(tau*2*u)+.098f*sin(tau*3.1f*u));
    float reach=r*(1+(variety+1)*(.055f*sin(tau*1.76f*u)+.018f*sin(tau*3.42f*u)));
    V ray=dir(a)*reach;ray.y*=.93f-.123f*variety;
    V q=c+ray+V{11.f*variety,-5.f*variety}*u;
    return V{round(q.x*dpi),round(q.y*dpi)}/dpi;
   };
   V start=position(0);
   p.reset(start);
   float seen=0,delay=-1;
   V lastMove=p.anchor;
   int n=0;
   while(t<5.32f*period+4.42f){
    dt=(1+.19f*sin(n*1.715f))/hz;t+=dt;n++;
    V q=position(t);
    p.advance(q,dt);
    if((p.tip-q).len2()>1.e-6f)bad++;
    if(p.dizzy.active()&&delay<0){delay=t;first=min(t,first);last=max(t,last);triggers++;}
    if(p.dizzy.down>.90f)seen+=dt;
    if(p.dizzy.active())fast=max(fast,(p.anchor-lastMove).len()/(62*dt));
    lastMove=p.anchor;
   }
   if(seen>1.08f){falls++;shortest=min(shortest,seen);}
   else if(period<.75f)printf("miss at %.3f, %d Hz, dir %d r%.0f variant %d start %.2f down %.3f\n",period,hz,sign,r,variety,delay,seen);
   tests++;
  }
  printf("wrist %.3f sec: %d/%d triggered, %d visibly down, start %.2f..%.2f min down %.2f peak speed %.1f, lost %d\n",
    period,triggers,tests,falls,first,last,shortest,fast,bad);
  require(!bad&&triggers==(period<.75f?tests:0)&&triggers==falls,"freehand recognition or fall visibility");
 }
}
}
