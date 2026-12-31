#pragma once
#include "canvas.hpp"
#include "spring.hpp"
namespace trail {
// The native cursor and the in-window drawing share the exact same contour.
// Only the shape eases. Its origin is always the live centre hotspot.
enum class Pin:int { Dot,Beam,Horizontal,Vertical,Backslash,Slash,Move };
constexpr int edgeKinds=5;
inline bool resizePin(Pin k){return int(k)>=int(Pin::Horizontal);}
inline Pin edgePin(int i){return Pin(int(Pin::Horizontal)+i);}
inline int edgeIndex(Pin k){return int(k)-int(Pin::Horizontal);}
inline float bearing(Pin k){
 return k==Pin::Vertical?.5f*pi:k==Pin::Backslash?.25f*pi:k==Pin::Slash?-.25f*pi:0;
}
struct Letter {
 static constexpr int frames=26;
 static constexpr int edgeFrames=19;
 static constexpr int cacheCount=1+frames+edgeKinds*edgeFrames;
 static int code(Pin k,float amount){
  if(k==Pin::Dot||amount<=0)return 0;
  if(k==Pin::Beam)return clamp(int(round(amount*frames)),0,frames);
  int part=clamp(int(round(amount*edgeFrames)),0,edgeFrames);
  return part?frames+edgeIndex(k)*edgeFrames+part:0;
 }
 static Pin type(int f){
  return f<=0?Pin::Dot:f<=frames?Pin::Beam:edgePin((f-frames-1)/edgeFrames);
 }
 static float amount(int f){
  if(f<=0)return 0;
  return f<=frames?f/float(frames):((f-frames-1)%edgeFrames+1)/float(edgeFrames);
 }
 float u=0,v=0;
 Pin form=Pin::Dot,requested=Pin::Dot,candidate=Pin::Dot;
 float stable=0;
 int frame()const{return code(form,u);}
 void advance(Pin wanted,float dt){
  // Ignore single-sample role changes on mixed text/image surfaces.
  // Filter only intent. The displayed point always uses the raw position.
  // Only count time after the first observation. One frame after a
  // stall must never be enough to enter or leave text mode.
  if(wanted!=candidate){candidate=wanted;stable=0;}
  else stable=min(.25f,stable+dt);
  float settle=wanted==Pin::Dot?(requested==Pin::Beam?.112f:.042f):
               wanted==Pin::Beam?.024f:.016f;
  if(stable>=settle)requested=wanted;
  wanted=requested;
  // Collapse the previous outline before changing axes. Keep the same
  // hotspot and preserve velocity if the pointer brushes the boundary.
  if(u<=0){form=wanted;v=0;}
  if(form==Pin::Dot)return;
  bool enter=form==wanted,cross=!enter&&wanted!=Pin::Dot;
  float speed=form==Pin::Beam?5.45f:7.25f;
  v=follow(v,enter?speed:cross?-14.4f:-7.72f,cross?134.f:94.f,dt);
  u=sat(u+dt*v);
  if(u==0){form=wanted;v=0;}
  if(u>=1&&v>0)v=0;
 }
 bool changing()const{return candidate!=requested||(u>0&&u<1)||form!=requested||(u==0&&requested!=Pin::Dot);}
};
// A cursor briefly crossing a word, gutter or inline button should not
// flash the body. Keep reading intent separate from the contour spring
// so a native I-beam also works with "keep system cursor" enabled.
struct Reading {
 float over=0,away=1,precise=0,passing=0;
 Damped fade;
 bool focused=false;
 static constexpr float dim=.32f;
 float advance(bool enabled,bool text,bool fine,bool dragging,float dt,float speed=0){
  float sample=min(dt,1.f/30.f);
  // A quick pass over a label should not start a fade that peaks after
  // leaving it. Stay responsive on reading, stopping or selecting text.
  passing=follow(passing,smooth(320.f,850.f,speed),speed>320?50.f:20.f,sample);
  over=text?min(.25f,over+sample):0;
  away=text?0:min(1.f,away+sample);
  if(over>=.055f+(dragging?0.f:.115f*passing))focused=true;
  if(away>=.185f)focused=false;
  precise=fine?min(.25f,precise+sample):0;
  float goal=focused?1.f-dim:dragging&&precise>.14f?.29f:0.f;
  // Keep position and velocity on reversals, including switch changes.
  fade.to(enabled?goal:0.f,21.f,.9998f,min(dt,.05f));
  return 1.f-sat(fade.x);
 }
 bool changing()const{return (over>0&&!focused)||(away>0&&focused)||abs(fade.v)>.009f;}
};
inline void contact(Paint& g,V p,float radius,C accent,float alpha=1,bool link=false){
 g.dot(p,radius+2.25f,0x16141c,alpha*.16f);
 g.dot(p,radius+1.89f,White,alpha);
 g.dot(p,radius+.79f,0x30252d,alpha);
 g.dot(p,radius-.31f,accent,alpha);
 if(link)g.dot(p,1.35f,0x352532,alpha*.86f);
}
inline void inkShape(Paint& g,V p,C color,float u,float alpha=1){
 if(u<.0001f){contact(g,p,3.87f,color,alpha);return;}
 // Stretch a single rounded outline. The middle narrows first and the
 // end caps spread a little later, with a tiny elastic overrun.
 float grow=smooth(.038f,.732f,u),waist=smooth(.005f,.613f,u);
 float bloom=smooth(.286f,.848f,u);
 float spring=sin(pi*smooth(.38f,.927f,u));
 float flare=bloom+.108f*sin(pi*smooth(.65f,1.f,u));
 float y=7.72f*grow+1.11f*spring;
 float r=mix(3.56f,1.01f,waist);
 float arm=2.44f*flare;
 float bend=.98f*bloom;
 float a=max(0.f,y-(r+bend)*bloom);
 V q[40];int n=0;
 auto line=[&](V b){q[n++]=b;};
 auto curve=[&](V b,V c,V d,int count){
  V a=q[n-1];
  for(int i=1;i<=count;i++){
   float f=i/float(count),g=1-f;
   line(a*(g*g*g)+b*(3*f*g*g)+c*(3*g*f*f)+d*(f*f*f));
  }
 };
 line({r,0});line({r,a});
 curve({r,a+bend*.63f},{r+.31f*bend,y-r*bloom},{r+.96f*bend,y-r*bloom},5);
 line({mix(r,2.44f,bloom),y-r*bloom});
 curve({r+arm*.62f,y-r*bloom},{r+arm,y-.56f*r*bloom},{r+arm,y},7);
 curve({r+arm,y+.552285f*r},{arm+.552285f*r,y+r},{arm,y+r},9);
 line({0,y+r});
 V full[160];int k=0;
 for(int j=0;j<4;j++){
  for(int i=0;i<n;i++){
   V b=q[(j&1)?n-i-1:i];
   full[k++]=p+V{j==1||j==2?-b.x:b.x,j>1?-b.y:b.y};
  }
 }
 float dark=mix(1.10f,.69f,waist),white=mix(1.10f,1.f,waist);
 auto outline=[&](float w,C c,float a){g.shape(full,k,c,a,2.f*w,false,true);};
 outline(dark+white+.32f,0x16141c,.17f*alpha);
 outline(dark+white,White,alpha);
 outline(dark,0x30252d,alpha);
 g.shape(full,k,color,alpha,1,true);
}
// Build one closed outline, including the two soft shoulders of each
// arrowhead. The short stem blooms from a circle and settles elastically.
inline void edgeShape(Paint& g,V p,C color,Pin kind,float u,float alpha=1){
 if(u<.001f){contact(g,p,3.87f,color,alpha);return;}
 const bool four=kind==Pin::Move;
 float shaft=smooth(.01f,.70f,u),wing=smooth(.24f,.84f,u);
 float spring=sin(pi*smooth(.40f,.94f,u));
 float grow=shaft+.092f*spring;
 float r=mix(3.56f,four?1.24f:1.58f,smooth(0,.68f,u));
 float arm=(four?7.95f:9.28f)*grow;
 float h=(four?1.85f:2.65f)*wing;
 float head=arm-(four?2.06f:2.69f)*wing;
 float corner=wing*.57f;
 float body=four?r*smooth(.06f,.38f,u):0;
 V q[32];int n=0;
 auto point=[&](float x,float y){q[n++]={x,y};};
 auto curve=[&](V b,V c,V d,int count){
  V a=q[n-1];
  for(int i=1;i<=count;i++){
   float t=float(i)/count,k=1-t;
   q[n++]=a*(k*k*k)+b*(3*t*k*k)+c*(3*t*t*k)+d*(t*t*t);
  }
 };
 point(min(body,head),r);
 point(head-corner,r);
 curve({head,r},{head,r},{head,r+corner},3);
 point(head,r+h-corner);
 curve({head,r+h},{head+.69f*corner,r+h},{head+corner*1.44f,r+h-.46f*corner},4);
 float nose=mix(r,1.07f,wing),height=r+.06f*wing;
 curve({mix(arm,head+1.40f,wing),r+h-wing*.79f},
       {arm+.552285f*nose,height},{arm+.863f*nose,.55f*height},5);
 curve({arm+.963f*nose,.39f*height},{arm+nose,.19f*height},{arm+nose,0},5);
 V full[192];int count=0;
 // At small extensions the move glyph uses four circular quadrants.
 // Only keep the lobe outside the diagonal, to avoid self intersections.
 int first=0;
 if(four)while(first+1<n&&q[first].x<q[first].y)first++;
 const int arms=four?4:2;
 V axis=dir(bearing(kind));
 for(int j=0;j<arms;j++){
  V a=rot(axis,tau*j/arms),b=a.perp();
  auto add=[&](V xy){full[count++]=p+a*xy.x+b*xy.y;};
  for(int i=first;i<n;i++)add({q[i].x,-q[i].y});
  for(int i=n-2;i>=first;i--)add(q[i]);
 }
 float dark=mix(1.10f,.84f,wing),white=mix(1.10f,.91f,wing);
 auto outline=[&](float w,C c,float a){g.shape(full,count,c,a,2.f*w,false,true);};
 C ink=blend(0x30252d,color,.233f*wing);
 // Preserve the pet's accent through every intermediate shape.
 outline(dark+white+.46f,0x17131b,alpha*.18f);
 outline(dark+white,White,alpha);
 outline(dark,ink,alpha);
 g.shape(full,count,color,alpha,1,true);
}
inline void pointerShape(Paint& g,V p,C color,Pin kind,float u,float alpha=1){
 if(resizePin(kind))edgeShape(g,p,color,kind,u,alpha);
 else inkShape(g,p,color,kind==Pin::Beam?u:0,alpha);
}
}
