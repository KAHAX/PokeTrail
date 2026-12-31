#pragma once
#include "gesturescheck.hpp"
namespace trail {
inline void heldAngles(){
 Paint g;Surface s;s.create(g,2048,840);
 g.begin();g.clear(White,1);
 int row=0;
 for(int id:{Pika,Bulb,Ember}){
  for(int j=0;j<8;j++){
   Pet m;m.cfg.size=125;m.cfg.theme=id;
   V point{128.f+256*j,140.f+280*row},d=dir(pi*.5f-j*pi/4.f);
   V mid=point;point+=d*(id==Bulb?42.f:24.f);
   V start=point-d*235;
   m.reset(start);m.event(Event::Down);
   for(int n=1;n<=161;n++)m.advance(mix(start,point,min(1.f,n/85.f)),1/120.f);
   g.fill(around(mid,127,139),j%2?0x242634:themes[id].paper);
   m.paint(g);
  }
  row++;
 }
 check(g.end());snap(L"../checks/held.png",s);
}
inline void landingSheet(){
 Paint g;Surface s;s.create(g,1890,1080);g.begin();g.clear(White,1);
 for(int id=0;id<Count;id++){
  V c{105,113};Pet m;m.cfg.size=117;m.cfg.theme=id;
  auto target=[&](float t){V r=dir(pi-tau*min(t/.61f,5.1f))*(117*.59f);r.y*=.74f;return c+r;};
  m.reset(target(0));int j=0;
  constexpr float ages[]={.138f,.307f,.393f,.474f,.601f,1.08f,1.689f,1.764f,1.89f};
  for(int n=1;n<916&&j<9;n++){
   m.advance(target(n/120.f),1.f/120.f);
   if(!m.dizzy.active()||m.dizzy.age<ages[j])continue;
   V move{float(j*210),float(id*180)};
   g.fill(around(V{105.f,90.f}+move,104.5f,89.5f),j%2?0x292831:themes[id].paper);
   m.anchor+=move;m.tip+=move;
   m.paint(g);
   m.anchor=m.anchor-move;m.tip=m.tip-move;
   j++;
  }
  require(j==9,"landing sequence missing");
 }
 check(g.end());snap(L"../checks/landings.png",s);
}
inline void gripSheet(){
 Paint g;Surface s;s.create(g,1824,1152);
 g.begin();g.clear(White,1);
 for(int r=0;r<6;r++){
  int species[]={Ember,Bulb,Pika};
  int id=species[r%3];
  for(int j=0;j<8;j++){
   Pet m;m.cfg.size=r<3?120:56;m.cfg.theme=id;
   V mid{114.f+228*j,96.f+192*r},point=mid;
   V d=dir(pi*.5f-j*pi/4.f);
   V start=point-d*205;
   if(r<3)start=point;
   m.reset(start);m.event(Event::Down);
   for(int n=1;n<=(r<3?int(10+5*j):98);n++)m.advance(r<3?point:mix(start,point,min(1.f,n/69.f)),1/120.f);
   V move=mid-mix(m.anchor,m.tip,.25f);m.anchor+=move;m.tip+=move;
   for(auto& p:m.sparks)p.p+=move;
   g.fill(around(mid,113,95),j%2?0x242634:0xf4f1ea);
   m.paint(g);
  }
 }
 check(g.end());snap(L"../checks/hand-stages.png",s);
}
inline void edgeShapeQA(){
 Paint g;Surface s;s.create(g,1152,858);g.begin(3.f);g.clear(0xffffff,1);
 for(int row=0;row<6;row++){
  float y=23.5f+47.5f*row;
  g.fill(rect(0,y-23.5f,384,47.5f),row%2?0x22242a:0xf2eee6);
  Pin k=row==0?Pin::Beam:edgePin(row-1);
  for(int j=0;j<10;j++){
   float u=j/9.f;
   pointerShape(g,{20.f+38.25f*j,y},themes[row].accent,k,u);
  }
 }
 check(g.end());snap(L"../checks/edge-preview.png",s);
 int count=0;
 for(int i=0;i<Count;i++){
  InkFrames bank;double start=seconds();require(bank.prepare(themes[i]),"build cursor bank");
  for(int f=0;f<Letter::cacheCount;f++){
   auto p=bank.at(false,f);
   C c=probe::getCenter(p,true);
   require(Letter::code(Letter::type(f),Letter::amount(f))==f,"wrong cursor cache");
   if(c!=themes[i].accent)printf("Colour mismatch #%d f%d: %06x vs %06x\n",i,f,c,themes[i].accent);
   require(c==themes[i].accent,"native pin lost its accent during morph");
   count++;
  }
  printf("Bank #%d %.2f ms\n",i,1000*(seconds()-start));
 }
 printf("%d morph frames with native pin\n",count);
}
inline void flickerReport(){
 for(int id=0;id<6;id++){
  float jump=0,opacity=0,drift=0,resize=0,tip=0;
  for(int hz:{60,144,240})for(int cond:{0,1,2,3}){
   Pet a,b;a.cfg.theme=b.cfg.theme=id;
   a.cfg.size=b.cfg.size=56;
   V origin{277,367};
   a.reset(origin);b.reset(origin);
   float prev=a.opacity,dt=1.f/hz;
   if(cond==1){a.event(Event::Down);b.event(Event::Down);}
   for(int j=1;j<=int(3.55f*hz);j++){
    float t=j*dt;
    bool txt=cond==3?(t>.4f&&t<2.5f):(int(t*14)%2==1);
    V p=cond==0?origin:origin+V{171*t,48*sin(4*t)};
    b.advance(p,dt);
    a.advance(p,dt,false,txt,false,txt);
    float distance=(a.anchor-b.anchor).len();
    jump=max(jump,distance);
    opacity=max(opacity,abs(prev-a.opacity));
    require(abs(prev-a.opacity)<5.32f*dt,"text fade stepped");
    if(t>.80f&&t<2.5f)require(abs(a.opacity-Reading::dim)<1.f/255,"mixed text lost focus");
    if(t>1.f&&t<2.5f)require(abs(a.opacity-Reading::dim)<.0001f,"reading opacity did not settle");
    if(t>3.3f&&cond==3)require(a.opacity>.999f,"text fade failed to recover");
    prev=a.opacity;
    resize=max(resize,abs(a.drawSize()-b.drawSize()));
    drift=max(drift,abs(a.view.yaw-b.view.yaw));
    tip=max(tip,(p-a.tip).len());
   }
  }
  require(jump<.0002f&&resize<.001f&&tip<.001f&&drift<.001f,"text hit altered model");
  printf("text #%d difference %.3f px, step opacity %.4f, resize %.2f px, yaw %.4f, cursor %.2f\n",id,jump,opacity,resize,drift,tip);
 }
}
// Exercise the real desktop thread against private cursor handles and
// a hidden DIB. No system role, physical mouse or settings file is touched.
struct Crossing {
 int faults=0,flips=0,missing=0;
 float step=0,peak=0;
 double last=0;
 V center{};
 void sample(POINT origin,HDC dc,int w,int h){
  BITMAP b{};
  if(!GetObjectW(GetCurrentObject(dc,OBJ_BITMAP),sizeof(b),&b)||!b.bmBits||
      b.bmWidth!=w||b.bmHeight!=h||b.bmWidthBytes!=4*w){faults++;return;}
  const auto* p=static_cast<const C*>(b.bmBits);
  double total=0,x=0,y=0;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int alpha=*p++>>24;if(!alpha)continue;
   total+=alpha;x+=alpha*i;y+=alpha*j;
  }
  if(total<255*70){faults++;return;}
  V q{origin.x+float(x/total),origin.y+float(y/total)};
  double now=seconds();
  if(last>0){
   step=max(step,(q-center).len());
   peak=max(peak,float(now-last));
  }
  center=q;last=now;
  int n=++flips;
  if(n<80){
   probe::mouseX+=2;
   probe::textArea=(n/3)%2;
   if(n%5==2){probe::misses=1;++missing;}
  }else probe::textArea=false;
 }
};
inline Crossing* captureText=nullptr;
inline void edgeRolesQA(){
 auto await=[](auto predicate,const char* what){
  double limit=seconds()+6;
  while(!predicate()&&seconds()<limit)Sleep(2);
  require(predicate(),what);
 };
 for(int i=0;i<5;i++){
  auto c=probe::privateCursor(nullptr,probe::edgeIds[i]);
  require(systemEdge(c)==edgePin(i),"wrong native resize direction");
 }
 probe::watchInk=true;
 Settings s;s.theme=Ember;s.size=56;
 Desktop d;d.configure(s);d.start(nullptr);d.enable(true);
 await([&](){return probe::frame>2&&probe::resizes[4]>0;},"native edge lease");
 int n=probe::frame,idle=probe::edgeExtent[4];
 require(idle>=9,"native resize fallback is too small");
 for(int i:{0,2,1,3,4,0}){
  int before=probe::resizes[i],base=probe::frame;
  probe::sized=i;
  await([&](){return probe::frame-base>=8&&probe::markExtent>=idle*(i==2||i==3?1.22f:1.50f);},"edge did not extend on the native plane");
  require(probe::inkCenter==s.colors().accent&&probe::edgeColor[i]==s.colors().accent,"edge changed hue");
  Sleep(200);int stable=probe::resizes[i];Sleep(90);
  require(stable>before&&probe::resizes[i]==stable,"edge churned while stationary");
  probe::sized=-1;
  await([&](){return probe::markExtent==idle&&probe::activeRGB==s.colors().accent&&probe::edgeExtent[i]==idle;},"stale direction over the arrow");
  Sleep(175);
 }
 probe::watchInk=false;
 require(probe::edgeExtent[0]==idle&&probe::edgeColor[0]==s.colors().accent&&probe::activeRGB==s.colors().accent,"native fallback changed");
 d.enable(false);
 await([&](){return probe::edgeRestores[4]>=1;},"resize restoration");
 // Fail halfway through another lease, after the arrow and text role.
 probe::rejectEdge=3;
 d.enable(true);
 await([&](){return probe::edgeRestores[4]>=2;},"incomplete edge rollback");
 d.shutdown();
 for(int j=0;j<5;j++){
  printf("edge %d installed %d, restored %d\n",j,int(probe::resizes[j]),int(probe::edgeRestores[j]));
  require(probe::edgeRestores[j]==2,"edge restored to wrong role");
 }
 require(probe::restore==2&&probe::linkRestores==2&&probe::beamRestores==2&&
      !probe::wrongRestores&&probe::reloads==2,"wrong native cursor restoration");
 Crossing cross;
 captureText=&cross;
 probe::overlayFrame=[](POINT origin,HDC dc,int w,int h){captureText->sample(origin,dc,w,h);};
 auto mon=MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(mon,&info);
 UINT x=96,y=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&x,&y);
 probe::mouseX=(info.rcMonitor.left+info.rcMonitor.right)/2-80;
 probe::mouseY=(info.rcMonitor.top+info.rcMonitor.bottom)/2;
 Desktop crossings;s.theme=Turtle;crossings.configure(s);crossings.start(nullptr);
 n=probe::frame;crossings.enable(true);
 await([&](){return probe::frame>=n+90;},"text rendering stalled");
 crossings.shutdown();
 probe::overlayFrame=nullptr;captureText=nullptr;
 printf("DIB text crossing %d frames, %d one-frame missing shapes, %d empty presentations, max centroid travel %.2f px, peak frame %.2f ms\n",cross.flips,cross.missing,cross.faults,cross.step,cross.peak*1000);
 require(cross.flips>=90&&cross.missing>=15&&!cross.faults&&cross.step<13.f*x/96.f,
         "desktop blink on change of text cursor");
}
inline void sizeStudioQA(){
 int n=0;
 for(int id=0;id<Count;id++)for(int x:{-1,0,1})for(int y:{-1,0,1}){
  if(!x&&!y)continue;
  Studio u;u.cfg.theme=id;R before=u.sample;
  V p=middle(before)+V{x*.5f*width(before),y*.5f*height(before)};
  u.point(p);
  for(int j=0;j<53;j++)u.tick(1/120.f);
  Pin k=x&&y?(x==y?Pin::Backslash:Pin::Slash):x?Pin::Horizontal:Pin::Vertical;
  require(u.live()&&u.edgeKind()==k&&!u.onText()&&u.pet.letter.form==k&&u.pet.letter.u>.995f,"preview edge missed");
  u.press(p,1,false);
  require(u.resizing(),"did not lock resize axis");
  V end=p+V{8.f*x,y>0?-2.f*y:8.f*y};
  u.point(end);u.tick(.02f);
  require(u.edgeKind()==k&&u.pet.tip.x==end.x&&u.pet.tip.y==end.y,"active drag lost");
  u.release(end,1);
  require(!u.resizing()&&!u.pet.down,"sticky resize");
  require((!x||abs(width(u.sample)-width(before))>5)&&(!y||abs(height(u.sample)-height(before))>1),"no resize");
  u.point(middle(u.sample));
  for(int j=0;j<53;j++)u.tick(1/120.f);
  require(u.onText()&&u.pet.letter.form==Pin::Beam&&u.pet.letter.u>.995f,"text no longer reachable");
  n++;
 }
 printf("%d edge and corner interactions, full centre text access\n",n);
}
// Measure each hand independently against the physical cursor. Also
// check the sockets of the two vines and the projected red cheek colour.
inline void latchQA(){
 Paint g;Surface s;s.create(g,590,512);
 for(int id:{Ember,Bulb,Pika}){
  int count=0,vis=0,red=0,hidden=0,wrong=0;
  float high=0,outer=0,peak=0;
  for(int px:{32,56,112})for(int n=0;n<=24;n++){
   Pet p;p.cfg.size=px;p.cfg.theme=id;
   V at{282,260},d=dir(n*pi/12.f);
   V start=n==24?at:at-d*(px*3.81f);
   p.reset(start);p.event(Event::Down);
   for(int j=1;j<=123;j++)p.advance(mix(start,at,min(1.f,j/92.f)),1/120.f);
   require((p.tip-at).len()<.001f&&p.hang>.992f,"missing physical hold");
   g.begin();g.clear();p.paint(g);check(g.end());
   auto& v=p.view;auto& r=model(id);
   if(id==Ember){
    Mat bones[maxBones];r.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
    float distance[2]={1.e4f,1.e4f};
    for(auto& vert:r.vertices){
     int j=vert.bone[0],k=(j>=28);
     if(!(j>=17&&j<=24||j>=28&&j<=35))continue;
     Vec q{};
     for(int b=0;b<4&&vert.w[b];b++)q+=bones[vert.bone[b]].point(vert.pos)*vert.w[b];
     distance[k]=min(distance[k],(projected(q,p)-p.tip).len());
    }
    float a=min(distance[0],distance[1]),b=max(distance[0],distance[1]);
    high=max(high,a);outer=max(outer,b);
   }else if(id==Bulb){
    require(v.snare>.999f,"vines did not latch");
    V mid=(p.body.tendril[0]+p.body.tendril[1])*.5f+p.placed;
    high=max(high,(mid-p.tip).len());
    peak=max(peak,(p.body.tendril[0]-p.body.tendril[1]).len());
    for(auto x:p.body.tendril)outer=max(outer,(p.placed+x-p.tip).len());
   }else{
    bool back=cos(v.yaw)<-.88f;
    if(back)hidden++;
    if(back&&(p.body.visible[0]>.05f||p.body.visible[1]>.05f))wrong++;
    for(int k=0;k<2;k++)if(p.body.visible[k]>.4f){
     V a=p.body.cheek[k];int X=int(round(a.x-p.body.offX)),Y=int(round(a.y-p.body.offY));
     bool patch=false;
     for(int y=max(0,Y-2);y<=min(p.body.H-1,Y+2);y++)for(int x=max(0,X-2);x<=min(p.body.W-1,X+2);x++){
      auto col=vec(p.body.pixels[y*p.body.W+x]);
      if(col.x>124&&col.x>1.57f*col.y&&col.y<151&&col.z<118)patch=true;
     }
     vis++;red+=patch;
    }
   }
   p.event(Event::Up);
   for(int j=1;j<=65;j++)p.advance(at,1/120.f);
   require(p.view.charge<.001f&&p.view.snare<.001f&&p.gripWeight.x<.001f,"effect stuck");
   count++;
  }
  printf("grab #%d %d angles and sizes, near %.2f outer %.2f span %.2f red %d/%d, backside %d/%d\n",
    id,count,high,outer,peak,red,vis,wrong,hidden);
  if(id==Ember)require(high<6.4f&&outer<6.9f,"hands missed pin");
  if(id==Bulb)require(high<2.6f&&outer<5.1f&&peak<9.1f,"sliding vine");
  if(id==Pika)require(vis>=38&&red==vis&&!wrong&&hidden>=7,"arc off red marking");
 }
}
inline void floorQA(){
 for(int id=0;id<Count;id++){
  int total=0;
  float drift=0,swing=0,clearance=0,flat=0,jerk=0;
  for(int hz:{60,144,240})for(int sign:{1,-1})for(int px:{36,56,112}){
   Pet p;p.cfg.theme=id;p.cfg.size=px;
   V c{480,410},last{},step{};
   auto point=[&](float t){V u=dir(pi+sign*tau*min(5.1f,t/.566f));return c+u*(.74f*px);};
   p.reset(point(0));
   float age=0,base=0;
   for(int j=1;j<=int(7.5f*hz);j++){
    p.advance(point(j/float(hz)),1.f/hz);
    auto& f=p.dizzy;auto& v=p.view;
    if(!f.active()||f.age<.01f)continue;
    Projection camera(v,id);
    float y=p.anchor.y-v.floorZ*v.zoom*cos(v.pitch)*px/themes[id].unit;
    if(f.age>.3f&&f.age<.94f){
     V d=p.anchor-last;jerk=max(jerk,(d-step).len()/px);step=d;
    }else step=p.anchor-last;
    last=p.anchor;
    if(f.age>.77f&&f.age<1.46f){
     if(age==0)base=y;
     age+=1.f/hz;
     drift=max(drift,abs(y-base)/px);
     flat=max(flat,abs(v.roll));
     swing=max(swing,abs(v.fall));
     float z=10000;
     for(auto q:f.contactPoints)z=min(z,q.z);
     clearance=max(clearance,abs(z-v.floorZ));
     require(v.contact>.999f&&v.shadow>.6f&&v.span>.20f,"no weight on floor");
     if(id!=Karp)require(camera.up.z<.24f&&abs(camera.up.y)>.15f,"flat cutout rotation");
     total++;
    }
   }
   require(age>.60f&&!p.dizzy.active()&&abs(p.view.fall)<.001f,"floor release");
  }
  printf("floor #%d %d contacts, max separation %.6f, settled floor drift %.4f body, bend %.2f rad, 2D roll %.3f rad, acceleration %.3f\n",id,total,clearance,drift,swing,flat,jerk);
  require(clearance<.001f&&drift<.014f&&flat<.01f&&jerk<.08f,"unstable landing");
 }
}
inline void edgeLatch(){
 Paint g;Surface s;s.create(g,640,520);
 for(int id:{Ember,Bulb}){
  float worst=0,travel=0,maxPw=0,maxDyn=0;
  for(int px:{32,56,112})for(int n=0;n<8;n++){
   Pet p;p.cfg.size=px;p.cfg.theme=id;
   p.screen=rect(0,0,640,520);V mid=middle(p.screen);
   V d=dir(n*pi/4);
   V to=mid+V{318*signf(d.x)*float(abs(d.x)>.5f),258*signf(d.y)*float(abs(d.y)>.5f)};
   p.reset(mid);p.event(Event::Down);V last{};
   for(int i=1;i<=127;i++){
    V point=mix(mid,to,smooth(0,.84f,i/120.f));
    p.advance(point,1/120.f);
    if(i<47||i%4!=3)continue;
    g.begin();g.clear();p.paint(g);check(g.end());
    V shift=p.placed-p.anchor;
    auto& v=p.view;auto& r=model(id);
    float dist=1000;
    if(id==Ember){
     Mat bones[maxBones];r.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
     for(auto& a:r.vertices){
      int j=a.bone[0];
      if(!(j>=17&&j<=24||j>=28&&j<=35))continue;
      Vec q{};for(int z=0;z<4&&a.w[z];z++)q+=bones[a.bone[z]].point(a.pos)*a.w[z];
      dist=min(dist,(projected(q,p)+shift-p.tip).len());
     }
    }else dist=((p.body.tendril[0]+p.body.tendril[1])*.5f+p.placed-p.tip).len();
    if(i==127){
     worst=max(worst,dist);maxPw=max(maxPw,dist/px);
    }else if(i<73)maxDyn=max(maxDyn,dist);
    if(i>47)travel=max(travel,(p.placed-p.tip-last).len()/px);
    last=p.placed-p.tip;
   }
  }
  require(maxPw<.133f&&maxDyn<8.1f&&travel<.232f,"contact lost at monitor edge");
  printf("edges #%d farthest %.2f px or %.3f, moving %.2f px, travel %.3f\n",id,worst,maxPw,maxDyn,travel);
 }
}
}
