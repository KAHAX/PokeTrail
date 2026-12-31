#pragma once
#include "pointer.hpp"
namespace trail {
inline bool keepDuringPeek(HWND layer){
 BOOL exclude=TRUE;
 return SUCCEEDED(DwmSetWindowAttribute(layer,DWMWA_EXCLUDED_FROM_PEEK,&exclude,sizeof(exclude)));
}
// Some taskbar thumbnail hosts occupy a shell layer above ordinary
// topmost HWNDs. Keep the pet out of the card without changing the
// physical cursor, the model scale, the walking path or the user's DPI.
struct TaskPreview {
 enum Side {None,Top,Bottom,Left,Right};
 HWND card=nullptr;
 R box{};
 Side side=None;
 double pollAt=0,seen=-10;
 Damped x,y;
 bool locked=false;
 float approaching=0;
 void unlock(){locked=false;approaching=0;}
 static bool match(const wchar_t* name,bool shell,bool popup,R r,R screen){
  if(r.right<=screen.left||r.bottom<=screen.top||r.left>=screen.right||r.top>=screen.bottom)return false;
  if(width(r)<68||height(r)<34||width(r)>width(screen)+96||height(r)>height(screen)+96)return false;
  if(width(r)>.83f*width(screen)&&height(r)>.73f*height(screen))return false;
  if(!wcscmp(name,L"TaskListThumbnailWnd"))return true;
  if(!shell)return false;
  if(!wcscmp(name,L"Shell_TrayWnd")||!wcscmp(name,L"Shell_SecondaryTrayWnd")||
     !wcscmp(name,L"WorkerW")||!wcscmp(name,L"Progman")||!wcscmp(name,L"CabinetWClass")||
     !wcscmp(name,L"ExploreWClass")||!wcscmp(name,L"#32768")||!wcscmp(name,L"tooltips_class32"))return false;
  // XAML class names vary between Windows builds. Fall back to the
  // taskbar process's own captionless flyouts near a monitor edge.
  bool host=!wcscmp(name,L"Xaml_WindowedPopupClass")||
            !wcscmp(name,L"XamlExplorerHostIslandWindow")||
            !wcscmp(name,L"Windows.UI.Composition.DesktopWindowContentBridge")||
            !wcscmp(name,L"TopLevelWindowForOverflowXamlIsland")||
            !wcscmp(name,L"Windows.UI.Core.CoreWindow")||
            !wcscmp(name,L"Microsoft.UI.Content.PopupWindowSiteBridge");
  if(!host&&!popup)return false;
  float dy=min(abs(r.top-screen.top),abs(screen.bottom-r.bottom));
  float dx=min(abs(r.left-screen.left),abs(screen.right-r.right));
  return (dy<152&&height(r)<=min(515.f,.65f*height(screen)))||
         (dx<152&&width(r)<=min(515.f,.65f*width(screen)));
 }
 static R logical(RECT r,float k){return {r.left/k,r.top/k,r.right/k,r.bottom/k};}
 void sample(HWND layer,const Pet& m,float scale,double now){
  if(now<pollAt||!IsWindowVisible(layer))return;
  pollAt=now+.025;
  const auto& screen=m.screen;
  float edge=min(min(m.tip.x-screen.left,screen.right-m.tip.x),
                 min(m.tip.y-screen.top,screen.bottom-m.tip.y));
  if(!card&&edge>768.f)return;
  HWND found=nullptr;R candidate{};
  // Only inspect nearby shell geometry and class names. No titles,
  // pixels, file names, or global event/keyboard hooks are needed.
  DWORD shell=0,bar=0;
  // A XAML child can receive the hover even when its top-level host
  // isn't in the ordinary Z order. Keep a visible host through changes
  // of its child thumbnail and the Explorer preview animation.
  POINT p{LONG(round(m.tip.x*scale)),LONG(round(m.tip.y*scale))};
  HWND direct=GetAncestor(WindowFromPoint(p),GA_ROOT),walk=layer;
  for(int i=-2;i<48;++i){
   HWND h=i==-2?card:direct;
   if(i>=0){
    h=GetWindow(walk,GW_HWNDPREV);
    if(!h||h==walk)break;
    walk=h;
    if(h==card||h==direct)continue;
   }
   if(!h||h==layer||(i==-1&&h==card))continue;
   RECT r{};
   if(!IsWindowVisible(h)||IsIconic(h)||!GetWindowRect(h,&r))continue;
   R bounds=logical(r,scale);
   if(width(bounds)<68||height(bounds)<34||
      (width(bounds)>.83f*width(screen)&&height(bounds)>.73f*height(screen)))continue;
   if(!contains(inset(bounds,-74.f),m.tip)&&!contains(inset(bounds,-m.drawSize()*.78f),m.anchor))continue;
   wchar_t name[100]{};
   if(!GetClassNameW(h,name,100))continue;
   DWORD owner=0;GetWindowThreadProcessId(h,&owner);
   if(!shell){
    GetWindowThreadProcessId(GetShellWindow(),&shell);
    if(HWND taskbar=FindWindowW(L"Shell_TrayWnd",nullptr))GetWindowThreadProcessId(taskbar,&bar);
   }
   LONG_PTR style=GetWindowLongPtrW(h,GWL_STYLE);
   if(!match(name,owner&&(owner==shell||owner==bar),(style&WS_POPUP)&&!(style&WS_CAPTION),bounds,screen))continue;
   DWORD cloak=0;
   if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloak,sizeof cloak))&&cloak)continue;
   RECT frame{};
   if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof frame))&&
      frame.right>frame.left&&frame.bottom>frame.top)bounds=logical(frame,scale);
   found=h;candidate=bounds;break;
  }
  observe(found,candidate,now);
 }
 void observe(HWND found,R candidate,double now){
  if(found){
   if(found!=card||abs(candidate.top-box.top)>96||abs(candidate.left-box.left)>160){
    side=None;unlock();
   }
   if(abs(candidate.top-box.top)>4||abs(candidate.left-box.left)>4||
      abs(candidate.right-box.right)>4||abs(candidate.bottom-box.bottom)>4)unlock();
   card=found;box=candidate;seen=now;
  }else if(card&&now-seen>.07){
   // Ignore the short break between adjacent thumbnail groups.
   card=nullptr;side=None;unlock();
  }
 }
 bool native(double now)const{return card||now-seen<.16;}
 bool moving()const{return abs(x.v)+abs(y.v)>.03f;}
 // An extremity can move farther than the previous frame predicts.
 // Constrain this frame's final silhouette once it reaches the edge.
 R work(R screen)const{
  if(!locked||!card)return screen;
  if(side==Top)screen.bottom=min(screen.bottom,box.top-3);
  if(side==Bottom)screen.top=max(screen.top,box.bottom+3);
  if(side==Left)screen.right=min(screen.right,box.left-3);
  if(side==Right)screen.left=max(screen.left,box.right+3);
  return screen;
 }
 // Follow one long edge for the entire strip. Choosing another edge as
 // a limb moves would send the pet through the card. A narrow gap near
 // the taskbar is usable only if it fits the animated silhouette.
 static Side choose(R r,R screen,float size,V tip){
  float room=size*1.45f+12;
  float l=r.left-screen.left,t=r.top-screen.top;
  float b=screen.bottom-r.bottom,a=screen.right-r.right;
  auto best=[&](float first,float last,float p,float mid,Side before,Side after){
   if(first<room&&last<room)return None;
   if(first<room)return after;
   if(last<room)return before;
   return p<mid?before:after;
  };
  Side alongX=best(t,b,tip.y,middle(r).y,Top,Bottom);
  Side alongY=best(l,a,tip.x,middle(r).x,Left,Right);
  if(width(r)>=height(r)*.82f)return alongX!=None?alongX:alongY;
  return alongY!=None?alongY:alongX;
 }
 V offset(V root,V tip,R outline,float size,R screen,float dt){
  if(!card&&x.x==0&&y.x==0&&x.v==0&&y.v==0)return {};
  if(!card){side=None;unlock();}
  V goal{};
  if(card){
   approaching+=dt;
   if(side==None)side=choose(box,screen,size,tip);
   float pad=size*.655f+4;
   if(side==Top)goal.y=min(0.f,box.top-root.y-max(pad,outline.bottom+4));
   if(side==Bottom)goal.y=max(0.f,box.bottom-root.y+max(pad,-outline.top+4));
   if(side==Left)goal.x=min(0.f,box.left-root.x-max(pad,outline.right+4));
   if(side==Right)goal.x=max(0.f,box.right-root.x+max(pad,-outline.left+4));
  }
  float speed=card?36.f:27.f;
  x.to(goal.x,speed,1.f,min(dt,.033f));y.to(goal.y,speed,1.f,min(dt,.033f));
  if(side!=None&&(approaching>=.16f||(goal-V{x.x,y.x}).len2()<2.25f))locked=true;
  // Once parked, cancel perpendicular travel in both directions.
  // Otherwise a rapid movement toward the far edge pulls the entire
  // silhouette past the strip, followed by a second correction.
  if(locked){x={goal.x,0};y={goal.y,0};}
  V shift{x.x,y.x};
  if(side==None&&shift.len2()<.00001f){x={};y={};shift={};}
  return shift;
 }
 // This is a presentation constraint. Do not feed it back into gait,
 // grip, hit testing or the next frame's monitor geometry.
 struct Placement {
  Pet& pet;V root;R screen;
  Placement(TaskPreview& preview,Pet& m,float dt):pet(m),root(m.anchor),screen(m.screen){
   m.anchor+=preview.offset(root,m.tip,m.body.outlineBox,m.drawSize(),screen,dt);
   m.screen=preview.work(screen);
  }
  ~Placement(){pet.anchor=root;pet.screen=screen;}
 };
};
}
