#pragma once
#include "qa.hpp"
#include "preferences.hpp"
namespace trail {
inline void readingQA(){
 // An older user's sleep preference must not disable reading or naps.
 PreferencesFile file;
 file.dir=L"../checks/read-"+std::to_wstring(GetCurrentProcessId());
 require(!!CreateDirectoryW(file.dir.c_str(),nullptr),"create isolated preference fixture");
 auto path=file.dir+L"/settings.ini";
 for(int nap:{0,1}){
  auto f=_wfopen(path.c_str(),L"wb");
  require(f!=nullptr,"create legacy settings");
  fprintf(f,"PokeTrail 1\nsize=50\nspeed=33\nspecies=4\noutline=1\neffects=0\nnap=%d\nkeep=1\nnight=1\n",nap);
  if(nap)fprintf(f,"distance=18\n");
  fclose(f);
  auto s=file.load();
  require(s.size==50&&s.power==33&&s.theme==4&&s.outline&&!s.effects&&s.autoFade&&s.keep&&s.night&&
          s.distance==nap*18,"legacy preference migration");
  for(bool on:{false,true}){
   s.autoFade=on;require(file.write(s),"persist auto fade");
   auto back=file.load();
   require(back.autoFade==on&&back.distance==s.distance&&back.keep&&back.theme==s.theme,"auto fade round trip");
  }
 }
 DeleteFileW(path.c_str());RemoveDirectoryW(file.dir.c_str());
 int frames=0;
 for(int hz:{30,60,120,144,165,240}){
  float dt=1.f/hz;
  for(bool keep:{false,true}){
   Pet m;m.cfg.keep=keep;m.cfg.size=50;m.reset({510,275});
   auto tick=[&](bool text,bool link=false){
    float alpha=m.opacity;
    m.advance(m.tip,dt,link,text,false,text);
    require(m.opacity>=Reading::dim-.0001f&&m.opacity<=1&&abs(m.opacity-alpha)<5.32f*dt,"discontinuous opacity");
    frames++;
   };
   for(int i=0;i<2*hz;i++)tick(i%2);
   require(m.opacity==1&&m.letter.u==0,"single samples pulsed the pet");
   for(int i=0;i<hz;++i)tick(true);
   for(int i=0;i<3*hz;++i){
    bool text=i%max(2,int(.1f*hz))==0;
    tick(text,!text);
    require(abs(m.opacity-Reading::dim)<.0001f&&m.letter.u==1&&m.hoverLift.x<.001f,"inline icons broke reading");
   }
   m.cfg.autoFade=false;
   for(int i=0;i<hz;++i)tick(true);
   require(m.opacity>.9999f&&m.letter.u==1,"disabling transparency removed text input");
   for(int i=0;i<6*hz;i++)tick(true);
   require(m.nap>1.f,"rest was disabled with transparency");
   m.advance(m.tip+V{1,0},dt,false,true,false,true);
   require(!m.nap,"did not wake with transparency off");
   m.cfg.autoFade=true;
   for(int i=0;i<hz;++i)tick(true);
   for(int i=0;i<int(.15f*hz);i++)tick(false);
   require(abs(m.opacity-Reading::dim)<.0001f,"short break in text caused a flash");
   for(int i=0;i<hz;i++)tick(false);
   require(m.opacity>.9999f&&m.letter.u==0,"leaving text left residual fade");
  }
 }
 printf("PASS legacy and saved preferences, %d reading frames at 30-240 Hz, native pointer, switching, sleep and wake\n",frames);
}

// Compare the actual pixels of a complete frame against precisely the
// same pose with the cursor omitted. Only the small hotspot may differ.
inline void morphPixelsQA(){
 DesktopFrames shown,reference;
 int frames=0,interruptions=0,mismatches=0,empty=0;
 float worstShift=0;
 for(int id=0;id<Count;id++)for(float dpi:{1.f,1.5f,2.f}){
  Pet pet;pet.cfg.theme=id;pet.cfg.size=50;pet.cfg.power=0;pet.cfg.distance=8;
  V origin{430,290};pet.reset(origin);
  Region r;double t=0;
  BYTE* front=nullptr;int priorIndex=0;C sample=0;
  for(int role=1;role<=8;role++)for(int n=0;n<84;n++){
   float dt=1.f/60;t+=dt;
   bool on=(n>=3&&n<10)||(n>=19&&n<52);
   bool text=role==1&&on,link=role==7&&on,busy=role==8&&on;
   Pin edge=on&&role>=2&&role<=6?Pin(role):Pin::Dot;
   V at=origin+V{round(22.f*sin(float(t)*4.f)*dpi),round(7.f*cos(float(t)*3.f)*dpi)}/dpi;
   V prior=pet.anchor;
   pet.advance(at,dt,link,text||resizePin(edge),busy,text,edge);
   if(n==17){
    bool shrinking=role<=6?pet.letter.v<0:role==7?!pet.previousLink:pet.waiting.velocity<0;
    require(shrinking,"test failed to interrupt an active shape");interruptions++;
   }
   if(n==49){
    bool complete=role<=6?pet.letter.u==1:role==7?pet.linkAmount>.98f:pet.waiting.progress==1;
    require(complete,"shape did not reach its target");
   }
   worstShift=max(worstShift,(pet.anchor-prior).len());
   r.update(pet.bounds(),dpi,t);
   auto& out=shown.draw(pet,r,dpi,false);
   // The previous surface must survive both rendering and a region resize.
   if(front){
    require(front!=out.bits,"drawing into the front buffer");
    require(reinterpret_cast<C*>(front)[priorIndex]==sample,"previous frame was cleared");
   }
   auto& ref=reference.draw(pet,r,dpi,true);
   auto a=reinterpret_cast<const C*>(out.bits),b=reinterpret_cast<const C*>(ref.bits);
   int tx=int(round(at.x*dpi))-r.x,ty=int(round(at.y*dpi))-r.y;
   int pad=int(ceilf(15*dpi)),area=0,peak=0,index=0;
   for(int y=0,j=0;y<r.h;y++)for(int x=0;x<r.w;x++,j++){
    if(abs(x-tx)<=pad&&abs(y-ty)<=pad)continue;
    if(a[j]!=b[j])mismatches++;
    int alpha=a[j]>>24;
    if(alpha>50)area++;
    if(alpha>peak){peak=alpha;index=j;}
   }
   if(area<50*dpi*dpi||peak<75)empty++;
   priorIndex=index;
   front=out.bits;sample=a[index];frames++;
  }
 }
 printf("DIB 6 pets x 8 roles x 3 scales, %d frames, %d reversals, %d non-pointer pixel differences, %d missing bodies, max step %.2f px\n",
        frames,interruptions,mismatches,empty,worstShift);
 require(!mismatches&&!empty&&worstShift<11,"cursor animation blanked or changed the body");
}

inline void trayQA(){
 // Reproduce the overflow flyout, a hidden XAML host, the one-pixel
 // helper and a tooltip. No real taskbar icon or application is opened.
 struct Stack {
  struct Item{int id;RECT box;};
  vector<Item> items;size_t i=0;
  bool next(HWND& id,RECT& box){
   if(i>=items.size())return false;
   id=reinterpret_cast<HWND>(INT_PTR(items[i].id));box=items[i++].box;return true;
  }
  bool cloaked(HWND h)const{return INT_PTR(h)==2;}
 };
 const RECT pet{2220,1228,2270,1278},pin{2212,1262,2228,1278};
 LayerOrder order;
 Stack shell{{{1,{2221,1267,2222,1268}},{2,{0,0,2560,1440}},{3,{0,1392,2560,1440}}}};
 require(!order.check(shell,pet,pin),"nonoverlapping topmost window caused a raise");
 for(int i=0;i<48;i++){
  Stack tray=shell;tray.items.push_back({4,{2170,1158,2404,1392}});
  require(order.check(tray,pet,pin),"tray did not restore z-order");
  for(int j=0;j<80;j++)require(!order.check(tray,pet,pin),"periodic flyout raise");
  tray.items.push_back({5,{2235,1222,2360,1251}});
  require(order.check(tray,pet,pin)&&!order.check(tray,pet,pin),"tooltip above pet missed or repeatedly raised");
  require(!order.check(shell,pet,pin),"closing flyout should not reorder");
 }
 int shown=probe::showCalls,start=probe::frame;
 probe::mouseX=625;probe::mouseY=390;
 Settings s;s.size=50;
 Desktop overlay;overlay.configure(s);overlay.start(nullptr);overlay.enable(true);
 auto until=[](int goal){
  double end=seconds()+3;
  while(probe::frame<goal&&seconds()<end)Sleep(1);
  require(probe::frame>=goal,"tray renderer stalled");
 };
 until(start+6);
 int writes=probe::nset;
 for(int n=0;n<60;++n){
  probe::mouseX=625+(n%5)*21;probe::mouseY=390+(n/5%4)*23;
  probe::overLink=n%5==1;probe::hit=n%6==2?VK_LBUTTON:0;
  if(n%3==1)probe::misses=2;
  until(probe::frame+3);
 }
 probe::overLink=false;probe::hit=0;
 overlay.shutdown();
 require(probe::showCalls==shown+1&&probe::nset==writes,"tray restored or showed the layer more than once");
 printf("PASS 48 flyout/tooltip cycles, 60 icon changes, %d live DIB frames, one initial show, no cursor reinstalls\n",int(probe::frame)-start);
}
}
