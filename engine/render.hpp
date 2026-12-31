#pragma once
#include "rig.hpp"
#include "canvas.hpp"
namespace trail {
// Orthographic camera. The camera sees the model's -Y face with Z up.
struct View{
 Articulation detail;
 Vec pivot{};float tumble=0,flip=0,zoom=1;
 float yaw=-.62f,pitch=.145f,roll=0,stretch=0;
 float rim=1.85f; // logical pixels of white edging
 float vines=0,snare=0,charge=0,chargeAge=0;
 float dazed=0;bool closed=false;
 // Signed 3D tumble about a horizontal axis, measured before camera tilt.
 Vec axle{1,0,0};
 float fall=0,contact=0,floorZ=0,shadow=0,span=0;
 V shade{};
 float fire=0,headYaw=0,tailYaw=0,tailLift=0;
};
// Local 3D rotations precede the camera. The animations, normals,
// projected grip, outline and regression probes all use this same basis.
struct Projection {
 Vec x,y,z,center,up,back;float cr,sr;
 Projection(const View& v,int id){
  float c=cos(v.yaw),s=sin(v.yaw),cp=cos(v.pitch),sp=sin(v.pitch);
  cr=cos(v.roll);sr=sin(v.roll);
  center=Vec{0,0,themes[id].center}+v.pivot;
  Mat b=Mat::local({{}, {0,0,0,1}, {1,1,1}});
  b.orient(0,v.tumble,v.flip);
  auto row=[&](Vec a){
   return Vec{a.dot(b.normal({1,0,0})),a.dot(b.normal({0,1,0})),a.dot(b.normal({0,0,1}))};
  };
  // Rotate model space against the world floor. The light, eyelids
  // and depth buffer all see the same oblique axis as the skeleton.
  Vec right{c,-s,0},away{s,c,0},vertical{0,0,1};
  if(abs(v.fall)>.000001f){
   float a=cos(v.fall),d=sin(v.fall);
   auto inverse=[&](Vec n){
    return n*a+LegChain::cross(n,v.axle)*d+v.axle*((1-a)*n.dot(v.axle));
   };
   right=inverse(right);away=inverse(away);vertical=inverse(vertical);
  }
  x=row(right);back=row(away);up=row(vertical);
  y=back*(-sp)-up*cp;z=back*(-cp)+up*sp;
 }
 Vec grounded(Vec p,const View& view)const{
  if(view.contact<=.0001f)return p;
  float d=view.floorZ-up.dot(p-center);
  return p+up*(max(0.f,d)*view.contact);
 }
 V apply(Vec p,const View& view)const{
  p=grounded(p,view)-center;
  float u=x.dot(p)*(1-view.stretch*.42f)*view.zoom,w=y.dot(p)*(1+view.stretch)*view.zoom;
  return {u*cr-w*sr,u*sr+w*cr};
 }
};
// Both whips are authored in the bind frame of the bulb. Animate only
// the amount of exposed mesh. Parent every ring, including the end cap,
// to the bulb joint, exactly like the surrounding leaves. The camera,
// desktop boundaries and cursor never enter the deformation.
struct Vine {
 static constexpr int bulb=27;
 static constexpr float knot=.406f;
 Vec root,c1,c2,joint,d1,d2,finish;
 float sign;
 static Vec palm(){return {0,.228f,.617f};}
 static const Vine& side(int k){
  static const Vine pair[]={Vine(-1),Vine(1)};
  return pair[k];
 }
 explicit Vine(float s):sign(s){
  root={s*.1196f,.3426f,-.02205f};
  c1={s*.293f,.431f,-.009f};
  joint={s*.358f,.438f,.184f};
  Vec slope={s*.004f,-.043f,.098f};
  c2=joint-slope;d1=joint+slope*((1-knot)/knot);
  d2={s*.184f,.136f,.393f};
  finish=palm()+Vec{s*.027f,0,0};
  // Arc length and parallel-transported normals belong to the rest
  // mesh too. Cache them once, so a turn cannot twist the UV seam.
  Vec tangent;eval(0,&tangent);
  normal[0]=LegChain::cross(Vec{0,0,1},tangent).unit();
  Vec prev=root;distance[0]=0;
  for(int j=1;j<=steps;j++){
   Vec t;
   Vec next=eval(j/float(steps),&t);
   distance[j]=distance[j-1]+(next-prev).len();
   Vec axis=tangent+t;
   Vec n=normal[j-1]-axis*(normal[j-1].dot(t)/max(.00001f,1+tangent.dot(t)));
   normal[j]=(n-t*t.dot(n)).unit();
   tangent=t;prev=next;
  }
 }
 static Vec bez(Vec a,Vec b,Vec c,Vec d,float t,Vec* tangent){
  float u=1-t;
  if(tangent)*tangent=((b-a)*(u*u)+(c-b)*(2*u*t)+(d-c)*(t*t)).unit();
  return a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+d*(t*t*t);
 }
 static constexpr int steps=32;
 float distance[steps+1]{};
 Vec normal[steps+1]{};
 float parameter(float u)const{
  float d=distance[steps]*u;
  int a=0,b=steps;
  while(b>a+1){int i=(a+b)/2;if(d<distance[i])b=i;else a=i;}
  float t=(d-distance[a])/(distance[b]-distance[a]);
  return (a+sat(t))/steps;
 }
 Vec along(float u,Vec* tangent=nullptr)const{return eval(parameter(u),tangent);}
 Vec eval(float t,Vec* tangent=nullptr)const{
  return t<knot?bez(root,c1,c2,joint,t/knot,tangent)
               :bez(joint,d1,d2,finish,(t-knot)/(1-knot),tangent);
 }
 void skin(const Vertex& v,const Mat& owner,float length,Vec& p,Vec& n)const{
  float u=sat((v.pos.y-.343f)/1.145f);
  // The rounded knuckle stays on the leading edge as the vine grows.
  float cap=clamp(.098f/distance[steps],.057f,.135f);
  float t=length*(u<.885f?u*((1-cap)/.885f):1-cap*((1-u)/.115f));
  float u0=parameter(t);
  Vec T,center=eval(u0,&T);
  float f=u0*steps;int i=min(steps-1,int(f));
  Vec n0=mix(normal[i],normal[i+1],f-i);
  Vec B=(n0-T*n0.dot(T)).unit(),N=LegChain::cross(T,B);
  float radius=(1.51f-.267f*smooth(.876f,.968f,u))*smooth(0,.32f,length);
  p=owner.point(center+(B*(v.pos.x-sign*.1196f)+N*(v.pos.z+.02205f))*radius);
  n=owner.normal(B*v.norm.x+T*v.norm.y+N*v.norm.z);
 }
};
struct Part{
 float x,y,z,u,v,key,edge;
};
class Body{
 vector<Part> verts;
 vector<float> depth;
 vector<int> distance;
 vector<C> lit;
 int w=0,h=0;
 float px=1;
 void triangle(const Part& a,const Part& b,const Part& c,const Material& mat){
  float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
  float area=bx*cy-by*cx;
  if(abs(area)<.003f)return;
  int x0=max(0,int(min(a.x,min(b.x,c.x))+.5f)),x1=min(w-1,int(max(a.x,max(b.x,c.x))-.5f));
  int y0=max(0,int(min(a.y,min(b.y,c.y))+.5f)),y1=min(h-1,int(max(a.y,max(b.y,c.y))-.5f));
  if(x1<x0||y1<y0)return;
  float r=1.f/area;
  float bd=cy*r,cd=-by*r,bh=-cx*r,ch=bx*r;
  float dz=b.z-a.z,ez=c.z-a.z;
  float du=b.u-a.u,eu=c.u-a.u,dv=b.v-a.v,ev=c.v-a.v;
  // A small mip bias retains facial markings even at pointer sizes.
  float d2=max(sq(bd*du+cd*eu)+sq(bd*dv+cd*ev),sq(bh*du+ch*eu)+sq(bh*dv+ch*ev));
  float size0=float(mat.levels[0].w);d2*=size0*size0;
  int level=0;
  float threshold=mat.kind==1?8.f:4.8f;
  while(d2>threshold&&level+1<(int)mat.levels.size()){d2*=.25f;++level;}
  const auto& tex=mat.levels[level];
  for(int y=y0;y<=y1;++y){
   int index=y*w+x0;float p=bd*(x0+.5f-a.x)+bh*(y+.5f-a.y),q=cd*(x0+.5f-a.x)+ch*(y+.5f-a.y);
   for(int x=x0;x<=x1;++x,++index,p+=bd,q+=cd){
    if(p<-.00004f||q<-.00004f||p+q>1.00004f)continue;
    float z=a.z+dz*p+ez*q;if(z<=depth[index])continue;
    depth[index]=z;
    Vec col=tex.sample(a.u+du*p+eu*q,a.v+dv*p+ev*q);
    if(mat.kind==0){
     float key=a.key+(b.key-a.key)*p+(c.key-a.key)*q;
     float edge=a.edge+(b.edge-a.edge)*p+(c.edge-a.edge)*q;
     float luma=col.x*.28f+col.y*.57f+col.z*.15f;
     Vec grey{luma,luma,luma};col=mix(grey,col,1.172f);
     col=col*key+Vec{8,8,11}*edge;
    }else if(mat.kind==1){
     col=(col-Vec{22,22,22})*1.10f+Vec{19,19,19};
    }
    lit[index]=col.color()|0xff000000u;
   }
  }
 }
 void borders(float stroke){
  // A two-pass chamfer field makes a constant-width, round cutout, independent
  // of model scale. The dark keyline remains visible on light content.
  const int N=w*h,big=30000;
  distance.resize(N);
  int* t=distance.data();
  for(int j=0;j<N;++j)t[j]=lit[j]?0:big;
  for(int y=1;y<h-1;y++)for(int i=y*w+1,last=i+w-2;i<last;i++)if(t[i]){
   t[i]=min(min(t[i-1],t[i-w])+3,min(t[i-w-1],t[i-w+1])+4);
  }
  for(int y=h-2;y>0;--y)for(int i=y*w+w-2,last=i-w+2;i>last;--i)if(t[i]){
   t[i]=min(t[i],min(min(t[i+1],t[i+w])+3,min(t[i+w-1],t[i+w+1])+4));
  }
  const float dark=clamp(.012f*px,max(1.f,.795f*res),max(max(1.f,.795f*res),min(stroke*.96f,1.52f*res)));
  float r0=dark+stroke,edgeLimit=max(1.5f,px*.064f);
  for(int y=1;y<h-1;y++)for(int j=y*w+1,last=j+w-2;j<last;++j){
   if(!t[j]){
    float farDepth=min(min(depth[j-1],depth[j+1]),min(depth[j-w],depth[j+w]));
    float bias=depth[j]-farDepth;
    if(bias>edgeLimit){
     float shade=farDepth<-1e5f?.20f:.22f*smooth(edgeLimit,edgeLimit*2.3f,bias);
     lit[j]=0xff000000u|blend(lit[j]&0xffffff,0x211726,shade);
    }
   }else if(t[j]<=(r0+1)*3){
    float d=t[j]*(1.f/3.f)-.5f;
    float alpha=sat(r0+.5f-d);
    float inside=sat(dark+.5f-d);
    lit[j]=pixel(blend(0xffffff,0x342231,stroke>.001f?inside:1.f),alpha);
   }
  }
 }
public:
 vector<C> pixels;
 float offX=0,offY=0,res=1;
 R bounds={},outlineBox={};int W=0,H=0;
 float muzzleFacing=0;
 V muzzleAxis{},mouth{},eye[2]{},cheek[2]{},emit[2]{},sparkAcross[2]{},tendril[2]{};
 float visible[2]{};
 void render(int id,const Pose& pose,View view,float size,float scale=1,V shift={}){
  auto& rig=model(id);auto& theme=themes[id];
  Mat bones[maxBones];rig.skin(pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
  res=scale;int ss=(size*res<=328.f?2:1);
  res*=ss;
  // Smooth the very smallest thumbnail silhouettes with an extra sample grid.
  if(size*scale<=46){res*=1.5f;ss=3;}
  px=size*res;
  float unit=px/theme.unit;
  Projection camera(view,id);
  if(id==Ember){
   // Matched points on the upper lip and lower jaw in bind space.
   Vec top=bones[6].point({0,.403378f,.177700f});
   Vec bottom=bones[7].point({0,.379471f,.148629f});
   mouth=camera.apply(mix(top,bottom,.35f),view)*(size/theme.unit);
   Vec forward=bones[6].normal({0,0,1}).unit();
   muzzleAxis=camera.apply(top+forward,view)-camera.apply(top,view);
   muzzleFacing=camera.z.dot(forward);
  }
  Vec normalX=camera.x*camera.cr-camera.y*camera.sr,normalY=camera.x*camera.sr+camera.y*camera.cr,axisZ=camera.z;
  Vec key=Vec{-.42f,-.76f,.57f}.unit();
  float l=1e6f,t=1e6f,r=-1e6f,b=-1e6f;
  verts.resize(rig.vertices.size());
  float exposure=view.snare+(1-view.snare)*view.vines;
  bool extended=id==Bulb&&exposure>.0001f;
  if(extended)for(int k=0;k<2;k++){
   Vec end=bones[Vine::bulb].point(Vine::side(k).along(exposure));
   tendril[k]=camera.apply(end,view)*(size/theme.unit);
  }
  int j=0;
  for(auto& v:rig.vertices){
   int part=rig.parts[j];
   if(part>=3&&!extended){++j;continue;}
   Vec p{},n{};
   if(part>=3)Vine::side(part-3).skin(v,bones[Vine::bulb],exposure,p,n);
   else for(int k=0;k<4&&v.w[k];++k){
    const Mat& a=bones[v.bone[k]];
    p+=a.point(v.pos)*v.w[k];n+=a.normal(v.norm)*v.w[k];
   }
   if(part==2){
    // The packed tail flame has an authored root-to-tip texture coordinate.
    float k=sq(sat(1-v.v)),phase=view.fire;
    p.x+=k*(.011f*sin(phase*14+v.v*7)+.006f*sin(phase*19.3f-v.v*3));
    p.y+=k*.006f*cos(phase*12.5f+v.v*8);
    p.z+=k*(.013f*cos(phase*16.7f)+.008f*sin(phase*23.f));
   }
   auto xy=camera.apply(p,view);
   Part& a=verts[j++];
   a.x=xy.x*unit+shift.x*ss;a.y=xy.y*unit+shift.y*ss;
   a.z=camera.z.dot(camera.grounded(p,view)-camera.center)*view.zoom*unit;
   if(abs(a.x)>px*3||abs(a.y)>px*3){a.x=0;a.y=0;}
   a.u=v.u;a.v=v.v;
   if(part==1&&id==Karp&&view.closed){a.u+=.5f;}
   if(part==2)a.v+=.048f*sin(view.fire*13.f+v.u*9.1f+v.v*3.9f)*sin(pi*v.v);
   n=n.unit();Vec nn{normalX.dot(n),normalY.dot(n),axisZ.dot(n)};
   float k=nn.dot(key),rim=sq(1-sat(abs(nn.z)));
   a.key=.777f+.115f*smooth(-.16f,.115f,k)+.161f*sat(.55f+k*.66f)+.058f*rim;
   a.edge=.27f+.18f*rim+.95f*smooth(.72f,1.f,k);
   l=min(l,a.x);r=max(r,a.x);t=min(t,a.y);b=max(b,a.y);
  }
  // Project the centres of the skinned eyelids before viewport rounding.
  // The little closed-eye expression follows the actual head and its roll.
  if(view.dazed>.001f){
   for(int k=0;k<2;k++){
    V sum{};
    for(int i:rig.lids[k])sum+=V{verts[i].x-shift.x*ss,verts[i].y-shift.y*ss};
    eye[k]=sum/(res*float(max(size_t(1),rig.lids[k].size())));
   }
  }
  float stroke=view.rim*res,margin=stroke+max(5.f,.02f*px+3);
  outlineBox=inset({(l-ss*shift.x)/res,(t-ss*shift.y)/res,(r-ss*shift.x)/res,(b-ss*shift.y)/res},-view.rim-1.4f);
  int ox=int(floor((l-margin)/ss))*ss,oy=int(floor((t-margin)/ss))*ss;
  int block=ss*8;
  w=(int(r+margin-ox)/block+1)*block;
  h=(int(b+margin-oy)/block+1)*block;
  if(w<2||h<2||w>4096||h>4096)invalidData("Invalid 3D bounds");
  offX=(ox-ss*shift.x)/res;offY=(oy-ss*shift.y)/res;
  for(auto& v:verts){v.x-=ox;v.y-=oy;}
  lit.assign(w*h,0);depth.assign(w*h,-1e7f);
  for(auto& f:rig.faces){
   if(f.flags&&!extended)continue;
   triangle(verts[f.v[0]],verts[f.v[1]],verts[f.v[2]],rig.surfaces[f.mat]);
  }
  // Cull the far cheek against both its own normal and the front
  // surface. The arc must never shine through the other side of the head.
  visible[0]=visible[1]=0;
  if(id==Pika&&view.charge>.001f)for(int k=0;k<2;k++){
   Vec p=bones[5].point(rig.cheek[k]),normal=bones[5].normal(rig.facing[k]).unit();
   V q=camera.apply(p,view)*unit;
   cheek[k]=q/res;
   // Build a small electric zigzag in the head's bind frame. Both
   // axes pass through bone 5 and the same 3D projection as the cheek.
   // No screen-facing bias or time-dependent rotation.
   Vec ray{k?.91f:-.91f,-.657f,-.355f};
   Vec up{0,-.43f,.90f};
   up=(up-ray*(up.dot(ray)/ray.dot(ray))).unit();
   auto axis=[&](Vec local){
    return (camera.apply(p+bones[5].normal(local),view)-camera.apply(p,view));
   };
   emit[k]=axis(ray);sparkAcross[k]=axis(up);
   int a=int(q.x-ox+shift.x*ss),b=int(q.y-oy+shift.y*ss);
   if(a<0||a>=w||b<0||b>=h)continue;
   float gap=(depth[b*w+a]-camera.z.dot(p-camera.center)*view.zoom*unit)/px;
   visible[k]=smooth(-.035f,.318f,camera.z.dot(normal))*(1-smooth(.041f,.103f,gap));
  }
  borders(stroke);
  W=w/ss;H=h/ss;
  float dpi=res/ss;
  pixels.resize(W*H);
  if(ss==1)std::copy(lit.begin(),lit.end(),pixels.begin());
  else{
   int count=ss*ss;
   for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    int a=0,r0=0,g=0,b0=0;
    for(int v=0;v<ss;++v)for(int u=0;u<ss;++u){
     C c=lit[(y*ss+v)*w+x*ss+u];
     a+=c>>24;r0+=(c>>16)&255;g+=(c>>8)&255;b0+=c&255;
    }
    pixels[y*W+x]=((a/count)<<24)|((r0/count)<<16)|((g/count)<<8)|(b0/count);
   }
  }
  bounds=rect(offX,offY,W/dpi,H/dpi);
 }
 V grip(int id,float side)const{
  V result;float best=-1e9f;
  // Project the moving paw (snout for the quadruped, flyer and fish).
  for(int index:model(id).grips){
   auto& a=verts[index];V p{offX+a.x/res,offY+a.y/res};
   float distance=p.x*side-p.y*.11f;
   if(distance>best){best=distance;result=p;}
  }
  return result;
 }
 R at(V p)const{return {bounds.left+p.x,bounds.top+p.y,bounds.right+p.x,bounds.bottom+p.y};}
 void draw(Paint& g,V point,int slot=0,float alpha=1,bool reuse=false)const{
  if(!W||alpha<=.001f)return;
  g.stamp(slot,pixels.data(),W,H,at(point),alpha,reuse);
 }
};
}
