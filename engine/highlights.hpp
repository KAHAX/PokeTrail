#pragma once
#include "reel.hpp"
namespace trail {
// Focused interaction demo. All poses, colours, pin shapes, transitions
// and camera transforms are the same as the desktop app.
struct FeatureFilm {
 Paint g;Surface s;array<Pet,Count> group;
 Letter demo[Count];
 int wrong=0,cut=0,lit=0,fallen[Count]{},grabs[3]{},shapes[7]{};
 float zoom=1.f;
 int fps=60;
 V pixel[Count]{};C ink[Count]{};
 void frame(float scale=1,V origin={}){
  g.scale=scale*zoom;
  g.rt->SetTransform(Matrix3x2F::Scale(g.scale,g.scale)*Matrix3x2F::Translation(origin.x*zoom,origin.y*zoom));
 }
 static V grabPath(float t){
  V p{88.f,198.f};
  // Pause in each three-quarter pose. A small arc reverses into a
  // pull, then rolls over the top before reaching the other side.
  auto slide=[&](float a,float b,V q,float bend=0){
   if(t<=a)return;
   float w=smooth(a,b,t);p=mix(p,q,w);p.y+=sin(pi*w)*bend;
  };
  slide(1.09f,1.935f,{213,211},-12);
  slide(2.194f,2.84f,{182,139},-8);
  slide(2.816f,3.756f,{88,198},4);
  return p;
 }
 static V typePath(float t){
  V p{92,184};
  auto move=[&](float a,float b,V q){
   if(t>a)p=mix(p,q,smooth(a,b,t));
  };
  move(.16f,1.35f,{525,184});move(1.52f,2.05f,{746,184});
  move(2.48f,2.92f,{746,113});move(3.36f,3.90f,{544,113});
  move(4.35f,5.03f,{182,113});move(5.51f,5.98f,{104,215});
  return p;
 }
 static Pin hit(V p){
  V edge=sampleView().edgeAt(p);
  if(edge.x&&edge.y)return edge.x==edge.y?Pin::Backslash:Pin::Slash;
  if(edge.x)return Pin::Horizontal;
  if(edge.y)return Pin::Vertical;
  return contains(sampleView().sample,p)?Pin::Beam:Pin::Dot;
 }
 static const Studio& sampleView(){
  static const auto example=[](){
   auto stage=std::make_unique<Studio>();stage->sample=rect(182,113,564,148);return stage;
  }();
  return *example;
 }
 static V loopPoint(float t){
  float angle=tau*5*sat((t-.32f)/2.35f);
  V r=dir(pi-angle);
  return V{146,120}+V{r.x,r.y*.89f}*47.f;
 }
 void step(int scene,int tick){
  float dt=1.f/(2*fps),t=dt*tick;
  if(scene==0)for(int k=0;k<6;k++){
   float w=cycle((t-.043f*k+.04f)/2.5f);
   demo[k].advance(w>.106f&&w<.759f?(k?edgePin(k-1):Pin::Beam):Pin::Dot,dt);
  }
  for(int j=0;j<(scene==0?3:scene==1?1:6);j++){
   constexpr int holds[]={Pika,Bulb,Ember};
   int id=scene==0?holds[j]:scene==1?Turtle:j;
   Pet& m=group[id];
   V p=scene==0?grabPath(t):scene==1?typePath(t):loopPoint(t);
   if(!tick){
    m.cfg.theme=id;m.cfg.size=scene==0?(id==Pika?107:112):scene==1?86:106;
    m.screen=scene==0?rect(6,43,288,268):scene==1?rect(6,7,912,364):rect(5,27,290,188);
    m.reset(p);m.sinceGlance=0;
    for(int n=0;n<fps;n++)m.advance(p,dt);
   }else{
    Pin k=scene==1?hit(p):Pin::Dot;
    m.advance(p,dt,false,k!=Pin::Dot,false,k==Pin::Beam,k);
    if(!scene){
     if(tick==int(.33f*2*fps+.5f))m.event(Event::Down);
     if(tick==int(4.245f*2*fps+.5f))m.event(Event::Up);
    }
   }
  }
 }
 void title(bool night,const wchar_t* label,const wchar_t* cue){
  C dark=night?0xf9f9f9:0x272932,muted=night?0xadb1be:0x6a707e;
  ball(g,{35,31},14,0x211c25,0xff554b,White);
  g.text(L"PokéTrail",{59,30},21,dark,1,Paint::Roman);
  g.text(L"2.0",{165,33},12.7f,muted,1,Paint::Number);
  g.line({204,22},{204,42},muted,.31f,1);
  g.text(label,{223,31},16,dark,.98f,Paint::Title);
  g.text(cue,{937,31},15,muted,1,Paint::Medium,1);
 }
 void show(int id,V origin,int slot){
  auto& m=group[id];
  m.paint(g,false,slot);
  V p=(origin+m.tip)*zoom;
  pixel[slot]=p;ink[slot]=themes[id].accent;
  R r=m.body.outlineBox;
  if(!contains(inset(m.screen,-1),m.placed+V{r.left,r.top})||
     !contains(inset(m.screen,-1),m.placed+V{r.right,r.bottom}))cut++;
 }
 void holding(float t){
  title(false,L"长按左键",t<.33f?L"移到伙伴身边":t<1.09f?L"按住不动":t<3.98f?L"按住拖动":t<4.245f?L"停一下":L"松开左键");
  constexpr int ids[]={Pika,Bulb,Ember};
  constexpr const wchar_t* tips[]={L"脸颊放电",L"伸出藤鞭",L"双手抓住"};
  for(int j=0;j<3;j++){
   int id=ids[j];auto& theme=themes[id];auto& m=group[id];
   V origin{18.f+312*j,62};frame(1,origin);
   g.fill(rect(0,0,300,326),theme.paper,1,18.f);
   g.text(theme.cn,{19,24},16.6f,theme.ink,1,Paint::Title);
   g.text(tips[j],{281,24},13.5f,theme.ink,.84f,Paint::Medium,1);
   show(id,origin,j);
   if(id==Pika&&max(CheekFlash(m.view,m.body,0).alpha,CheekFlash(m.view,m.body,1).alpha)>.24f)lit++;
   if(m.hang>.98f&&(id!=Bulb||m.view.snare>.99f))grabs[j]++;
  }
  frame();
  g.fill(rect(18,400,924,122),0x252732,1,18.f);
  constexpr const wchar_t* labels[]={L"文本",L"左右",L"上下",L"左上 · 右下",L"右上 · 左下",L"移动"};
  for(int k=0;k<6;k++){
   float x=95.f+154*k;
   if(k)g.line({x-77,420},{x-77,502},White,.114f,1);
   g.text(labels[k],{x,496},13.1f,White,.84f,Paint::Medium,.5f);
   frame(2.63f,{x,447});
   pointerShape(g,{},themes[k].accent,demo[k].form,demo[k].u);
   frame();
  }
 }
 void typing(float t){
  auto& m=group[Turtle];
  Pin k=hit(m.tip);
  const wchar_t* name=k==Pin::Beam?L"经过文字":k==Pin::Horizontal?L"左右拉伸":
   k==Pin::Vertical?L"上下拉伸":resizePin(k)?L"沿对角线拉伸":L"自由移动";
  title(true,L"文字与边缘",name);
  if(m.letter.u>.95f)shapes[int(m.letter.form)]++;
  V origin{18,62};
  frame(1,origin);
  g.fill(rect(0,0,924,460),0x282a33,1,18);
  R r=sampleView().sample;
  g.fill(r,0x323640,1,11);
  g.frame(r,k==Pin::Dot?0x747986:0x85d9ff,.98f,1.6f,11);
  g.text(L"试试移动鼠标",{215,154},20,White,1,Paint::Title);
  g.text(L"经过文字时圆点拉长，移到边框时再顺着可拖动方向展开。",{215,184},14.4f,0xbfc5d8,1,Paint::Medium);
  for(V p:{V{182,113},V{746,113},V{182,261},V{746,261}}){
   g.fill(around(p,4),0x252832,1,1.35f);g.frame(around(p,4),0xb5dfff,1,1.5f,1.35f);
  }
  g.text(L"文本区域",{215,229},12.5f,0x7fd8fc,1,Paint::Title);
  g.line({18,333},{906,333},White,.093f,1);
  g.text(L"当前指针",{32,395},15.f,0xa1afbf,1,Paint::Title);
  g.dot({464,394},51,0x1c1d24);
  frame(3.47f,origin+V{464,394});
  pointerShape(g,{},themes[Turtle].accent,m.letter.form,m.letter.u);
  frame(1,origin);
  g.text(L"点击位置始终居中",{896,395},14,0xabb4c6,1,Paint::Medium,1);
  show(Turtle,origin,0);
 }
 void landing(float t){
  title(false,L"转晕彩蛋",t<2.67f?L"松开按键，快速绕五圈":t<3.7f?L"顺势转圈":t<4.45f?L"摇摇晃晃":t<6.f?L"失去平衡，倒地":t<6.52f?L"撑地起身":L"恢复跟随");
  for(int id=0;id<Count;id++){
   auto& theme=themes[id];auto& m=group[id];
   V origin{18.f+312*(id%3),62.f+236*(id/3)};
   frame(1,origin);
   bool dark=id>=3;auto pal=palette(id,dark);
   g.fill(rect(0,0,300,224),dark?pal.paper:theme.paper,1,17);
   g.text(theme.cn,{18,21},15.6f,pal.deep,1,Paint::Title);
   show(id,origin,id);
   if(m.dizzy.down>.96f)fallen[id]++;
  }
 }
 void render(bool gif,bool audit){
  if(!audit)_setmode(_fileno(stdout),_O_BINARY);
  fps=gif?50:60;zoom=gif?1.f:5.f/3.f;
  s.create(g,gif?960:1600,gif?540:900);
  int count=0;
  for(int scene=0;scene<3;scene++){
   if(gif&&scene==1)continue;
   int frames=(scene==0?5:scene==1?6:7)*fps;
   for(int n=0;n<frames;n++){
    float t=n/float(fps);
    if(n>0)step(scene,n*2-1);
    step(scene,n*2);
    g.begin(zoom);g.clear(scene==1?0x1b1d24:0xf9f9fb,1);
    if(scene==0)holding(t);
    else if(scene==1)typing(t);
    else landing(t);
    check(g.end());++count;
    if(audit){
     if(n%max(1,fps/3)==0||n==int(1.84f*fps)||n==frames-1){
      auto file=L"../checks/feature"+std::to_wstring(scene)+L"-"+std::to_wstring(n)+(gif?L"-gif.png":L".png");
      snap(file.c_str(),s);
     }
     for(int k=0;k<(scene==0?3:scene==1?1:6);k++){
      int x=int(pixel[k].x),y=int(pixel[k].y);
      if(x<0||y<0||x>=s.w||y>=s.h){wrong++;continue;}
      if(scene==1)continue;
      if((reinterpret_cast<C*>(s.bits)[y*s.w+x]&0xffffff)!=ink[k])wrong++;
     }
    }else{
     size_t bytes=size_t(s.w)*s.h*4;
     if(fwrite(s.bits,1,bytes,stdout)!=bytes)throw std::runtime_error("demo encoder disconnected");
    }
   }
  }
  fprintf(stderr,"Feature demo: %d frames, %d clipped, %d marker errors, %d lit, grabs %d %d %d, falls %d %d %d %d %d %d\n",count,cut,wrong,lit,grabs[0],grabs[1],grabs[2],fallen[0],fallen[1],fallen[2],fallen[3],fallen[4],fallen[5]);
  require(lit>fps&&wrong==0&&cut==0,"feature capture");
  for(int k:grabs)require(k>3*fps,"incomplete hold");
  for(int k:fallen)require(k>=fps,"incomplete landing");
  if(!gif)for(int k=1;k<=5;k++)require(shapes[k]>=7,"missing cursor shape");
 }
};
inline void featureFilm(bool gif,bool audit){
 auto reel=std::make_unique<FeatureFilm>();reel->render(gif,audit);
}
// A close-up of the two holds, generated from real press, motion and
// release samples. The same camera, scale and parent joints run on the
// desktop. Sample twice per GIF frame to include the short re-flash.
struct FocusLoop : FeatureFilm {
 static constexpr int count=308,lead=92;
 static constexpr int species[]={Pika,Bulb};
 static constexpr float scale=1.5f;
 static V heldPath(float t,int id){
  V start{id==Bulb?111.f:125.f,109},p=start;
  auto move=[&](float a,float b,V end,float bend=0){
   if(t<=a)return;
   float u=smooth(a,b,t);
   p=mix(p,end,u);p.y+=bend*sin(pi*u);
  };
  move(.702f,1.540f,{150,241});
  move(2.635f,3.423f,{236,212},-4);
  move(3.552f,4.252f,{182,125},-9);
  move(4.376f,5.302f,start,6);
  return p;
 }
 void simulate(int i){
  int j=i%(count*2);float t=j*.01f;
  for(int id:species){
   int px=id==Pika?97:110;
   auto& p=group[id];
   V v=heldPath(t,id);
   if(!i){
    p.cfg.theme=id;p.cfg.size=px;
    p.screen=rect(-500,-350,1350,1200);
    p.reset(v);
   }
   float period=1.f/.97f;
   float trim=round(count*.02f/period)*period-count*.02f;
   p.time+=trim*(smooth(.15f,1.35f,t)-smooth(.15f,1.35f,t-.01f));
   if(j==15)p.life.turn=6;
   if(j==52)p.event(Event::Down);
   if(j==541)p.event(Event::Up);
   p.advance(v,.01f);
  }
 }
 void panel(){
  frame();
  ball(g,{32,30},13,0x211c25,0xff554b,White);
  g.text(L"PokéTrail",{54,29},20,0x282a33,1,Paint::Roman);
  g.text(L"2.0",{155,32},12.7f,0x676c79,1,Paint::Number);
  g.line({193,21},{193,41},0x676c79,.28f,1);
  g.text(L"长按左键",{211,30},15,0x313440,1,Paint::Title);
  g.text(L"按住  ·  拖动  ·  松开",{830,30},14,0x666c79,1,Paint::Medium,1);
  for(int j=0;j<2;j++){
   int id=species[j];auto& a=themes[id];
   V origin{16.f+414*j,59};frame(1,origin);
   C color=j?a.ink:0xffde65;
   g.fill(rect(0,0,402,345),j?a.paper:0x2b2a39,1,19);
   g.text(a.cn,{21,27},18,color,1,Paint::Title);
   g.text(j?L"伸出藤鞭":L"脸颊放电",{381,27},14,j?color:0xffeda4,.88f,Paint::Medium,1);
   auto& m=group[id];
   // Track the pair as a single camera. Changing the parent transform
   // keeps every relative pixel, including the true click point.
   V center{134,130};
   V track=mix(m.anchor,m.tip,id==Pika?.19f:.26f);
   V pan=(m.tip-V{150,173})*.194f;
   V shift=center+pan-track;
   frame(scale,origin+shift*scale);
   m.paint(g,false,j);
   pixel[j]=origin+(m.tip+shift)*scale;
   ink[j]=a.accent;
   R r=m.body.outlineBox,viewport=rect(1,31,266,197);
   if(!contains(viewport,m.placed+shift+V{r.left,r.top})||
      !contains(viewport,m.placed+shift+V{r.right,r.bottom})||
      !contains(viewport,m.tip+shift))cut++;
  }
  frame();
 }
 void play(bool audit){
  if(!audit)_setmode(_fileno(stdout),_O_BINARY);
  s.create(g,848,420);
  int i=0,light=0,snare=0,back=0,front=0,side=0,off=0;
  float peak=0;vector<V> first[2],last[2];vector<int> parts;
  for(int f=0;f<=count;f++){
   int tick=(count+lead+f)*2;
   while(i<=tick)simulate(i++);
   if(f==0||f==count)for(int j=0;j<2;j++)landmarks(group[species[j]],f?last[j]:first[j],parts);
   if(f==count)break;
   g.begin();g.clear(0xf9f9fb,1);panel();check(g.end());
   auto& p=group[Pika];auto& v=group[Bulb];
   float hot=max(CheekFlash(p.view,p.body,0).alpha,CheekFlash(p.view,p.body,1).alpha);
   light+=hot>.25f;
   if(v.view.snare>.9995f&&v.down){
    snare++;
    float c=cos(v.view.yaw);
    back+=c<-.905f;front+=c>.965f;side+=abs(c)<.16f;
    float contact=((v.body.tendril[0]+v.body.tendril[1])*.5f+v.placed-v.tip).len();
    peak=max(peak,contact);
    if(contact>.5f)off++;
   }
   auto px=reinterpret_cast<C*>(s.bits);
   for(int k=0;k<2;k++){
    int x=int(pixel[k].x),y=int(pixel[k].y);
    if(x<0||x>=s.w||y<0||y>=s.h||(px[y*s.w+x]&0xffffff)!=ink[k])wrong++;
   }
   if(!f)require(hot>.76f&&v.view.snare>.9999f&&abs(v.view.yaw)<.12f,"opening pose");
   if(audit){
    if(f%14==0||f==count-1||f==8||f==57)
     snap((L"../checks/focus"+std::to_wstring(f)+L".png").c_str(),s);
   }else{
    size_t bytes=size_t(s.w)*s.h*4;
    if(fwrite(s.bits,1,bytes,stdout)!=bytes)throw std::runtime_error("GIF pipe closed");
   }
  }
  float gap=0;
  for(int k=0;k<2;k++)for(int j=0;j<int(first[k].size());j++)
   gap=max(gap,(first[k][j]-last[k][j]).len());
  fprintf(stderr,"Grip loop %d frames, %d lit %d held, views %d %d %d, contact %.3fpx %d off, %d clipped %d wrong colours, seam %.3fpx\n",
          count,light,snare,front,side,back,peak,off,cut,wrong,gap);
  require(light>=60&&snare>=205&&back>8&&front>20&&side>10&&cut==0&&wrong==0&&off==0&&gap<.75f,"close-up loop");
 }
};
inline void focusLoop(bool audit){std::make_unique<FocusLoop>()->play(audit);}
}
