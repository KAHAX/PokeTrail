#pragma once
namespace pt {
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
   if(moved&&t-lostAt>.25)candidate=value=0;
  }else{
   lostAt=-1;
   if(role==candidate)value=role;
   candidate=role;
  }
  return value;
 }
};
}
