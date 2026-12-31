#pragma once
namespace pt {
// Match the system's multicolour wait ball only when the cursor API
// supplies its artwork. The array is a downsampled icon, never a screen.
constexpr int tile=24;
inline bool waitBall(const unsigned* argb){
 int left=tile,top=tile,right=-1,bottom=-1,red=0,green=0,blue=0,gold=0,total=0;
 for(int y=0;y<tile;y++)for(int x=0;x<tile;x++){
  unsigned pixel=argb[y*tile+x];if((pixel>>24)<190)continue;
  int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
  if(x<left)left=x;if(x>right)right=x;
  if(y<top)top=y;if(y>bottom)bottom=y;
  total++;
  red+=(r>145&&r-g>60&&r-b>42);
  green+=(g>116&&g-r>38&&g-b>24);
  blue+=(b>130&&b-r>54&&b-g>24);
  gold+=(r>150&&g>130&&r-b>62&&g-b>62);
 }
 int w=right-left+1,h=bottom-top+1;
 return w>=8&&h>=8&&w-h<=2&&h-w<=2&&
  total*100>=w*h*57&&total*100<=w*h*93&&
  red*28>total&&green*28>total&&blue*28>total&&gold*28>total&&
  (red+green+blue+gold)*10>total*4;
}
// A missing NSCursor sample is common while typing. It isn't an arrow.
// Confirm changes on the following display tick before starting a morph.
struct PinFilter {
 int value=0,candidate=0;
 double lostAt=-1;
 bool pending()const{return candidate!=value;}
 int accept(int role,double t,bool moved){
  if(role<0){
   candidate=value;
   if(lostAt<0)lostAt=t;
   if((moved&&t-lostAt>.25)||(value==8&&t-lostAt>.38))candidate=value=0;
  }else{
   lostAt=-1;
   if(role==candidate)value=role;
   candidate=role;
  }
  return value;
 }
};
}
