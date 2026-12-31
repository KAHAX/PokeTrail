#pragma once
#include "studio.hpp"
#include "trials.hpp"
namespace trail {
using probe::require;
inline void cursorQA(){
 WindowDots dots;dots.prepare();
 for(int i=0;i<6;++i){
  auto c=probe::getCenter(dots.get(i,false),true);
  probe::hoverColors[i]=probe::getCenter(dots.get(i,true),true);
  require(probe::hoverColors[i]!=probe::savedHand&&probe::hoverColors[i]!=c,"hover shape missing");
  require(themes[i].accent==c,"native color mismatch");
 }
 printf("PASS 12 private cursor handles, measured hotspots and 6 exact center colors\n");
 auto await=[](auto predicate,const char* failure){
  double end=seconds()+7;
  while(!predicate()&&seconds()<end)Sleep(2);
  require(predicate(),failure);
 };
 CursorPair old;
 C base=probe::getCenter(old.arrow);
 require(base==probe::savedArrow&&probe::getCenter(old.link)==probe::savedHand&&probe::getCenter(old.beam)==probe::savedBeam,"private role baseline");
 probe::watchInk=true;
 Desktop d;Settings s;d.configure(s);d.start(nullptr);
 for(int lap=0;lap<2;++lap){
  int nr=probe::restore;
  d.enable(true);
  for(int i=0;i<6;++i){
   s.theme=i;s.size=Smallest+i*16;s.outline=i!=1;
   d.configure(s);
   await([&](){return probe::activeRGB==s.colors().accent;},"new desktop cursor");
   int f=probe::frame;probe::mouseX=290+i*98;probe::mouseY=200+i*41;
   probe::hit=VK_LBUTTON;
   await([&](){return probe::frame-f>=3;},"animated desktop");
   probe::hit=0;
  }
  int count=probe::beamChanges,arrows=probe::nset,marks=probe::inkChanges;
  int baseWidth=probe::markExtent;
  require(baseWidth>=11&&probe::beamHeight==baseWidth,"missing native text centre");
  probe::textArea=true;
  await([&](){return probe::markExtent>=baseWidth*1.5f;},"I-beam never extended");
  require(probe::inkCenter==s.colors().accent,"beam lost its centre colour");
  int mid=probe::inkChanges;
  Sleep(285);
  int stable=probe::beamChanges;
  for(int k=0;k<5;k++){
   int start=probe::frame;
   probe::misses=2;
   await([&](){return probe::frame>=start+5;},"typing intermission");
  }
  require(stable==probe::beamChanges&&arrows==probe::nset,"settled I-beam rewritten while typing");
  probe::textArea=false;
  await([&](){return probe::markExtent==baseWidth&&probe::inkChanges>mid+1&&probe::activeRGB==s.colors().accent;},"dot never came back");
  require(probe::inkChanges>=marks+5,"text cursor skipped the transition");
  Sleep(240);stable=probe::nset;Sleep(125);
  require(stable==probe::nset&&probe::beamChanges>count&&probe::beamHeight==baseWidth,
          "inactive beam or dot not released");
  d.enable(false);
  await([&](){return probe::restore>nr&&probe::activeRGB==base&&!probe::beamHeight;},"restoration");
 }
 // A partial native swap must restore all system cursor roles.
 int restored=probe::beamRestores;
 probe::watchInk=false;probe::rejectShape=true;d.enable(true);
 await([&](){return probe::beamRestores>restored&&!probe::beamHeight&&probe::activeRGB==base;},"incomplete lease did not roll back");
 probe::textArea=false;d.enable(false);
 s.keep=true;d.configure(s);
 int n=probe::nset;int f=probe::frame;d.enable(true);
 await([&](){return probe::frame-f>=5;},"native pointer mode");
 require(n==probe::nset,"unexpected lease");
 // Changing the checkbox while running should release all roles once.
 // Closing after that must not undo a subsequent change by the user.
 s.keep=false;d.configure(s);
 await([&](){return probe::activeRGB==s.colors().accent;},"resuming from system pointer mode");
 s.keep=true;d.configure(s);
 await([&](){return probe::activeRGB==base&&probe::edgeRestores[4]==4;},"live system pointer toggle");
 f=probe::frame;
 await([&](){return probe::frame-f>=3;},"pet stopped in system pointer mode");
 d.shutdown();require(probe::reloads==4,"missing or unexpected cursor scheme reload");
 printf("private restored roles, arrow %d hand %d beam %d mismatches %d\n",int(probe::restore),int(probe::linkRestores),int(probe::beamRestores),int(probe::wrongRestores));
 require(probe::linkRestores==4&&probe::beamRestores==4&&probe::restore==4&&!probe::wrongRestores,"restored the wrong cursor role");
 for(auto& restoredEdge:probe::edgeRestores)require(restoredEdge==4,"resize cursor missing on keep");
 fprintf(stderr,"PASS isolated desktop loop. %d swaps, %d restores, %d frames. No system changes.\n",
  int(probe::nset),int(probe::restore),int(probe::frame));
}
inline void windowQA(){
 struct HiddenWindow{
  HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
      0,0,int(W),int(H),nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  ~HiddenWindow(){if(h)DestroyWindow(h);}
 } window;
 require(window.h&&!IsWindowVisible(window.h),"hidden presentation window");
 Paint g;ComPtr<ID2D1HwndRenderTarget> target;
 auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
 auto win=D2D1::HwndRenderTargetProperties(window.h,SizeU(int(W),int(H)),D2D1_PRESENT_OPTIONS_IMMEDIATELY);
 check(g.factory->CreateHwndRenderTarget(props,win,&target));g.set(target.Get());
 for(float scale:{1.f,1.5f,2.f}){
  check(target->Resize(SizeU(UINT(W*scale),UINT(H*scale))));
  Studio u;u.nativePin=true;
  int changed=0,switched=0;
  u.onChange=[&](){changed++;};u.onSwitch=[&](){switched++;};
  vector<float> samples,avatars;
  auto hit=[&](int key){V p=middle(u.box(key));u.press(p,1,false);u.release(p,1);};
  for(int i=0;i<6;++i){
   hit(First+i);
   require(u.cfg.theme==i,"selector");
   for(int j=0;j<46;++j){
    double begin=seconds();
    if(j>=9)u.point({184+float(j*8),182.f+14*cos(j*.47f)});
    if(j==13)u.press(u.mouse,1,false);
    if(j==25)u.release(u.mouse,1);
    if(j==31)u.wheel(1);
    u.tick(.012f);g.begin(scale);u.render(g);check(g.end());
    if(j>16)samples.push_back(float((seconds()-begin)*1000));
    if(j<8&&j>2)avatars.push_back(float((seconds()-begin)*1000));
   }
   hit(ThemeMode);
  }
  require(!u.cfg.night,"theme return");
  hit(ToggleOutline);hit(ToggleEffects);hit(ToggleKeep);hit(ToggleAutoFade);
  require(!u.cfg.outline&&!u.cfg.effects&&u.cfg.keep&&!u.cfg.autoFade,"switches");
  hit(Apply);require(switched==1,"apply");
  for(int key:{SizeBar,StrengthBar,DistanceBar}){
   R r=u.box(key);
   u.press(middle(r),1,false);u.point({r.right-2,r.top+4});
   require((key==SizeBar?u.cfg.size:key==DistanceBar?u.cfg.distance:u.cfg.power)==(key==SizeBar?Biggest:key==DistanceBar?MaxDistance:100),"drag maximum");
   u.release({r.left+1,r.top+3},1);
   require((key==SizeBar?u.cfg.size:key==DistanceBar?u.cfg.distance:u.cfg.power)==(key==SizeBar?Smallest:0),"drag minimum");
  }
  require(changed>12,"control callbacks");
  std::sort(samples.begin(),samples.end());std::sort(avatars.begin(),avatars.end());
  printf("PASS hidden HWND at %.0f%% | play p50 %.2f ms p95 %.2f ms | large 3D p50 %.2f ms\n",
   scale*100,samples[samples.size()/2],samples[samples.size()*95/100],avatars[avatars.size()/2]);
 }
 require(!IsWindowVisible(window.h),"unexpected visible window");
}
inline void motionQA(){
 auto checkPet=[](Pet& p,V pos){
  require(p.tip.x==pos.x&&p.tip.y==pos.y,"marker moved away from event");
  require(std::isfinite(p.anchor.x+p.anchor.y+p.view.yaw+p.view.roll),"unstable control");
  require((p.anchor-p.tip).len()<p.currentSize*4+12,"unbounded follower");
 };
 int sequences=0;float maxA=0;
 for(int id=0;id<Count;++id){
  for(int rate:{60,90,120,144,165,240}){
   Pet p;p.cfg.theme=id;
   V a{240,300};p.reset(a);
   float dt=1.f/rate;
   auto step=[&](V b){p.advance(b,dt);checkPet(p,b);};
   auto wait=[&](float t){for(int i=0;i<int(round(t*rate));i++)step(p.tip);};
   for(int i=1;i<=rate;++i)step(a+V{64*i*dt,0});
   // At a slow walk the flyer should still be hovering and the fish
   // just starting to hop. Ground speed must be correct in all cases.
   float minimum=id==Mew?.105f:id==Karp?.18f:.55f;
   require(p.speed>43.f&&p.speed<85.f&&p.pace>minimum&&p.fast<.17f,"slow traversal");
   a=p.tip;
   for(int i=1;i<=rate;++i)step(a+V{520*i*dt,0});
   require(p.pace>.95f&&p.fast>.91f&&p.trail.x<-2,"chase");
   require(p.view.yaw>.60f&&p.anchor.x<p.tip.x,"look towards cursor");
   wait(.62f);require(p.pace<.045f&&p.trail.len()<.5f,"unsettled after coasting");
   wait(1.34f);require(p.pace<.009f&&p.trail.len()<.20f,"unsettled after landing");
   p.event(Event::Down);wait(.04f);p.event(Event::Up);wait(.05f);
   require(p.reach()>.82f,"single click stroke");
   p.event(Event::Down);p.event(Event::Up);
   require(p.anim.type==Act::Happy,"double click");
   wait(.95f);p.event(Event::Down);wait(.1f);step(p.tip+V{-34,28});wait(.17f);
   require(p.dragging&&p.haul>.82f,"drag and hold");
   p.event(Event::Up);require(p.anim.type==Act::Drop&&!p.down,"drop");
   wait(.5f);p.event(Event::Wheel,1);require(p.wheel.active(),"wheel action");
   wait(.9f);p.event(Event::Right);require(p.anim.type==Act::Look,"right click");p.event(Event::RightUp);
   p.event(Event::Middle);require(p.anim.type==Act::Jump,"jump");p.event(Event::MiddleUp);
   wait(.7f);a=p.tip;
   for(int i=0;i<rate*.55f;++i)step(a+V{72*sin(i*dt*tau*5.8f),0});
   require(p.anim.type==Act::Dizzy,"shake recognition");
   wait(12.1f);require(p.nap>1.39f,"sleep");step(p.tip+V{1,0});
   require(p.nap==0&&p.idle==0,"wake");
   p.cfg.autoFade=false;
   for(int i=0;i<140;++i)p.advance(p.tip,.09f);
   require(p.nap>1.4f,"automatic rest must be independent of auto fade");
   ++sequences;
  }
  Pet q;q.cfg.theme=id;q.reset({300,240});
  V last=q.anchor,vel{};
  int frame=-1;float accel=0,jerk=0;
  for(int i=0;i<600;++i){
   float t=i/120.f;
   V pos{300+420*(smooth(.20f,.85f,t)-smooth(1.02f,1.41f,t)+smooth(1.65f,2.5f,t)-smooth(2.85f,3.44f,t)),
         240+130*(smooth(.25f,.99f,t)-smooth(1.13f,1.94f,t))};
   q.advance(pos,1.f/120);V dp=q.anchor-last;
   if((dp-vel).len()>accel){accel=(dp-vel).len();frame=i;}
   jerk=max(jerk,dp.len());vel=dp;last=q.anchor;
  }
  maxA=max(maxA,accel);
  printf("smooth #%d | peak step %.1f | peak second difference %.2f px at %d\n",id,jerk,accel,frame);
 }
 printf("PASS %d interaction sequences at 60-240 Hz. Peak second difference %.2f px\n",sequences,maxA);
}


inline void edgeQA(){
 // Stress the projected silhouette against corners and negative desktop origins.
 Paint g;Surface s;s.create(g,744,496);
 int overlaps=0,outside=0,frames=0,update=0,missing=0;
 for(int id=0;id<6;id++)for(int size:{32,62,112}){
  Pet m;m.cfg.size=size;m.cfg.theme=id;m.screen=rect(-744,-496,744,496);
  m.reset({-705,-464});
  V last=m.anchor;float worst=0;
  V corners[]={{-743,-495},{-1,-495},{-1,-1},{-743,-1},{-743,-493},{-2,-2},{-367,-255},{-2,-468},{-735,-18}};
  for(int axis=0;axis<8;axis++)for(int step=0;step<33;step++){
   V pos=mix(corners[axis],corners[axis+1],smooth(.03f,.85f,step/32.f));
   if(axis==1&&step==2)m.event(Event::Down);
   if(axis==3&&step==18)m.event(Event::Up);
   if(step==23&&axis==4)m.event(Event::Wheel,-1);
   if(axis==5&&step==17){m.event(Event::Down);m.event(Event::Up);}
   m.advance(pos,1/60.f,false,axis==6);
   // It is valid to have part of the model BEHIND the marker. Check
   // the final composited hotspot in the preview, in addition to the
   // native hardware cursor tests run in cursorQA.
   g.begin(1,744,496);g.clear();m.paint(g,false);check(g.end());
   C center=reinterpret_cast<C*>(s.bits)[int(pos.y+496)*s.w+int(pos.x+744)]&0xffffff;
   if(center!=themes[id].accent)missing++;
   if(occupied(m,m.tip))overlaps++;
   R r=m.body.outlineBox;
   V a=m.placed+V{r.left,r.top},b=m.placed+V{r.right,r.bottom};
   if(!contains(inset(m.screen,-1),a)||!contains(inset(m.screen,-1),b))outside++;
   R bounds=inset(m.bounds(),-1);
   if(!contains(bounds,a)||!contains(bounds,b))update++;
   require(m.tip.x==pos.x&&m.tip.y==pos.y,"cursor drift");
   worst=max(worst,((m.placed-last).len()));last=m.placed;frames++;
  }
 }
 printf("Edges %d frames: %d pass behind dot, %d wrong dot pixels, %d outside, %d layer crops\n",frames,overlaps,missing,outside,update);
 require(!outside&&!update,"out of bounds");
 require(!missing,"marker obscured on monitor edge");
}
}
