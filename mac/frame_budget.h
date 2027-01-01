#pragma once

namespace pt {
struct FrameBudget {
 double renderedAt=0;
 int lastRate=0;
 enum Mode {Hold,Reuse,Render};
 Mode plan(double now,int refresh,bool idle,bool asleep,bool force,bool cruising=false){
  int rate=idle?(asleep?5:16):(cruising?30:refresh>75?60:refresh);
  if(force||rate!=lastRate||now-renderedAt>=(.88/rate)){
   lastRate=rate;renderedAt=now;
   return Render;
  }
  return idle?Hold:Reuse;
 }
};
}
