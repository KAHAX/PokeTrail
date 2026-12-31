#pragma once
#include "life.hpp"
namespace trail {
// Idle leans toward the resting dot. The brief right-click puff instead
// follows the open mouth of the existing arms-out animation.
struct FireBreath {
 static constexpr float roast=.85f,extinguished=1.39f+roast,duration=1.54f+roast;
 V mark{};
 static constexpr float ignition=.438f;
 float age=duration,until=3.53f,cooldown=0,fade=1,side=1;
 bool cancelled=false,offered=false;
 uint32_t seed=0;
 float random(){
  seed=1664525u*seed+1013904223u;
  return float(seed>>8)*(1.f/16777216.f);
 }
 bool active()const{return age<duration&&fade>.001f;}
 // Once the sparks die, the last small shoulder movement can use the
 // normal idle clock. Keep every visible flame on the display clock.
 bool needsFullRate()const{return active()&&age<extinguished;}
 void tick(V tip,float idle,float dt,bool ready,float facing){
  cooldown=max(0.f,cooldown-dt);
  if(active()){
   age+=dt;
   cancelled|=!ready||(tip-mark).len2()>1;
   if(cancelled)fade=max(0.f,fade-dt*8.5f);
  }
  if(idle<.20f){offered=false;return;}
  if(offered||idle<until||idle>6.4f)return;
  // Never queue fire behind a tumble, a text selection or another action.
  offered=true;
  if(!ready||active()||cooldown>0)return;
  bool first=seed==0;
  if(first)seed=(uint32_t(abs(tip.x)*43+abs(tip.y)*157)+0x51f15eu);
  until=3.71f+random()*1.54f;
  if(!first&&random()>.57f)return;
  age=0;fade=1;mark=tip;side=signf(facing);cancelled=false;
  cooldown=9.f+5.f*random();
 }
 void apply(View& v,float free)const{
  if(!active())return;
  float w=free*ease(fade),t=age,end=t-roast;
  // Open the chest and draw the head back. The thrust travels up the
  // spine to the snout; fire starts during the forward stroke.
  float draw=at(t,.272f,.143f)*smooth(0,.162f,t);
  float drive=smooth(.286f,.531f,t)*(1-smooth(1.009f,1.428f,end));
  float crest=at(t,.523f,.093f)-.35f*at(t,.672f,.09f)+.34f*at(t,.832f,.096f);
  // Lengthen just the exhale. Small changes in pressure ripple from
  // chest to jaw while the tip of the flame stays beside the dot.
  float hold=smooth(.72f,.98f,t)*(1-smooth(.82f,1.05f,end));
  crest+=hold*(.23f*sin(11.7f*t-1.7f)+.087f*sin(22.5f*t));
  float follow=smooth(.334f,.565f,t)*(1-smooth(1.021f,1.469f,end));
  float relax=at(end,1.392f,.094f)*(1-smooth(1.415f,1.54f,end));
  auto& a=v.detail;
  // Only joints above the hips bend. Counter-pitch the skull against
  // the leaning chest so the snout leads the action instead of nodding.
  a.breathe=w*(.468f*drive+.128f*crest-.201f*draw-.047f*relax);
  a.chest=w*(.168f*follow-.082f*draw+.06f*crest);
  a.neck=w*(.077f*follow+.055f*crest-.037f*draw);
  a.jaw=w*(.424f+.065f*sin(18.7f*t-2.03f)+.052f*crest)
        *smooth(.364f,.491f,t)*(1-smooth(.97f,1.177f,end));
  a.headPitch+=w*(.078f*draw-.162f*follow-.109f*crest+.046f*relax);
  v.headYaw+=w*side*(.327f*drive+.069f*crest-.029f*draw);
  a.headRoll+=w*side*(.055f*draw-.024f*follow);
  for(int i=0;i<6;i++){
   float x=t-.026f*i;
   a.lift[i]+=w*(.078f*at(x,.513f,.169f)-.041f*at(x-roast,.993f,.167f));
   a.curl[i]+=w*side*.076f*sin(6.3f*x)*drive;
  }
 }
 // Both effects use the same animated tongues. The leading edge
 // advances first and the base separates as the jaw closes.
 static void jet(Paint& g,V mouth,V reach,float size,float t,float power,bool puff){
  float length=reach.len();
  if(length<.5f||power<.001f)return;
  V along=reach/length,across=along.perp();
  float front=out3(puff?(t-.104f)/.19f:(t-ignition)/.291f);
  float back=puff?smooth(.285f,.455f,t):smooth(.977f,1.262f,t-roast);
  float alpha=power*(puff?smooth(.104f,.157f,t)*(1-smooth(.322f,.451f,t))
                           :smooth(ignition,.524f,t)*(1-smooth(1.02f,1.328f,t-roast)));
  float width=clamp(.107f*size,2.6f,8.6f)*sat(length/(puff?12.f:18.f));
  width*=puff?.82f+.18f*at(t,.218f,.064f)
             :.94f+.18f*at(t,.567f,.092f)+.08f*sin(t*14.f-3.24f);
  width*=smooth(.0f,.47f,front-back)*.72f+.28f;
  auto spine=[&](float u){
   float a=sin(pi*u);
   float bend=a*(.24f*sin(12.6f*u-21.f*t)+.17f*sin(6.4f*u-17.f*t));
   return mouth+along*(u*length)+across*(width*bend)+V{0,-a*width*.52f};
  };
  if(front>back+.002f){
   auto tongue=[&](float offset,float span,float thick,float skew,C color,float light){
    constexpr int n=20;V poly[2*n+2];
    for(int j=0;j<=n;j++){
     float f=float(j)/n,u=mix(back,front,offset+span*f);
     float h=width*thick*(.39f+.86f*f)*sqrt(max(0.f,sin(pi*f)))*(1-.32f*smooth(.81f,.99f,f));
     h*=1+.15f*sin(u*15-t*29.f)+.085f*sin(31*u-38.f*t);
     V p=spine(u)+across*(width*skew*f*(.56f+.44f*f));
     poly[j]=p+across*h;
     poly[2*n+1-j]=p-across*h;
    }
    g.shape(poly,2*n+2,color,light*alpha,1,true);
   };
   float flick=.5f+.5f*sin(t*24.f);
   tongue(.105f,.54f+.14f*flick,.66f,1.48f+.17f*flick,0xf9681b,.98f);
   tongue(.223f,.65f-.105f*flick,.63f,-1.68f+.21f*flick,0xf75b17,.98f);
   tongue(0,1,1.09f,.09f*sin(26*t),0xf3551c,.99f);
   tongue(.005f,.893f,.78f,.015f,0xffb719,1);
   tongue(.012f,.608f+.106f*flick,.442f,-.049f,0xfff5b2,1);
  }
  // Use staggered, short-lived sparks. Only the most recent few can
  // be visible, even during the longer stationary breath.
  float clock=puff?(t-.158f)/.049f:(t-.529f)/.114f;
  int last=min(puff?3:12,int(floor(clock)));
  for(int j=max(0,last-4);j<=last;j++){
   float u=(clock-j)*(puff?.257f:.315f);
   if(u<=0||u>=1)continue;
   float a=sin(pi*u)*power;
   V p=spine(.25f+.709f*out3(u))+across*((j%2?1:-1)*width*(.67f+u*(1.17f+.17f*(j%5))));
   p.y-=sq(u)*width*(puff?1.44f:1.73f);
   g.line(p-along*(width*.46f*a),p,j%3?0xff8a1b:0xffcb36,a,clamp(.37f*width,1.1f,2.6f)*a,true);
  }
 }
 void paint(Paint& g,V mouth,float size)const{
  if(!needsFullRate()||age<=ignition)return;
  V d=mark-mouth;float range=d.len();
  if(range<9||range>size*1.75f+40)return;
  jet(g,mouth,d*(1-6.9f/range),size,age,ease(fade),false);
 }
 static void puff(Paint& g,V mouth,V axis,float facing,float size,float t,float weight){
  if(t<=.104f||t>=.50f)return;
  // Project a short cone from the head. Foreshorten a frontal puff
  // continuously and hide the jet on the far side of the skull.
  // Keep a little downward reach in the head-on view. The muzzle
  // still crosses the camera centre without a left/right flip.
  V ray{axis.x,axis.y*.52f+facing*(.19f+.22f*sq(1-sat(abs(axis.x)*1.68f)))};
  jet(g,mouth,ray*(size*.81f),size,t,weight*smooth(-.24f,.14f,facing),true);
 }
};
}
