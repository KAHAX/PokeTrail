#pragma once
#include "daily.hpp"
namespace trail {
inline V scripted(float t,int kind){
 if(kind==0)return everyday(t);
 if(kind==1){
  V p{325,292};
  float f=t-floor(t);
  return p+V{11.f,5.f}*((smooth(.0f,.15f,f)-smooth(.3f,.48f,f))*((int(t)&1)?1.f:-1.f));
 }
 if(kind==2)return V{412+184.f*cos(5.35f*t),346+80.f*sin(7.17f*t)};
 if(kind==3)return V{532.f+370*cos(t*2.4f),355+130.f*sin(3.2f*t)};
 return V{.45f*cos(1.83f*t),.45f*sin(1.83f*t)}*62+V{650,500};
}
inline V projected(Vec p,const Pet& m){
 auto& v=m.view;
 return Projection(v,m.id).apply(p,v)*(m.drawSize()/themes[m.id].unit)+m.anchor;
}
// Project a distributed sample of skinned vertices. Unlike root-only tests
// this measures the actual face, ears and tail seen on a turn.
inline void landmarks(const Pet& m,vector<V>& q,vector<int>& tags){
 auto& model=trail::model(m.id);Mat bones[maxBones];
 model.skin(m.rig.pose,bones,m.view.headYaw,m.view.tailYaw,m.view.tailLift,m.view.detail);
 q.clear();tags.clear();
 int every=max(1,int(model.vertices.size()/325));
 for(size_t j=0;j<model.vertices.size();j+=every){
  if(model.parts[j]>=2)continue;
  auto& v=model.vertices[j];Vec p{};
  for(int k=0;k<4&&v.w[k];k++)p+=bones[v.bone[k]].point(v.pos)*v.w[k];
  int b=v.bone[0],tag=0;
  while(b>=0){
   int a=model.bones[b].tag;
   if(a==5||a==1){tag=a;break;}
   b=model.bones[b].parent;
  }
  tags.push_back(tag);
  q.push_back(projected(p,m));
 }
}
struct Gauge{
 vector<float> values;float peak=0,stamp=0;
 void add(float v,float t){values.push_back(v);if(v>peak){peak=v;stamp=t;}}
 float percentile(float p){
  if(!values.size())return 0;
  auto k=values.begin()+int((values.size()-1)*p);std::nth_element(values.begin(),k,values.end());return *k;
 }
 float all()const{return std::accumulate(values.begin(),values.end(),0.f);}
};
struct Pulse{
 Gauge heading,dr,ddr,ddh,ddt,ddd,ddAngle,peakHead,peakTail;
 vector<V> prev,priorV,acc;
 V anchor,dAnchor;
 float yaw=0,vYaw=0;
 void add(const Pet& m,float t){
  vector<V> q;vector<int> tags;
  landmarks(m,q,tags);V da=m.anchor-anchor;float dy=wrap(m.view.yaw-yaw);
  if(prev.size()){
   float h=0,tail=0,mh=0,mt=0,jerk=0;int hn=0,tn=0;
   for(size_t j=0;j<q.size();j++){
    V v=q[j]-prev[j],a=v-priorV[j];float f=a.len2();
    if(tags[j]==1){h+=f;hn++;mh=max(mh,v.len());}
    if(tags[j]==5){tail+=f;tn++;mt=max(mt,v.len());}
    jerk+=(a-acc[j]).len2();
    priorV[j]=v;acc[j]=a;
   }
   if(t>.11f){
    ddh.add(sqrt(h/max(hn,1)),t);ddt.add(sqrt(tail/max(tn,1)),t);
    dr.add(da.len(),t);ddr.add((da-dAnchor).len(),t);
    heading.add(abs(dy)/rad,t);ddAngle.add(abs(dy-vYaw)/rad,t);
    ddd.add(sqrt(jerk/max(1,int(q.size()))),t);peakHead.add(mh,t);peakTail.add(mt,t);
   }
  }else{priorV.resize(q.size());acc.resize(q.size());}
  anchor=m.anchor;prev=q;dAnchor=da;yaw=m.view.yaw;vYaw=dy;
 }
 void print(int id,int pattern){
  printf("id%d/%d root %.2f-%.2f acc95 %.2f max %.2f@%.2f | yaw max %.1f acc%.2f@%.2f total %.0f | head %.2f max%.2f@%.2f | tail %.2f max%.2f@%.2f | jerk %.3f p99 %.3f peak %.3f@%.2f | max frame %.1f / %.1f\n",id,pattern,dr.percentile(.95f),dr.peak,ddr.percentile(.95f),ddr.peak,ddr.stamp,heading.peak,ddAngle.peak,ddAngle.stamp,heading.all(),ddh.percentile(.95f),ddh.peak,ddh.stamp,ddt.percentile(.95f),ddt.peak,ddt.stamp,ddd.percentile(.95f),ddd.percentile(.99f),ddd.peak,ddd.stamp,peakHead.peak,peakTail.peak);
 }
};
inline void flowQA(int variants=2){
 for(int j=0;j<variants;j++)for(int id=0;id<Count;id++){
  Pulse pulse;Pet m;m.cfg.theme=id;
  m.reset(scripted(0,j));constexpr int hz=120;
  for(int i=0;i<=int((j?4:10)*hz);++i){
   float t=float(i)/hz;
   auto q=scripted(t,j);q={round(q.x),round(q.y)};
   m.advance(q,1.f/hz);
   if(m.tip.x!=q.x||m.tip.y!=q.y)throw std::runtime_error("lost native pointer");
   pulse.add(m,t);
  }
  pulse.print(id,j);
  if(j==0){
   require(pulse.ddd.percentile(.99f)<.43f&&pulse.ddd.peak<.95f,"chase pose discontinuity");
   require(pulse.ddAngle.peak<2.05f&&pulse.heading.peak<10.5f,"turn jerk");
   require(pulse.dr.peak>9&&pulse.ddr.peak<1.7f,"lag or stop discontinuity");
  }else if(j==1){
   require(pulse.peakHead.peak<2.5f&&pulse.peakTail.peak<3.4f,"jump during fine positioning");
   require(pulse.heading.all()<171.f&&pulse.ddd.percentile(.95f)<.1f,"unwanted turn while aiming");
  }else{
   require(pulse.ddd.percentile(.99f)<.74f&&pulse.ddd.peak<1.65f,"broken stride on curve");
  }
 }
}

// Exercise rapid handoffs across animated, held, hovered and precise
// states. Vertices are measured after posing, without any blending by
// the recorder. A click can happen at any point during a turn.
inline void handoff(){
 for(int id=0;id<Count;id++){
  Pet p;p.cfg.theme=id;p.reset({320,320});
  Pet fast;fast.cfg.theme=id;fast.reset({250,340});
  for(int tick=0;tick<48;tick++)fast.advance(fast.tip+V{8,-3},1.f/120);
  V before=fast.anchor,hot=fast.tip,contact=hot-V{24,-9};
  fast.eventAt(Event::Down,0,contact);
  require((fast.anchor-before).len()<.1f&&(fast.tip-hot).len2()==0,"fast click rewound the cursor");
  require(fast.sparks.empty()&&fast.anim.type!=Act::Press,"premature tap");
  fast.eventAt(Event::Up,0,contact);
  require(fast.sparks.size()==1&&(fast.sparks.front().p-contact).len2()==0,"misplaced tap");
  printf("handoff #%d",id);
  for(int phase=0;phase<7;phase++){
   Pulse q;
   for(int i=0;i<192;i++){
    float t=i/120.f;
    V target{320,320};bool precise=false,link=false;
    if(phase==3){
     target.x+=180*(smooth(.23f,.6f,t)-smooth(.62f,1.27f,t));
     target.y-=90*sin(pi*smooth(.26f,1.28f,t));
     link=(i>25&&i<31)||(i>54&&i<67)||(i>71&&i<86)||i==92;
     precise=(i>44&&i<60)||(i>98&&i<149);
    }
    if(phase==4){
     target.x+=96*(smooth(.21f,.53f,t)-smooth(.54f,.91f,t));
    }
    p.advance(target,1.f/120,link,precise);
    if(i==24){
     if(phase==0||phase==4||phase==6)p.event(Event::Down);
     if(phase==1)p.event(Event::Middle);
     if(phase==2)p.event(Event::Wheel);
     if(phase==5)p.event(Event::Right);
    }
    if(i==35){
     if(phase==0||phase==6)p.event(Event::Up);
     if(phase==1)p.event(Event::MiddleUp);
     if(phase==5)p.event(Event::RightUp);
    }
    if(phase==6&&i==42)p.event(Event::Down);
    if(phase==6&&i==46)p.event(Event::Up);
    if(phase==4&&i==115)p.event(Event::Up);
    q.add(p,t);
   }
   printf(" %d=%.1f/%.2f",phase,q.ddd.peak,q.ddd.stamp);
   require(q.ddd.peak<3.4f,"gesture key discontinuity");
  }
  printf("\n");
 }
}


// Raw integer reports are held until replaced. Compare the normal desktop
// trajectory across display cadences to a high-rate reference without
// allowing the painted marker to lead or lag even one physical pixel.
inline void cadenceTest(){
 struct Sample {V a;float heading;};
 for(int id=0;id<Count;id++){
  vector<Sample> ref;
  int tested=0;
  for(int hz:{240,60,75,90,120,144,165,240}){
   for(int report:{1000,125}){
    if(!tested&&report!=1000)continue;
    bool baseline=!tested;
    Pet m;m.cfg.theme=id;m.reset(everyday(0));
    Gauge offset,turn,omega;
    double clock=0;
    for(int n=0;n<=10*hz;n++){
     clock=double(n)/hz;
     float t=float(floor(clock*report+.00001)/report);
     auto x=everyday(t);V p{round(x.x),round(x.y)};
     float prior=m.view.yaw;
     m.advance(p,1.f/hz);
     require(m.tip.x==p.x&&m.tip.y==p.y,"cursor filtering");
     if(baseline)ref.push_back({m.anchor,m.view.yaw});
     else{
      float u=float(clock*240);int i=min(int(u),2399);
      V expected=mix(ref[i].a,ref[i+1].a,u-i);
      float yaw=ref[i].heading+wrap(ref[i+1].heading-ref[i].heading)*(u-i);
      offset.add((m.anchor-expected).len(),t);
      turn.add(abs(wrap(m.view.yaw-yaw))/rad,t);
      omega.add(abs(wrap(m.view.yaw-prior))*hz,t);
     }
    }
    if(!baseline){
     printf("cadence %d %d/%d d95 %.2f peak %.2f@%.2f yaw95 %.1f peak %.1f@%.2f maxOmega %.2f\n",
       id,hz,report,offset.percentile(.95f),offset.peak,offset.stamp,turn.percentile(.95f),turn.peak,turn.stamp,omega.peak);
     require(offset.percentile(.95f)<5.f&&offset.peak<10.f,"refresh-dependent travel");
     require(turn.percentile(.95f)<5.f&&turn.peak<15.f&&omega.peak<18.f,"refresh-dependent heading");
    }
    tested++;
    if(baseline)break;
   }
  }
 }
}

inline void boneReport(){
 constexpr int foot[]={47,29,52,39,29,23},head[]={5,3,5,6,6,3},tail[]={55,14,0,50,41,25};
 for(int id=0;id<Count;id++){
  auto& m=model(id);
  float scale=62/themes[id].unit;
  for(int k:{0,30,100}){
   int action=id==Karp?10000+k:k;
   const auto& clip=m.clip(action);
   printf("#%d k%d %d / %.3fs ",id,action,clip.frames,clip.duration);
   Vec start[4];float seam=0,origZ=0;
   for(int f=0;f<=8;++f){
    Pose p;m.sample(p,action,f/8.f);
    Mat world[maxBones];
    for(int b=0;b<m.nb;++b){
     auto v=Mat::local(p[b]);int up=m.bones[b].parent;
     world[b]=up<0?v:world[up]*v;
    }
    int ix=0;
    for(int b:{2,head[id],foot[id],tail[id]}){
     auto pt=world[b].point({})*scale;
     if(!f)start[ix]=pt;
     if(f==8)seam=max(seam,(pt-start[ix]).len());
     if((!k||id==Mew)&&!f)printf(" b%d=%d,%d,%d",b,(int)round(pt.x),(int)round(pt.y),(int)round(pt.z));
     if(b==foot[id]&&k&&id!=Mew&&id!=Karp)printf(" %d/%d",int(round(pt.y)),int(round(pt.z)));
     if(id==Mew&&b==tail[id]&&f)printf(" %d/%d/%d",int(round(pt.x)),int(round(pt.y)),int(round(pt.z)));
     ix++;
    }
   }
   printf(" seam=%.3f\n",seam);
  }
 }
}

inline void describe(int id,int j,float stamp,float end,int hz=120){
 Pet m;m.cfg.theme=id;m.reset(scripted(0,j));
 for(int k=0;k<=int(end*hz+.5f);k++){
  float t=k/float(hz);V q=scripted(t,j);q={round(q.x),round(q.y)};
  m.advance(q,1.f/hz);
  if(t<stamp)continue;
  vector<V> u;vector<int> tags;landmarks(m,u,tags);
  V head{},tail{};int hn=0,tn=0;
  for(size_t n=0;n<u.size();n++){
   if(tags[n]==1){hn++;head+=u[n];}
   if(tags[n]==5){tn++;tail+=u[n];}
  }
  head=head/float(max(hn,1));tail=tail/float(max(tn,1));
  auto a=m.anchor;
  printf("%.3f  %4.0f %4.0f / %5.1f %5.1f | yaw%6.1f /%4.1f h%4.1f a%4.1f r%4.1f | %.2f %.2f g%.3f | face%5.1f,%5.1f tail%5.1f,%5.1f\n",t,q.x,q.y,a.x,a.y,m.view.yaw/rad,m.path.yaw.v,m.view.headYaw/rad,m.view.pitch/rad,m.view.roll/rad,m.pace,m.fast,m.gait,head.x-a.x,head.y-a.y,tail.x-a.x,tail.y-a.y);
 }
}
}
