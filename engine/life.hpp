#pragma once
#include "pursuit.hpp"
#include "render.hpp"
namespace trail {
// Local offsets layered on top of the source clips. The little movements
// have separate envelopes; interrupting one never snaps a joint to rest.
struct Mannerisms {
 Damped ears[2],tips[2],tail[7],lift[7],look,perk,halfStep,weight,beg;
 float since=0,side=1;
 int turn=0;
 static float twitch(float t){
  return at(t,0,.061f)-.41f*at(t,.091f,.057f)+.48f*at(t,.187f,.059f);
 }
 void tick(int id,float idle,float dt,float coast){
  if(idle<since&&since>.28f){turn=(turn+1)%7;side=(turn%2?-1.f:1.f);}
  since=idle;
  // Ears finish the braking step. Later the leading ear listens first,
  // the other joins in after a short delay. The next rest changes sides.
  float t=fmod(idle,8.91f);
  float start=2.08f+.057f*((turn*5+id)%6);
  float settle=coast*at(idle,.492f,.091f);
  float notice=at(t,start+.04f,.224f)+.75f*at(t,6.96f,.246f);
  look.to(side*(notice-.19f*at(t,start+.334f,.15f)),29.f,.90f,dt);
  perk.to(.87f*settle+.62f*notice+.75f*at(t,6.54f,.26f),34.f,.84f,dt);
  for(int j=0;j<2;j++){
   bool first=(j==0)==(side>0);
   float ear=twitch(t-start-(first?0:.152f))*(first?1.f:.66f);
   ear+=twitch(t-6.86f-(first?.125f:0))*(first?.55f:.94f);
   ear+=settle*(first?.49f:.72f);
   ears[j].to(ear,62.f,.75f,dt);
   tips[j].to(ears[j].x,39.f,.61f,dt);
  }
  // Propagate a wave from the root to the tip. Body length and segment
  // count govern how long the tip keeps moving after the rump has stopped.
  int count=id==Mew?7:id==Ember?6:id==Bulb?0:3;
  for(int j=0;j<count;j++){
   float x=t-j*(id==Mew?.044f:.036f);
   float a=x-(start+.724f);
   float sway=at(a,.01f,.373f)*sin(tau*(1.34f*a+.2f));
   sway+=.67f*at(x,7.71f,.358f)*sin(tau*(x-7.55f)*1.48f);
   float release=coast*at(idle-.027f*j,.341f,.142f);
   tail[j].to(side*(sway-.48f*release),36.f,.78f,dt);
   lift[j].to(at(a,.054f,.229f)+release*.79f-.43f*at(a,.312f,.143f)+.59f*at(x,7.73f,.33f),37.f,.81f,dt);
  }
  halfStep.to(side*(at(t,3.239f,.093f)+.83f*at(t,7.336f,.122f)),52.f,.89f,dt);
  beg.to(side*(.87f*settle+.62f*notice+.75f*at(t,6.54f,.26f)),34.f,.84f,dt);
  weight.to(side*(at(t,3.248f,.218f)+.83f*at(t,7.342f,.195f)),39.f,.94f,dt);
 }
 bool active()const{
  // Keep short ear flicks and paw adjustments on the display clock.
  return abs(ears[0].v)+abs(ears[1].v)+abs(tips[0].v)+abs(tips[1].v)>.145f||
         abs(halfStep.v)+abs(tail[0].v)+abs(beg.v)>.33f;
 }
 void apply(View& v,int id,float w)const{
  auto& a=v.detail;
  constexpr float flick[]={.322f,0,.372f,0,.354f,0,.354f};
  for(int j=0;j<2;j++){
   a.flick[j]=ears[j].x*w*flick[id];
   a.after[j]=(tips[j].x-.42f*ears[j].x)*w*.22f;
  }
  const float horizontal[]={.208f,.249f,0,.128f,.121f,.116f,.121f};
  const float vertical[]={.179f,.228f,0,.100f,.098f,.102f,.098f};
  for(int j=0;j<7;j++){
   a.curl[j]+=tail[j].x*horizontal[id]*w;
   a.lift[j]+=lift[j].x*vertical[id]*w;
  }
  float attentive=perk.x*w,shift=weight.x*w,step=abs(halfStep.x)*w;
  a.headPitch-=attentive*(id==Turtle?.166f:.09f);
  a.headRoll+=look.x*w*(id==Turtle?.149f:id==Ember?.113f:.075f);
  v.headYaw+=look.x*w*.091f;
  if(id<=Ember){
   float leg=signf(halfStep.x);
   int j=leg>0?0:1;
   if(id==Bulb)j+=2;
   a.toe[j]+=Vec{ .019f*leg,-.024f,.045f}*step;
   a.flex[j]-=.178f*step;
   v.roll-=shift*.033f;a.headRoll+=shift*.018f;
  }
  if(id==Turtle||id==Ember||id==Mew)a.paw=w*(beg.x+.66f*halfStep.x);
  if(id==Karp)a.fin=.9f*attentive+.68f*step;
 }
};
}
