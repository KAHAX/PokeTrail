#include "../portable/hero.hpp"
#include <zlib.h>
using namespace trail;
int main(){
 int i=Mimikyu;
 FILE* f=fopen("portable/models/6.ptm","rb");assert(f);
 unsigned n;fread(&n,4,1,f);vector<BYTE> dst(n),src(n);auto z=fread(src.data(),1,n,f);fclose(f);uLongf len=n;
 assert(!uncompress(dst.data(),&len,src.data(),z));assert(readModel(i,dst.data(),n));
 Showcase h;h.show(i,320,.016,0,0,0);
 assert(h.canvas.image&&h.canvas.w>0&&h.canvas.h>0);
 LiveScene l;l.reset(i,500,500,62);
 for(int j=0;j<1250;j++){
  float t=j*.06f,x=500+150*cos(t),y=500+150*sin(t);
  if(j%100==5)l.input((j/100)%7,1,x,y);
  l.frame(j<700?V{x,y}:V{500,500},.016,{0,0,1400,900},7,j%9,62,56,1);
  if(j<180)h.show(i,115,.016,sin(t),cos(t),j%3);
 }

 auto& rig=model(i);
 for(int k:{0,10,30,100,150,151,155,280,281,282,450,461,511,550,560,778,779})assert(rig.has(k));
 assert(!rig.grips.empty()&&!rig.lids[0].empty()&&!rig.lids[1].empty());
 LiveScene test;test.reset(i,500,500,62);
 auto tick=[&](int n,V point=V{500,500}){
  for(int j=0;j<n;j++){
   test.frame(point,1.f/60,{0,0,1440,900},15,0,62,56,1);
   for(int k=0;k<rig.nb;k++){
    auto& a=test.pet.rig.pose[k];
    assert(std::isfinite(a.pos.len()+a.rot.w+a.scale.len()));
   }
  }
 };
 tick(330);assert(test.pet.anim.type==Act::Glance);
 tick(450);assert(test.pet.nap>1.38f&&test.pet.rig.pose[9].scale.z<.25f);
 tick(1,{505,505});assert(test.pet.anim.type==Act::Wake);
 tick(45);assert(test.pet.rig.pose[9].scale.z>.9f);
 test.input(0,1,500,500);tick(4);test.input(1,1,500,500);tick(4);
 test.input(0,1,500,500);tick(3);test.input(1,1,500,500);tick(20);
 assert(test.pet.anim.type==Act::Happy&&test.pet.rig.pose[7].scale.z>.65f);
 tick(55);test.input(0,1,500,500);tick(40,{601,505});
 assert(test.pet.dragging&&test.pet.gripping&&test.pet.rig.pose[7].scale.z>.85f);
 test.input(1,1,601,505);tick(48);assert(test.pet.rig.pose[7].scale.z<.15f);
 bool fell=false;
 for(int j=0;j<220;j++){
  tick(1,V{500,500}+dir(j*tau/31.f)*50);
  if(test.pet.dizzy.active()){fell=true;break;}
 }
 assert(fell);tick(300);
 assert(!test.pet.dizzy.active());
 fprintf(stderr,"PASS peek, sleep, wake, wave, grab, retract, spin and recover\n");
}
