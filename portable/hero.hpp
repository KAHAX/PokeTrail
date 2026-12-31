#pragma once
#include "runtime.hpp"
namespace trail {
struct Showcase {
 Paint canvas;Body body;Mannerisms life;
 int id=-1;
 float time=0,hop=2,hold=0,kickTime=3,second=3;
 Damped yaw,look,raise;
 WheelMotion rotation;
 void show(int i,float size,float dt,float x,float y,int state){
  if(i!=id){id=i;time=.2f;hop=2;hold=0;life={};yaw={};look={};raise={};
    rotation={};kickTime=second=3;
  }
  dt=clamp(dt,0.f,.105f);time+=dt;hop+=dt;
  kickTime=min(3.f,kickTime+dt);
  if(state&1){
    if(i==Mew&&kickTime<.42f&&second>=3)second=max(.258f,kickTime+.006f);
    else {hop=0;kickTime=0;second=3;}
  }
  hold=(state&2)?hold+dt:0;
  bool fish=i==Karp;
  const auto& m=model(i);
  yaw.to(clamp(x,-1.f,1.f),11,.91f,dt);
  look.to(clamp(y,-1.f,1.f),14,.86f,dt);
  raise.to(smooth(.06f,.32f,hold),16,.92f,dt);
  life.tick(i,time,dt,0);
  float jump=sq(sin(pi*sat(hop/.52f)));
  float act=raise.x;
  Pose q;m.sample(q,0,cycle(time/max(.75f,m.clip(0).duration)));
  float blink=cycle((time+.45f)/3.67f);
  float intensity=smooth(.0f,.015f,blink)*(1-smooth(.023f,.043f,blink));
  if(i==Mew)m.sample(q,30,cycle(time*.55f),.245f+.057f*sin(time*1.41f));
  if(!fish&&intensity>.0001f)m.sample(q,281,.35f,intensity,2);
  if(i==Pika||i==Turtle||i==Bulb)m.sample(q,550,i==Turtle?.45f:.65f,.73f+.06f*sin(time*3.25f),3);
  float play=cycle((time+1.2f)/8.6f);
  if(!fish&&play>.61f&&play<.87f){
   float f=(play-.61f)/.26f;
   m.sample(q,560,f,smooth(0,.16f,f)*(1-smooth(.74f,.99f,f))*(i==Mew?.18f:.67f)*(1-act));
  }
  if(i==Mimikyu){
    float u=sat(hop/.91f);
    m.sample(q,550,u,smooth(0,.15f,u)*(1-smooth(.75f,1.f,u)));
    m.sample(q,461,cycle(time),act);
  }else if(i==Mew){
    for(int foot=0;foot<2;foot++){
      float u=(kickTime-(foot?second:0.f))/.27f;
      if(u<=0||u>=1)continue;
      float k=smooth(.033f,.369f,u)*(1-smooth(.47f,.985f,u));
      const auto& target=forms(i).kick[foot];
      for(int j=20;j<35;j++)q[j]=mix(q[j],target[j],k);
    }
    jump*=.29f;
  }else if(!fish&&jump>0){
   constexpr float weight[]={.64f,.255f,.38f,.54f};
   m.sample(q,550,sat(hop/.52f),weight[i]*jump);
  }
  const float angle[]={-30,-28,-25,-32,-17,-52,-2};
  View v;
  v.yaw=(angle[i]+3.4f*sin(time*1.24f)+24*yaw.x)*rad;
  v.pitch=(i==Mimikyu?.008f:i==Mew?.027f:.080f)+.014f*cos(time)+.045f*look.x;
  v.fire=time;v.rim=i==Mimikyu?max(1.f,size*.006f):max(2.f,size*.021f);
  v.roll=(i==Mew?.045f*cos(time*2):.0f)+.065f*jump+.03f*act;
  if(fish){fishView(v);v.yaw=-1.04f+.105f*sin(time*1.76f)+.52f*yaw.x;v.roll=.055f*sin(time*3.2f)+jump*.21f;}
  life.apply(v,i,.69f);
  v.headYaw+=yaw.x*.185f;
  v.detail.headPitch-=look.x*.164f+.115f*jump;
  if(i==Pika){v.charge=act;v.chargeAge=hold;}
  if(i==Bulb){v.vines=act;v.snare=act;}
  if(i==Ember)v.detail.paw+=act;
  float center=0;
  // Drive the same bone poses and acceleration as the little cursor.
  if(state&12)rotation.add((state&4)?1.f:-1.f,v.yaw);
  rotation.advance(dt,i);
  if(rotation.active()){
    float fold=rotation.fold(),phase=rotation.angle();
    if(i==Pika||i==Ember||i==Mew)v.yaw=mix(v.yaw,-1.23f,fold);
    rollPose(i,q,v,fold,phase,rotation.bearing);
    v.charge*=1-fold;
    constexpr float offset[]={.15f,-.109f,-.009f,-.006f,.024f,.10f,.024f};
    center=fold*offset[i];v.zoom*=1.f-.11f*fold;
  }
  body.render(i,q,v,size);
  V p{center*size,size*((i==Mew?.037f*(sin(time*2.42f)-.9f):.0f)-.082f*jump+.015f*act)};
  // Keep the projection inside the same headroom on the web and in the Mac panel.
  // A soft knee preserves vertical velocity as a jump nears the upper edge.
  const auto bounds=body.at(p);
  auto excess=[&](float d,float limit){
    float slack=size*.062f,over=max(.0f,d-size*limit+slack);
    return (over*over)/(over+slack);
  };
  p.y+=excess(-bounds.top,.609f)-excess(bounds.bottom,.660f);
  canvas.begin();body.draw(canvas,p);
  if(i==Pika&&act>.001f)cheekArcs(canvas,body,v,p,size);
 }
};
}
