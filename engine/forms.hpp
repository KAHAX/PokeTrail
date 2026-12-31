#pragma once
#include "rig.hpp"
namespace trail {
// Pose authoring for the six supplied rigs. Corrections are expressed in
// model coordinates, then baked to joint-local quaternions once at startup.
// This keeps the parent-child chain intact during a partial tuck or a kick.
struct PoseEditor {
 const Rig& m;Pose q{};
 Mat w[maxBones];Quat r[maxBones];
 explicit PoseEditor(const Rig& model):m(model){
  m.sample(q,0,0);solve();
 }
 static Quat inverse(Quat a){return {-a.x,-a.y,-a.z,a.w};}
 static Quat rotor(float x,float y,float z,float theta){
  float a=rad*theta*.5f,s=sin(a);return {x*s,y*s,z*s,cos(a)};
 }
 void solve(){
  for(int j=0;j<m.nb;j++){
   int p=m.bones[j].parent;
   Mat a=Mat::local(q[j]);w[j]=p<0?a:w[p]*a;r[j]=p<0?q[j].rot:r[p]*q[j].rot;
  }
 }
 Vec pivot(int j)const{return w[j].point({});}
 void rotate(int j,Quat delta){
  int parent=m.bones[j].parent;
  if(parent>=0)delta=inverse(r[parent])*delta*r[parent];
  q[j].rot=delta*q[j].rot;solve();
 }
 void bend(int j,float pitch,float roll=0,float yaw=0){
  rotate(j,rotor(0,0,1,yaw)*rotor(0,1,0,roll)*rotor(1,0,0,pitch));
 }
 void place(int j,Vec at){
  int parent=m.bones[j].parent;
  Vec d=at-pivot(j);
  auto& p=w[parent];
  auto local=[&](Vec e){Vec b=p.normal(e);return b.dot(d)/max(1.e-12f,b.dot(b));};
  q[j].pos+=Vec{local({1,0,0}),local({0,1,0}),local({0,0,1})};solve();
 }
 void point(int j,Vec from,Vec to){
  Vec a=from.unit(),b=to.unit();
  Vec c={a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
  float half=sqrt(max(.000001f,.5f*(1+a.dot(b))));
  c=c*(.5f/half);rotate(j,{c.x,c.y,c.z,half});
 }
 void lead(int j,int child,Vec at){point(j,pivot(child)-pivot(j),at-pivot(j));}
 void shrink(int j,float amount){q[j].scale=q[j].scale*amount;solve();}
 void closed(){m.sample(q,281,.29f,1,2);solve();}
 Vec restore(Mat src,int j,Vec p){
  Vec n=(p-src.point({})).unit();
  auto k=[&](Vec axis){return src.normal(axis).unit().dot(n);};
  return w[j].normal({k({1,0,0}),k({0,1,0}),k({0,0,1})});
 }
 void pika(){
  Mat original=w[55];
  closed();
  bend(3,11);bend(4,16);bend(5,19);
  // Feet towards the belly, forepaws on the knees. Ears fold back
  // individually, leaving the black tips visible over the crown.
  bend(44,-40);bend(45,-18);bend(49,-18);
  bend(47,-8);bend(51,-8);
  bend(37,-40,0,12);bend(41,-40,0,-12);
  bend(38,-29);bend(42,-29);
  bend(6,-82,-5);bend(9,-85,5);
  bend(7,-26);bend(10,-23);bend(8,-18);bend(11,-16);
  // The zig-zag tail wraps up the back to meet the ears.
  lead(53,54,{.016f,.154f,.146f});
  lead(54,55,{.015f,.152f,.263f});
  Vec end=restore(original,55,{.244f,.271f,.304f});
  point(55,end,{-.016f,-.111f,.194f});
 }
 // Bake a two-link reach into joint space. The knees keep the original
 // ankles and sole orientations while the hips sit back; the same solve
 // keeps the two hands on opposite sides of the marker.
 void reachPair(int j,Vec target,Vec pole){
  Vec a=pivot(j),b=pivot(j+1),c=pivot(j+2),ray=(target-a).unit();
  float u=(b-a).len(),v=(c-b).len();
  float d=clamp((target-a).len(),abs(u-v)+.0001f,u+v-.0001f);
  float t=(u*u-v*v+d*d)/(.00001f+2*d);
  Vec bend=(pole-ray*pole.dot(ray)).unit();
  lead(j,j+1,a+ray*t+bend*sqrt(max(0.f,u*u-t*t)));
  lead(j+1,j+2,a+ray*d);
 }
 void grasp(float curl,bool edge=false){
  Vec foot[]={pivot(39),pivot(43)};
  Quat sole[]={r[39],r[43]};
  place(2,pivot(2)+Vec{0,.007f,-.027f});
  for(int k=0;k<2;k++){
   int j=37+4*k;
   reachPair(j,foot[k],{k?-.17f:.17f,-1,0});
   rotate(j+2,sole[k]*inverse(r[j+2]));
  }
  bend(3,edge?22.f:43.f);bend(4,edge?12.f:21.f);
  bend(5,edge?-36.f:-18.f);bend(6,edge?-26.f:-22.f);
  bend(45,12);bend(46,8);bend(48,-8);
  if(edge){
   // A higher line of sight clears the knuckles as the hands go
   // over the top or bottom edge. The flame still reads in plan view.
   lead(45,46,{.043f,.161f,.087f});
   lead(46,47,{.102f,.219f,.092f});
   lead(47,48,{.160f,.273f,.119f});
   lead(48,49,{.186f,.331f,.138f});
   lead(49,50,{.184f,.382f,.184f});
   lead(50,51,{.153f,.441f,.201f});
   lead(51,52,{.106f,.498f,.213f});
  }
  for(int j:{14,25}){
   float s=j==14?1.f:-1.f;
   lead(j,j+1,edge?Vec{s*.048f,-.131f,.230f}:Vec{s*.070f,-.143f,.157f});
   shrink(j+1,edge?1.125f:1.12f);
   reachPair(j+1,edge?Vec{s*.037f,-.238f,.197f}:Vec{s*(.084f-.036f*curl),-.176f,.064f},
             {s*.95f,.22f,0});
   Vec u=(pivot(j+6)+pivot(j+8)+pivot(j+10))*(1.f/3);
   point(j+3,u-pivot(j+3),edge?Vec{-s*.022f,-.056f,-.019f}:Vec{-s*(.003f+.020f*curl),-.036f,-.044f});
   for(int k=0;k<3;k++){
    int a=j+5+2*k;
    Vec t=pivot(a+1)-pivot(a);
    point(a,t,mix(t.unit(),Vec{-s*.64f,-.53f,-.55f},curl*.62f));
    bend(a+1,4*curl,s*7*curl,-s*13*curl);
   }
   bend(j+4,10*curl,0,-s*14*curl);
  }
 }
 void dragon(){
  closed();
  bend(3,14);bend(4,18);bend(5,16);bend(6,18);
  bend(36,-39);bend(37,-31);bend(41,-31);
  bend(39,-3);bend(43,-3);
  bend(15,-41,16,-42);bend(26,-41,-16,42);
  bend(16,-32);bend(27,-32);
  // Aim each segment separately so the root stays thick and the flame
  // sweeps over the shoulder instead of cutting across the face.
  lead(45,46,{.008f,.095f,.119f});
  lead(46,47,{.008f,.133f,.185f});
  lead(47,48,{.003f,.144f,.257f});
  lead(48,49,{0,.136f,.330f});
  lead(49,50,{0,.108f,.397f});
  lead(50,51,{-.007f,.058f,.448f});
  lead(51,52,{-.02f,-.026f,.485f});
  lead(52,53,{-.03f,-.118f,.50f});
 }
 void mew(){
  Mat original=w[41];
  closed();
  bend(3,8);bend(4,11);bend(5,8);bend(6,11);
  bend(26,-37);bend(27,-32);bend(31,-32);
  bend(29,-40,10);bend(33,-40,-10);
  bend(20,-48);bend(23,-48);
  bend(21,-34);bend(24,-34);
  // The tail is a tapered seven-link chain. Draw a halo from the back
  // towards the paws, leaving the tip outside the cheek in profile.
  shrink(35,.83f);
  lead(35,36,{-.011f,.088f,.262f});
  lead(36,37,{-.03f,.083f,.316f});
  lead(37,38,{-.04f,.044f,.374f});
  lead(38,39,{-.06f,-.018f,.416f});
  lead(39,40,{-.063f,-.08f,.43f});
  lead(40,41,{-.069f,-.148f,.41f});
  // Use the original end of the tail as a virtual final joint.
  auto tip=restore(original,41,{-.209f,.219f,.062f});
  point(41,tip,{-.047f,-.110f,-.145f});
 }
 // Resting poses in the animals' own skeleton space. One side takes
 // weight. The other folds in. Keep the weight-bearing side asymmetric
 // and lead long tails away from the floor before the hips touch it.
 void flop(int id,int sign){
  float s=float(sign);bool right=sign>0;
  auto limbs=[&](int a,int b,float first,float second,float spread){
   bend(a, right?first:second,spread);
   bend(b,!right?first:second,-spread);
  };
  if(id==Pika){
   bend(3,7,4*s);bend(4,3,-4*s);bend(5,-8,6*s,12*s);
   limbs(37,41,-16,-42,6);limbs(38,42,-15,-30,0);
   limbs(45,49,-7,-31,5);limbs(46,50,6,-5,0);limbs(47,51,4,14,0);
   bend(right?6:9,29,-21*s);bend(right?7:10,7,-12*s);
   bend(right?9:6,-15,-13*s);bend(right?10:7,8,7*s);
   Mat old=w[55];
   lead(53,54,{-s*.072f,.113f,.066f});
   lead(54,55,{-s*.155f,.130f,.101f});
   point(55,restore(old,55,{.244f,.271f,.304f}),{-s*.119f,.032f,.178f});
  }else if(id==Turtle){
   // The back of the shell carries the weight. Turn the neck toward
   // the visible cheek, let the jaw go slack, and fold both elbows in.
   bend(4,18.f);
   bend(3,2.5f,-6*s,39*s);
   int fore=right?15:21,other=right?21:15;
   lead(fore,fore+1,{s*.127f,-.110f,.199f});
   lead(fore+1,fore+2,{s*.091f,-.167f,.176f});
   lead(other,other+1,{-s*.124f,-.137f,.205f});
   lead(other+1,other+2,{-s*.065f,-.158f,.177f});
   limbs(27,31,-49,-29,-6);limbs(28,32,-7,-21,0);limbs(29,33,11,24,0);
   bend(other,0,-16*s,12*s);
   bend(right?27:31,25,-8*s,s);
   bend(right?31:27,4,0,-23*s);
   // Lay the base beside the shell. Roll the end independently so the
   // curled outer surface is visible without pressing it into the floor.
   // The first segment already leans sideways in the rest animation.
   bend(12,8,0,right?49.5f:-17.f);
   bend(13,-5,0,9*s);
   bend(14,-14,-31*s,14*s);
  }else if(id==Bulb){
   bend(3,6,0,6*s);bend(4,1,-4*s);bend(5,3,2*s,4*s);
   limbs(18,23,-51,-33,6);limbs(19,24,39,21,0);
   limbs(50,55,35,24,8);limbs(51,56,-25,-18,0);
  }else if(id==Ember){
   bend(3,8,-6*s);bend(4,6,5*s);bend(5,-4,4*s);bend(6,5,4*s,3*s);
   // Both elbows soften, one claw reaches the ground and the other
   // settles on the belly.
   for(int j:{14,25}){
    float k=j==14?1.f:-1.f;
    bool planted=k*s>0;
    lead(j,j+1,{k*.075f,-.079f,.284f});
    lead(j+1,j+2,{k*(planted?.121f:.093f),-.141f,planted?.257f:.231f});
    lead(j+2,j+3,{k*(planted?.126f:.037f),-.187f,planted?.230f:.222f});
    bend(j+3,9,0,-k*15);
   }
   limbs(37,41,-6,-39,8);limbs(38,42,5,14,0);limbs(39,43,7,27,0);
   lead(45,46,{-s*.063f,.183f,.087f});
   lead(46,47,{-s*.141f,.191f,.057f});
   lead(47,48,{-s*.215f,.182f,.066f});
   lead(48,49,{-s*.253f,.184f,.096f});
   lead(49,50,{-s*.277f,.155f,.141f});
   lead(50,51,{-s*.320f,.126f,.179f});
   lead(51,52,{-s*.371f,.136f,.255f});
  }else if(id==Mew){
   bend(3,10,4*s);bend(4,12,-4*s);bend(5,6,5*s);bend(6,-8,4*s,12*s);
   limbs(20,23,-18,-48,0);limbs(21,24,-16,-28,0);
   limbs(27,31,-39,-66,5);limbs(28,32,-17,-25,0);limbs(29,33,8,14,0);
   Mat old=w[41];
   lead(35,36,{-s*.085f,.141f,.221f});
   lead(36,37,{-s*.13f,.196f,.171f});
   lead(37,38,{-s*.183f,.196f,.114f});
   lead(38,39,{-s*.202f,.172f,.033f});
   lead(39,40,{-s*.180f,.11f,-.030f});
   lead(40,41,{-s*.121f,.043f,-.074f});
   point(41,restore(old,41,{-.209f,.219f,.062f}),{s*.08f,-.097f,.029f});
  }
  closed();
 }
 // An asymmetric tuck is a separate pose on the way up. The
 // recovering animal leads with the head and plants a forelimb.
 void rise(int id,int side){
  float s=float(side);
  if(id==Pika){
   bend(3,16,-5*s);bend(4,11,-6*s);bend(5,-14,5*s);
   bend(37,-14,-8);bend(41,-14,8);
   bend(45,-24);bend(49,-24);bend(46,29);bend(50,29);
   bend(6,-16);bend(9,-9);
  }else if(id==Turtle){
   bend(3,21,-7*s);bend(15,12);bend(21,9);
   bend(side>0?15:21,14,-12*s);
   bend(27,-32);bend(31,-32);bend(28,22);bend(32,22);
  }else if(id==Bulb){
   bend(3,4,0,6*s);bend(4,7,5*s);bend(5,-11,3*s);
   bend(18,-31);bend(23,-31);bend(19,27);bend(24,27);
   bend(50,18);bend(55,18);bend(51,-14);bend(56,-14);
  }else if(id==Ember){
   bend(3,14,-3*s);bend(4,14,-4*s);bend(5,6);bend(6,-17,6*s);
   bend(15,-9,21,-27);bend(26,-9,-21,27);
   bend(37,-34);bend(41,-34);bend(38,38);bend(42,38);
   bend(45,-9);
  }else if(id==Mew){
   bend(3,16);bend(4,9,4*s);bend(5,8);bend(6,-16);
   bend(27,-48);bend(31,-40);bend(29,-12);bend(33,-8);
   bend(20,-25);bend(23,-21);
  }
 }
 void kick(int side){
  // Two alternating kicks, with the hips moving only slightly.
  int leg=side>0?27:31;
  bend(26,-12);bend(3,-6);bend(6,6);
  bend(leg,-63,side*-12.f);bend(leg+1,-18);bend(leg+2,20);
  bend(20,15);bend(23,15);
 }
};
struct Forms{
 Pose ball{},kick[2]{},grasp[3]{},rest[2]{},rise[2]{},midStride{};
 void build(int id){
  const auto& m=model(id);
  if(id!=Karp)for(int k=0;k<2;k++){
   PoseEditor p(m);p.flop(id,k?1:-1);rest[k]=p.q;
   PoseEditor a(m);a.rise(id,k?1:-1);rise[k]=a.q;
  }
  if(id<=Ember){
   for(int step=0;step<16;step++)m.sample(midStride,100,step/16.f,1.f/(step+1));
  }
  if(id==Pika||id==Ember||id==Mew){
   PoseEditor b(m);
   if(id==Pika)b.pika();
   if(id==Ember){
    b.dragon();
    for(int i=0;i<2;i++){PoseEditor a(m);a.grasp(float(i));grasp[i]=a.q;}
    PoseEditor high(m);high.grasp(1,true);grasp[2]=high.q;
   }
   if(id==Mew)b.mew();
   ball=b.q;
   if(id==Mew)for(int j=0;j<2;j++){
    PoseEditor k(m);k.kick(j?1:-1);kick[j]=k.q;
   }
  }else m.sample(ball,0,0);
  if(id==Turtle)m.sample(ball,281,.39f,1,2);
 }
};
inline const Forms& forms(int id){
#ifdef TRAIL_PORTABLE
 // The web and Mac both load a single species on demand.
 static array<std::unique_ptr<Forms>,Count> one;
 auto& shape=one[id];
 if(!shape){shape=std::make_unique<Forms>();shape->build(id);}
 return *shape;
#else
 static const auto poses=[](){
  array<Forms,Count> q{};for(int k=0;k<Count;k++)q[k].build(k);return q;
 }();
 return poses[id];
#endif
}
inline void powerStride(int id,Pose& p,float effort){
 if(effort<.0001f||id>Ember)return;
 const auto& ref=forms(id).midStride;
 // Only extend the swing of the upper/lower limbs. Preserve animated
 // toes, ground contacts, the root and the proportions of the model.
 constexpr int leg[][8]={{45,46,49,50,37,38,41,42},{27,28,31,32,15,16,21,22},
                         {50,51,55,56,18,19,23,24},{37,38,41,42,15,16,26,27}};
 for(int j:leg[id])p[j].rot=mix(ref[j].rot,p[j].rot,1.f+.177f*effort);
}
}
