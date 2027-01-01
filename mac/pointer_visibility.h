#pragma once

namespace pt {
template<class Backend> struct PointerVisibility {
 Backend backend;
 // A successful hide needs one show even if the system redraws its cursor.
 bool owned=false,hidden=false;
 bool started=false,background=false,wasActive=false,checkAgain=false;
 double retryAt=0;
 unsigned misses=0;

 bool release(){
  if(owned&&!backend.show())return false;
  owned=false;
  return true;
 }
 void shutdown(){
  for(int i=0;i<2&&owned;i++)release();
  if(background)backend.restoreBackground();
  background=false;
 }
 void update(double t,bool wanted,bool active,bool dockClick=false){
  if(!wanted){
   if(!release())return;
   if(background)backend.restoreBackground();
   started=background=wasActive=hidden=checkAgain=false;
   misses=0;retryAt=0;
   return;
  }
  if(!started){background=backend.enableBackground();started=true;}
  if(active&&!wasActive){misses=0;retryAt=0;}
  wasActive=active;
  if(owned){
   // Keep observing during backoff so a delayed hide never leaves a gap.
   if(!backend.visible()){
    hidden=true;checkAgain=false;misses=0;retryAt=0;
    return;
   }
   if(!dockClick&&!checkAgain){checkAgain=true;return;}
   if(t<retryAt)return;
   if(!release()){hidden=false;retryAt=t+.1;return;}
  }
  if(t<retryAt)return;
  if(!background&&!active){hidden=false;return;}
  owned=backend.hide();
  checkAgain=false;
  hidden=owned&&(misses==0||!backend.visible());
  // Rate-limit only the requests, not visibility checks. Some system
  // surfaces force the cursor to stay visible even after a successful call.
  retryAt=t+(dockClick?.005:.055)*(1u<<misses);
  if(misses<4)++misses;
 }
};
}
