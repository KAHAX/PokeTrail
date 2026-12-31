#pragma once
#define TRAIL_PORTABLE 1
#include "assets.hpp"
#include "../engine/draw.hpp"
namespace trail {
inline bool readModel(int i,const BYTE* data,unsigned n){
 if(!valid(i)||!data||n!=assetChecks[i][0])return false;
 // Reject stale/corrupt model caches before touching any rig offsets.
 static const auto table=[]{
  array<unsigned,256> t{};
  for(unsigned i=0;i<256;i++){
   unsigned c=i;
   for(int j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));
   t[i]=c;
  }
  return t;
 }();
 unsigned hash=~0u;
 for(unsigned j=0;j<n;j++)hash=(hash>>8)^table[(hash^data[j])&255];
 if((~hash)!=assetChecks[i][1])return false;
 auto& m=library.rigs[i];
 if(!m.nb)m.load(i,data,n);
 return m.nb>0;
}
struct LiveScene {
 Pet pet;Paint canvas;
 void reset(int id,float x,float y,float size){
  pet.cfg.theme=id;pet.cfg.size=clamp(int(size),Smallest,Biggest);
  pet.reset({x,y});
 }
 void input(int event,float amount,float x,float y){
  if(event>=0&&event<=6)pet.eventAt(Event(event),clamp(amount,-6.f,6.f),{x,y});
 }
 void frame(V p,float dt,R desktop,int flags,int pointer,float size,float power,float scale,bool externalCursor=false,bool inverseCursor=false){
  auto& cfg=pet.cfg;
  cfg.outline=flags&1;cfg.effects=flags&2;cfg.nap=flags&4;cfg.keep=flags&8;
  cfg.size=clamp(int(size),Smallest,Biggest);cfg.power=clamp(int(power),0,100);
  pet.screen=desktop;pointer=clamp(pointer,0,6);
  pet.advance(p,dt,flags&16,false,false,pointer==1,Pin(pointer),flags&32);
  canvas.begin(scale);pet.paint(canvas,externalCursor,0,inverseCursor);
 }
};
}
