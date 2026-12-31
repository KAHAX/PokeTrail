#pragma once
#include "qa.hpp"
#include "preferences.hpp"
namespace trail {
inline void thumbnailQA(){
 using Strip=TaskPreview;
 R screen=rect(-2560,0,2560,1440),box=rect(-1930,1210,656,172);
 require(Strip::match(L"TaskListThumbnailWnd",false,true,box,screen)&&
         Strip::match(L"Xaml_WindowedPopupClass",true,false,box,screen)&&
         Strip::match(L"XamlExplorerHostIslandWindow",true,true,box,screen)&&
         Strip::match(L"NewShellHost",true,true,box,screen),"taskbar host not recognized");
 for(auto name:{L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"CabinetWClass",L"tooltips_class32",L"#32768"})
  require(!Strip::match(name,true,true,box,screen),"ordinary Explorer surface mistaken for a preview");
 require(!Strip::match(L"OtherApp",false,true,box,screen)&&
         !Strip::match(L"OtherApp",true,true,screen,screen)&&
         !Strip::match(L"TaskListThumbnailWnd",true,true,rect(630,1210,656,172),screen),"wrong monitor or owner");
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 int small=0,full=0;
 {
  PointerLease lease;
  require(lease.preview(true)&&!scheme.writes,"preview without pointer ownership");
  for(int id=0;id<Count;id++){
   require(lease.acquire(themes[id]),"could not lease preview roles");
   auto measure=[&](int index){
    int extent=0;
    require(probe::getCenter(scheme.slots[index],true,nullptr,&extent)==themes[id].accent,"wrong preview colour");
    return extent;
   };
   small=measure(0);
   auto beam=scheme.slots[2];
   int start=scheme.writes;
   for(int j=0;j<500;j++)require(lease.preview(true),"preview pin");
   full=measure(0);
   require(lease.onPreview()&&measure(1)==full&&full>=9&&full>=3*small&&scheme.writes==start+2&&
           beam==scheme.slots[2]&&lease.safe(),"thumbnail kept a tiny dot or reinstalled roles");
   require(lease.preview(false)&&!lease.onPreview()&&measure(0)==small&&measure(1)==small&&
           scheme.writes==start+4&&beam==scheme.slots[2],"preview exit did not return to the normal overlay");
   require(lease.preview(true),"re-enter");
   lease.release();
   require(!lease.onPreview()&&visibleRoles()&&probe::getCenter(scheme.slots[0])==probe::savedArrow&&
           probe::getCenter(scheme.slots[1])==probe::savedHand,"pausing on preview left an override");
  }
  for(int role:{0,1}){
   require(lease.acquire(themes[Turtle]),"preview failure case setup");
   scheme.delayRole=role;scheme.failuresLeft=1;
   require(!lease.preview(true),"ignored a failed shell cursor write");
   lease.release();
   require(!lease.restoreError()&&visibleRoles()&&probe::getCenter(scheme.slots[0])==probe::savedArrow&&
           probe::getCenter(scheme.slots[1])==probe::savedHand,"partial preview update did not recover");
  }
 }
 probe::trial=nullptr;
 int checked=0;
 for(float scale:{1.f,1.25f,1.5f,2.f}){
  auto px=[&](float x){return LONG(round(x*scale));};
  RECT tile{px(box.left),px(box.top),px(box.right),px(box.bottom)};
  auto area=Strip::logical(tile,scale);
  Strip strip;Pet m;m.cfg.theme=Turtle;m.cfg.size=50;m.cfg.distance=24;
  m.screen=screen;m.reset({-1620,1416});
  DesktopFrames frames;Region region;
  for(int n=0;n<196;n++){
   double t=n/60.;float dt=1.f/60;
   bool visible=n>=12&&n<150;
   V p{float(-1620+270*sin(.066*n)),n<32||n>=150?1416.f:1308.f+50.f*sin(.12f*n)};
   m.advance(p,dt);
   auto host=reinterpret_cast<HWND>(uintptr_t(n<88?1:2));
   strip.observe(visible&&n!=52&&n!=53?host:nullptr,area,t);
   V home=m.anchor;
   {
    Strip::Placement placement(strip,m,dt);
    if(n>25&&n<150){
     require(strip.native(t)&&strip.side==Strip::Top,"moving across thumbnails changed edge");
     region.update(m,scale,t);frames.draw(m,region,scale,true);
     auto out=m.body.outlineBox;
     require(m.placed.y+out.bottom<=area.top-1&&height(out)>30&&height(out)<85,
             "preview covered the raised companion or resized the model");
     checked++;
    }
    if(n==195)require(!strip.native(t)&&(home-m.anchor).len()<.01f,"preview displacement leaked after exit");
   }
   require((m.tip-p).len2()<.001f&&(m.anchor-home).len2()<.001f&&m.screen.bottom==screen.bottom&&
           m.drawSize()==50,"preview changed hit target, pose, size or screen");
  }
 }
 printf("PASS 6 preview colours, %d -> %d px native dot, partial restore, %d unobscured Squirtle frames on 4 DPIs\n",
        small,full,checked);
}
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
   r.update(pet,dpi,t);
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

// Exercise the actual panel roles and the shell paths, including an
// Explorer details list, its splitter, column headers and renaming field.
inline void explorerQA(){
 Studio u;u.active=true;
 auto panel=[&](V p,int expected){
  u.point(p);
  require(u.panelRole()==expected&&systemShape(expected)&&!u.drawLocalPet(),"wrong control role or duplicate pet");
 };
 for(int i:{Minimize,Close,ThemeMode,CheckUpdate,ShowDizzy,Apply,ToggleOutline,ToggleEffects,
            ToggleKeep,ToggleLogin,ToggleAutoFade})panel(middle(u.box(i)),1);
 for(int i=First;i<=Last;i++)panel(middle(u.box(i)),1);
 for(int i:{DistanceBar,StrengthBar,SizeBar})panel(middle(u.box(i)),3);
 panel({93,30},0);panel(middle(u.box(Stage)),0);panel(middle(u.sample),2);
 panel({u.sample.left,middle(u.sample).y},3);panel({middle(u.sample).x,u.sample.top},4);
 panel({u.sample.left,u.sample.top},5);panel({u.sample.right,u.sample.top},6);
 u.active=false;require(u.drawLocalPet(),"paused preview missing");
 u.active=true;u.playing=true;require(u.drawLocalPet(),"explicit demo missing");
 CursorSample cursor;HCURSOR shape=nullptr;POINT pos{};bool hidden=false;
 probe::mouseX=321;probe::mouseY=219;
 require(cursor.sample(1.,pos,shape,hidden)&&pos.x==321&&pos.y==219,"stale shell position");
 probe::positionMiss=2;
 for(int i=1;i<=2;i++)require(!cursor.sample(1+i*.013,pos,shape,hidden)&&cursor.defer,"brief loss used stale role position");
 probe::mouseY+=2;
 require(cursor.sample(1.04,pos,shape,hidden)&&!cursor.defer&&pos.y==221,"position did not resume");
 probe::positionMiss=1;
 require(!cursor.sample(1.2,pos,shape,hidden)&&!cursor.defer,"position frozen too long");
 require(cursor.sample(1.21,pos,shape,hidden),"position stale after loss");
 probe::positionMiss=1;probe::misses=1;
 require(!cursor.sample(1.22,pos,shape,hidden)&&!cursor.defer,"inaccessible desktop not hidden");
 probe::misses=0;probe::positionMiss=0;
 int frames=0,pixels=0,retile=0,missing=0,excess=0,marks=0;
 float worst=0;
 for(int hz:{30,60,144,240}){
  float dt=1.f/hz;
  Reading fade;
  for(int i=0;i<4*hz;i++){
   bool text=i%hz<hz/9;
   require(fade.advance(true,text,text,false,dt,960)>.9999f,"a fast sweep across a label flashed");
  }
  for(int i=0;i<hz;i++)fade.advance(true,true,true,false,dt,0);
  require(fade.focused&&abs(fade.fade.x-(1-Reading::dim))<.001f,"reading did not take over on stop");
  for(int id=0;id<Count;id++)for(int path=0;path<4;path++){
   float dpi=hz==30?1.25f:hz==60?1.5f:hz==240?2.f:1.f;
   Pet p;p.cfg.theme=id;p.cfg.size=50;p.cfg.power=0;p.cfg.distance=path==2?MaxDistance:path==1?24:0;
   p.screen=rect(0,0,2560,1440);
   Region r;DesktopFrames rendered;
   for(int k=0;k<=4*hz;k++){
    float t=k*dt;
    V q{1260+118*sin(t*4),1392+39*cos(t*11)};
    bool link=q.y>=1392,text=false,wait=false;
    Pin edge=Pin::Dot;
    if(path==1){
     q={324+25*cos(t*9),543+493*sin(t*2.9f)};
     link=false;wait=k%51<3;
    }else if(path==2){
     q={485+429*cos(t*3.9f),101+96*sin(t*6)};
     link=q.x<245||q.y<=27;text=!link&&q.x<460&&q.y>96;
     if(abs(q.x-248)<6||abs(q.x-727)<7||abs(q.x-872)<5)edge=Pin::Horizontal;
    }else if(path==3){
     q={690+344*sin(t*2.8f),746+31*sin(t*12)};
     link=false;p.cfg.distance=int(round(MaxDistance*sat(t*.5f)));
    }
    q={round(q.x*dpi)/dpi,round(q.y*dpi)/dpi};
    if(!k)p.reset(q);
    V oldAnchor=p.anchor,oldPin=p.tip;Region before=r;
    p.advance(q,dt,link,text||resizePin(edge),wait,text,edge);
    if(path==1||path==2){
     if(k%hz==hz/5)p.event(Event::Down);
     if(k%hz==hz*3/5)p.event(Event::Up);
    }
    r.update(p,dpi,t);
    // Even far away, a departing click must never drag the window
    // behind it and then release it in a single frame.
    r.fadeMarks(p,dpi);
    for(const auto& mark:p.sparks)if(mark.visibility<1)marks++;
    auto bounds=p.bounds();
    require(r.x<=bounds.left*dpi&&r.y<=bounds.top*dpi&&r.x+r.w>=bounds.right*dpi&&r.y+r.h>=bounds.bottom*dpi,
            "shell pose clipped by backing store");
    if(k){
     if(before.w!=r.w||before.h!=r.h)retile++;
     V box{float(r.x-before.x),float(r.y-before.y)};
     float extra=box.len()-dpi*max((p.anchor-oldAnchor).len(),(p.tip-oldPin).len());
     if(extra>1.5f)excess++;
     worst=max(worst,extra);
    }
    if(id==Turtle||(hz==144&&path==0)){
     Surface& s=rendered.draw(p,r,dpi,false);
     int tx=int(round(p.tip.x*dpi))-r.x,ty=int(round(p.tip.y*dpi))-r.y;
     int radius=int(ceil(15*dpi)),count=0;
     for(int y=0;y<r.h&&count<48;y+=2)for(int x=0;x<r.w;x+=2){
      if(abs(x-tx)<=radius&&abs(y-ty)<=radius)continue;
      if(s.bits[(y*r.w+x)*4+3]>48)count++;
     }
     if(count<24)missing++;
     pixels++;
    }
    frames++;
   }
  }
 }
 printf("panel, tray and Explorer: %d poses, %d rendered, %d missing, %d resizes, %d discontinuities, max excess %.2f physical px\n",
        frames,pixels,missing,retile,excess,worst);
 require(marks>0&&!missing&&!retile&&!excess,"unexpected layer jump or blank frame");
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
  tray.items.back().box=RECT{1700,1200,1820,1250};
  require(!order.check(tray,pet,pin),"moving tooltip away caused a raise");
  tray.items.back().box=RECT{2225,1230,2345,1280};
  require(order.check(tray,pet,pin),"same tooltip re-entering hid the pet");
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
 if(captureExclusionAvailable()&&overlay.recordingMode()!=-1){
  require(overlay.recordingMode()==0,"recording enabled at launch");
  for(int mode:{1,0,1,0}){
   overlay.toggleRecording();until(probe::frame+3);
   require(overlay.recordingMode()==mode,"tray switch not applied");
  }
 }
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
