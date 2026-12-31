#pragma once
#include "revision.hpp"
namespace trail {
// Track the actual head, plastron and tail vertices before ground
// clamping. Flattening a tail against the floor is not a valid contact.
inline void shellCheck(){
 auto& m=model(Turtle);
 for(float period:{.315f,.404f,.56f,.71f})for(int target:{3,4,5})for(int sign:{-1,1})for(int hz:{60,144,240}){
  float worstPen=0,stillPen=0,clearance=1,maxShell=0,maxHead=0,maxTail=0,peakSpeed=0,worstAge=0;
  int clipped=0,buried=0,samples=0;
  Pet p;p.cfg.theme=Turtle;p.cfg.size=62;
  // The public gesture needs 3, 4 or 5 complete turns. Exercise each
  // threshold, then leave time for the remaining turns and the fall.
  p.dizzy.turns.dice=target==5?0x51f15e:target==4?0x9e3779b8:0x6d2b79f5;
  V c{512,340};
  auto point=[&](float t){V u=dir(pi+sign*tau*min(float(target)+.05f,t/period));return c+u*(.73f*62);};
  p.reset(point(0));V last{};float prior=0;
  for(int j=1;j<=8*hz;j++){
   p.advance(point(j/float(hz)),1.f/hz);
   auto& f=p.dizzy;auto& v=p.view;
   if(f.active())require(f.laps==target,"incorrect turn threshold");
   if(!f.active()||f.age < -.085f||f.age>2.02f)continue;
   Mat bones[maxBones];m.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   Projection cam(v,Turtle);
   float unit=themes[Turtle].unit;
   float shell=2,head=2,tail=2;
   V sum{};int total=0,n=0;
   for(auto& a:m.vertices){
    int bone=a.bone[0];
    if(bone!=2&&bone!=3&&!(bone>=12&&bone<=14))continue;
    Vec q{};
    for(int k=0;k<4&&a.w[k];k++)q+=bones[a.bone[k]].point(a.pos)*a.w[k];
    float h=(cam.up.dot(q-cam.center)-v.floorZ)/unit;
    if(bone==2)shell=min(shell,h);
    else if(bone==3)head=min(head,h);
    else{
     if(h<-.0003f)n++;
     tail=min(tail,h);
     if(bone==14){sum+=cam.apply(q,v);total++;}
    }
   }
   V end=sum/(unit*total);
   if(f.age>.185f&&prior>0)peakSpeed=max(peakSpeed,(end-last).len()*hz);
   last=end;prior=f.age;
   if(-tail>worstPen){worstPen=-tail;worstAge=f.age;}
   clipped+=n>0;
   if(f.age>=.704f&&f.age<1.432f){
    stillPen=max(stillPen,-tail);buried+=n;
    maxShell=max(maxShell,shell);maxHead=max(maxHead,head);
    maxTail=max(maxTail,tail);clearance=min(clearance,tail);
    samples++;
   }
  }
  printf("period %.3f flip %d turns %d @%d: clamped %d peak %.4f at %.3f tail range %.4f..%.4f shell %.4f cheek %.4f buried %d speed %.2f/s\n",period,sign,target,hz,clipped,worstPen,worstAge,clearance,maxTail,maxShell,maxHead,buried,peakSpeed);
  require(samples>hz*.66f&&buried==0&&clipped==0&&stillPen<.0001f&&peakSpeed<8.f&&
          maxTail<.065f&&maxShell<.02f&&maxHead<.026f,"shell contact or crushed curl");
 }
}

inline void angleSheet(){
 Paint g;Surface s;s.create(g,8*188,7*167);g.begin();g.clear(White,1);
 for(int j=0;j<56;j++){
  int id=Bulb;
  Pet p;p.cfg.theme=id;p.cfg.size=93;
  V center{415,318},d=dir(pi*.5f-j*tau/48.f);
  V start=center-d*185;
  p.reset(start);p.event(Event::Down);
  for(int i=1;i<=150;i++)p.advance(mix(start,center,min(i/86.f,1.f)),1/120.f);
  if(j>=48){
   p.reset(start);
   V path=dir(pi*.5f-(j-48)*tau/8.f)*185;
   for(int i=1;i<=98;i++)p.advance(center-path*(1-min(i/90.f,1.f)),1/120.f);
   p.event(Event::Down);p.advance(center,.016f);p.event(Event::Up);
   for(int i=0;i<13;i++)p.advance(center,1/120.f);
   p.event(Event::Down);p.advance(center,.016f);p.event(Event::Up);
   for(int i=0;i<22;i++)p.advance(center,1/120.f);
   require(p.view.vines>.66f,"double tap not visible");
   p.sparks.clear();
  }
  V mid{94.f+188*(j%8),83.5f+167*(j/8)};
  V offset=mid-mix(p.anchor,p.tip,.19f);p.anchor+=offset;p.tip+=offset;
  g.fill(around(mid,93.7f,83.1f),j%2?0x222430:themes[id].paper);
  p.paint(g);
 }
 check(g.end());snap(L"../checks/sides.png",s);
}
inline void flashSheet(){
 Paint g;Surface s;s.create(g,8*181,5*167);g.begin();g.clear(White,1);
 for(int r=0;r<5;r++){
  Pet p;p.cfg.theme=Pika;p.cfg.size=r<3?91:56;
  V center{420,335},d=dir(pi*.5f-(r%3)*pi/4.f);
  V start=center-d*234;
  p.reset(start);p.event(Event::Down);
  for(int i=1;i<=295;i++){
   p.advance(mix(start,center,min(i/108.f,1.f)),1/240.f);
   int j=i-int(240*(.733f+(r>=3?.013f:0)));
   if(j<0||j%10||j>70)continue;
   j/=10;
   V mid{90.5f+181*j,83.5f+167*r};
   V offset=mid-p.anchor+V{0,r==2?6.f:23.f};
   p.anchor+=offset;p.tip+=offset;
   g.fill(around(mid,90.f,83.f),r%2?0x222430:themes[Pika].paper);
   p.paint(g);
   p.anchor=p.anchor-offset;p.tip=p.tip-offset;
  }
 }
 check(g.end());snap(L"../checks/sparks.png",s);
}
inline void arcCheck(){
 Body body;View v;
 body.visible[0]=body.visible[1]=1;
 for(int hz:{60,144,240}){
  float first=2,peak=0,overlap=0,streak=0,longest=0,lit=0,dark=0;
  int flashes=0;bool last=false;
  float small=2,big=0,wide=0,tight=2,zig=-1,zag=1;
  for(int i=0;i<6*hz;i++){
   v.charge=1;v.chargeAge=i/float(hz);
   CheekFlash a(v,body,0),b(v,body,1);
   if(a.alpha>.75f){
    small=min(small,a.reach);big=max(big,a.reach);
    wide=max(wide,a.bend);tight=min(tight,a.bend);
    zig=max(zig,a.kink);zag=min(zag,a.kink);
   }
   bool on=max(a.alpha,b.alpha)>.25f;
   if(on&&!last)flashes++;
   last=on;
   peak=max(peak,max(a.reach,b.reach));
   if(on){
    lit+=1.f/hz;streak+=1.f/hz;longest=max(longest,streak);
    first=min(first,v.chargeAge);
   }else streak=0;
   if(a.alpha>.22f&&b.alpha>.22f)overlap+=1.f/hz;
   if(max(a.alpha,b.alpha)<.001f)dark+=1.f/hz;
  }
  printf("arcs @%d: first %.3f lit %.3f overlap %.3f clear %.3f longest %.3f groups %d reach %.3f\n",
         hz,first,lit,overlap,dark,longest,flashes,peak);
  require(first>=.2f&&first<.31f&&longest<.20f&&dark>1.5f&&lit>1.65f&&overlap<lit-.198f&&
          peak<.26f&&flashes>=20,"discharge timing");
  require(big-small>.047f&&wide-tight>.069f&&zig-zag>.109f,"stiff or unchanging zigzag");
 }
 // Check the actual projected stroke, not just the flash envelope.
 // With a fixed head pose, changing the clock may move the interior
 // knots and the tip along its ray, but cannot swivel either bolt.
 {
  Pet pet;pet.cfg.theme=Pika;pet.reset({430,370});pet.event(Event::Down);
  for(int j=0;j<95;j++)pet.advance({430.f,370.f+j},1/120.f);
  const Rig& rig=model(Pika);
  float drift=0,skew=0;int count=0,visible=0;
  float narrow=180,wide=0;int corners=0;
  for(float size:{32.f,62.f,112.f})for(int a=-12;a<=12;a++){
   View v=pet.view;v.yaw=a*pi/12.f;
   v.pitch=.28f+.12f*cos(2*v.yaw);v.roll=.20f*sin(v.yaw);
   v.headYaw=.209f*sin(v.yaw*2);v.detail.headPitch=.12f*cos(v.yaw);
   v.charge=1;
   Body actual;actual.render(Pika,pet.rig.pose,v,size);
   Mat b[maxBones];rig.skin(pet.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   Projection camera(v,Pika);
   for(int k=0;k<2;k++){
    if(actual.visible[k]<.03f)continue;
    visible++;
    Vec base=rig.cheek[k],tip=base+Vec{k?.91f:-.91f,-.657f,-.355f}*.11f;
    auto screen=[&](Vec q){return camera.apply(b[5].point(q),v)*(size/themes[Pika].unit);};
    V root=screen(base),direction=(screen(tip)-root).unit();
    for(int step=0;step<215;step++){
     v.chargeAge=step/144.f;
     CheekFlash flash(v,actual,k);
     if(flash.alpha<.01f)continue;
     V stroke[4];flash.stroke(actual,k,{},size,stroke);
     V line=(stroke[3]-stroke[0]).unit();
     if(a==0 && size>=62.f){
      for(int j=1;j<=2;j++){
       V back=(stroke[j-1]-stroke[j]).unit(),ahead=(stroke[j+1]-stroke[j]).unit();
       float degrees=acosf(clamp(back.dot(ahead),-1.f,1.f))*180.f/pi;
       narrow=min(narrow,degrees);wide=max(wide,degrees);corners++;
      }
     }
     drift=max(drift,(stroke[0]-root).len());
     skew=max(skew,(line-direction).len());count++;
    }
   }
  }
  printf("cheek binding %d patches, %d strokes, root error %.6f px, ray error %.6f, width %.2fpx\n",
         visible,count,drift,skew,CheekFlash::widthFor(62.f));
  printf("front bolt %d corners %.2f..%.2f degrees\n",corners,narrow,wide);
  require(corners>=700&&narrow>15.f&&wide<52.f,"rounded or collapsed lightning zigzag");
  require(visible>=63&&count>6200&&skew<.00015f&&drift<.001f,"bolt left its local head ray");
  require(CheekFlash::widthFor(62.f)<1.1f&&CheekFlash::yellow==0xffff16,"heavy or dim bolt");
 }
 body.visible[0]=body.visible[1]=0;
 v.chargeAge=.31f;
 for(int k=0;k<2;k++)require(CheekFlash(v,body,k).alpha==0,"hidden cheek spark");
 Pet p;p.cfg.theme=Pika;p.cfg.effects=false;p.reset({320,218});p.event(Event::Down);
 for(int k=0;k<150;k++){
  p.advance({320.f+k,218},1/120.f);
  require(p.view.charge==0,"disabled sparks still firing");
 }
}
// A camera orbit may hide one whip behind the other but cannot change
// the shape in bulb-local space. Test both skins, including the caps.
inline void vineCheck(){
 auto& m=model(Bulb);float unit=themes[Bulb].unit;
 auto identity=Mat::local({{}, {0,0,0,1}, {1,1,1}});
 vector<Vec> local(m.vertices.size());
 for(int i=0;i<int(m.vertices.size());i++)if(m.parts[i]>=3){
  Vec n;
  Vine::side(m.parts[i]-3).skin(m.vertices[i],identity,1,local[i],n);
 }
 for(int hz:{60,144,240})for(bool drag:{false,true}){
  float deviation=0,low=2,drift=0,step=0,root=0,hit=0,cruise=0;
  int samples=0,front=0,back=0;
  for(int sign:{-1,1})for(int size:{32,56,112}){
   Pet p;p.cfg.size=size;p.cfg.theme=Bulb;
   V c{520,420},held=c+V{size*1.6f,0};
   p.reset(held);p.event(Event::Down);
   V last[2]{};bool have=false;
   for(int j=1;j<=int(2.86f*hz);j++){
    float t=j/float(hz),turn=sign*tau*(t-.55f);
    V point=drag&&t>.55f?c+dir(turn)*(size*1.6f):held;
    p.advance(point,1.f/hz);
    if(t<.55f)continue;
    auto v=p.view;
    require(v.snare>.9999f,"incomplete hold");
    if(!drag){v.yaw=turn;v.pitch=.38f+.296f*cos(turn);v.roll=.19f*sin(turn);}
    Projection cam(v,Bulb);
    Mat bone[maxBones];m.skin(p.rig.pose,bone,v.headYaw,v.tailYaw,v.tailLift,v.detail);
    auto& bulb=bone[Vine::bulb];
    auto screen=[&](Vec q){return cam.apply(bulb.point(q),v)/unit;};
    V middle{},start[2]{};
    for(int k=0;k<2;k++){
     float s=k?1.f:-1.f;
     auto& a=Vine::side(k);
     start[k]=screen(a.root);
     root=max(root,(a.root-Vec{s*.1196f,.3426f,-.02205f}).len());
     V elbow=screen(a.joint),end=screen(a.along(v.snare));
     if(have)step=max(step,(last[k]-elbow).len()*hz);
     last[k]=elbow;
     middle+=end*.5f;
     for(int n=0;n<=Vine::steps;n++){
      Vec t0;a.eval(n/float(Vine::steps),&t0);
      require(abs(t0.len()-1)<.001f&&abs(a.normal[n].len()-1)<.002f&&abs(t0.dot(a.normal[n]))<.003f,"twisted whip");
     }
    }
    if(start[0].x>start[1].x)back++;else front++;
    if(samples%10==0)for(int i=0;i<int(m.vertices.size());i++)if(m.parts[i]>=3){
     Vec actual,n;
     Vine::side(m.parts[i]-3).skin(m.vertices[i],bulb,v.snare,actual,n);
     low=min(low,actual.z);
     deviation=max(deviation,(actual-bulb.point(local[i])).len());
    }
    drift=max(drift,(middle-screen(Vine::palm())).len()*size);
    if(drag){
     float delta=(middle*float(size)+p.anchor-p.tip).len();
     hit=max(hit,delta);
     if(t>.74f)cruise=max(cruise,delta);
    }
    have=true;samples++;
   }
  }
  printf("bound @%d drag%d: %d samples, views %d/%d, root %.5f skin %.6f lowest %.3f grip %.6fpx tracking %.3fpx cruise %.3fpx speed %.3f/s\n",
          hz,int(drag),samples,front,back,root,deviation,low,drift,hit,cruise,step);
  require(front>samples*.28f&&back>samples*.28f&&root<.0001f&&deviation<.0001f&&low>.035f&&
          drift<.001f&&hit<3.5f&&cruise<.56f&&step<8.f,"unsteady vine attachment");
 }
}
}
