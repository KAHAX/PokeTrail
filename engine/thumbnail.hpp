#pragma once
#include "pointer.hpp"
namespace trail {
inline bool keepDuringPeek(HWND layer){
 BOOL exclude=TRUE;
 return SUCCEEDED(DwmSetWindowAttribute(layer,DWMWA_EXCLUDED_FROM_PEEK,&exclude,sizeof(exclude)));
}

// Windows 11 can host the very small taskbar thumbnail strip inside a
// monitor-sized, transparent XamlExplorerHostIslandWindow. Both its outer
// and extended frame bounds cover the monitor. Test the actual hit, never
// the host rectangle or a guess based on an adjacent Explorer popup.
struct TaskPreview {
 HWND card=nullptr;
 double seen=-1,pollAt=0,lastSample=-1;
 V prior{},witness{};
 // The inward normal of the taskbar edge, in monitor coordinates.
 V inward{0,-1};
 void monitor(const RECT& screen,const RECT& work){
  auto depth=screen.bottom-work.bottom;inward={0,-1};
  if(work.top-screen.top>depth){depth=work.top-screen.top;inward={0,1};}
  if(work.left-screen.left>depth){depth=work.left-screen.left;inward={1,0};}
  if(screen.right-work.right>depth)inward={-1,0};
 }
 static bool match(const wchar_t* name,bool shell){
  return shell&&(!wcscmp(name,L"XamlExplorerHostIslandWindow")||
                 !wcscmp(name,L"TaskListThumbnailWnd")||
                 !wcscmp(name,L"Xaml_WindowedPopupClass"));
 }
 static HWND hit(V at,float scale){
  POINT p{LONG(round(at.x*scale)),LONG(round(at.y*scale))};
  HWND leaf=WindowFromPoint(p);
  if(!leaf)return nullptr;
  HWND root=GetAncestor(leaf,GA_ROOT);
  wchar_t name[96]{};
  if(!root||!GetClassNameW(root,name,96)||!match(name,true))return nullptr;
  DWORD pid=0,shell=0;
  if(!GetWindowThreadProcessId(root,&pid)||!pid)return nullptr;
  GetWindowThreadProcessId(GetShellWindow(),&shell);
  if(shell!=pid){
   HWND tray=FindWindowW(L"Shell_TrayWnd",nullptr);
   if(!tray||!GetWindowThreadProcessId(tray,&shell)||pid!=shell)return nullptr;
  }
  return root;
 }
 void observe(HWND found,double now){
  if(found){card=found;seen=now;}
  else if(now-seen>.110)card=nullptr;
 }
 float depth(V v,R r)const{
  if(inward.x!=0)return inward.x>0?v.x-r.left:r.right-v.x;
  return inward.y>0?v.y-r.top:r.bottom-v.y;
 }
 bool sample(const Pet& m,float scale,double now){
  V delta=m.tip-prior;
  if(now<pollAt&&delta.len2()<sq(6))return card!=nullptr;
  float dt=float(now-lastSample);
  prior=m.tip;lastSample=now;
  const R& box=m.body.outlineBox;
  bool drawn=width(box)>0&&height(box)>0&&m.opacity>.002f;
  V body=drawn?m.placed+middle(box):m.anchor;
  float band=min(depth(m.tip,m.screen),depth(body,m.screen));
  bool nearBar=band<460+m.drawSize();
  // The normal desktop needs only a sparse direct check. While moving
  // through the strip, use this display frame's silhouette and hotspot.
  pollAt=now+(card||nearBar?.004:.022);
  HWND found=nullptr;
  auto test=[&](V v){
   if(found||!contains(m.screen,v))return;
   if(auto w=hit(v,scale)){found=w;witness=v;}
  };
  test(m.tip);
  if(!found&&(nearBar||card)){
   test(body);
   // Keep one proven point inside this popup while crossing the gutter
   // or its rounded corners. Forget it as soon as we are clear.
   float halo=48.f+.68f*m.drawSize();
   if(card&&min((m.tip-witness).len2(),(body-witness).len2())<sq(halo))test(witness);
   if(!found&&band<88)test(m.tip+inward*90.f);
   // Look ahead by a frame, without moving the pet or its hit point.
   if(!found&&dt>0&&dt<.07f&&delta.len2()>4.f)
    test(m.tip+delta*min(.014f/dt,54.f/delta.len()));
   // Detect the first ear, wing or edge of the dot crossing the strip
   // before the centre gets there. Never move or scale the animation.
   auto rim=[&](V p,float x,float y){
    for(float a:{-1.f,1.f}){
     test(p+V{0,a*y});test(p+V{a*x,0});
     test(p+V{a*x,-y});test(p+V{a*x,y});
    }
   };
   if(!found)rim(body,(drawn?width(box)*.5f:.53f*m.drawSize())+14,
                       (drawn?height(box)*.5f:.53f*m.drawSize())+14);
   if(!found)rim(m.tip,18,18);
  }
  observe(found,now);
  return card!=nullptr;
 }
};

// Put the *current* rendered pose and pointer into one real cursor while
// over a shell preview. The shell composites the cursor after the preview,
// so the model follows the hotspot without being scaled with its contents.
// Retain physical pixels, including the real non-central hotspot. Never
// draw into a shared cursor and never use a device-independent 32 px copy.
class PreviewBitmap {
 HBITMAP color=nullptr,mask=nullptr;
 C* bits=nullptr;
 int side=0,hx=-1,hy=-1,smallFrames=0;
 bool allocate(int n){
  if(color&&mask&&side==n)return true;
  clear();
  BITMAPINFO info{};auto& b=info.bmiHeader;
  b.biSize=sizeof b;b.biWidth=n;b.biHeight=-n;b.biPlanes=1;b.biBitCount=32;
  color=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&bits),nullptr,0);
  if(!color||!bits){clear();return false;}
  vector<BYTE> binary(((n+15)/16)*2*n,0);
  mask=CreateBitmap(n,n,1,1,binary.data());
  if(!mask){clear();return false;}
  side=n;smallFrames=0;return true;
 }
 void clear(){
  if(color)DeleteObject(color);
  if(mask)DeleteObject(mask);
  color=mask=nullptr;bits=nullptr;side=0;hx=hy=-1;
 }
 static C straight(C c){
  // Direct2D stores premultiplied colour. CreateIconIndirect expects
  // straight RGB and applies alpha itself. Passing premultiplied pixels
  // straight through would darken the white outer contour twice.
  unsigned a=c>>24;
  if(!a||a==255)return c;
  auto channel=[&](unsigned v){return min(255u,((v&255u)*255u+a-1)/a);};
  return (a<<24)|(channel(c>>16)<<16)|(channel(c>>8)<<8)|channel(c);
 }
public:
 PreviewBitmap()=default;
 PreviewBitmap(const PreviewBitmap&)=delete;
 ~PreviewBitmap(){clear();}
 int size()const{return side;}
 POINT hot()const{return {hx,hy};}
 // Crop transparent margins, not the silhouette. The model and its
 // shadow, FX and pointer are already premultiplied in the same DIB.
 bool capture(const Surface& frame,int tipX,int tipY,bool& changed,int centered=0){
  changed=false;
  if(!frame.bits||tipX<0||tipY<0||tipX>=frame.w||tipY>=frame.h)return false;
  const auto data=reinterpret_cast<const C*>(frame.bits);
  int l=tipX,t=tipY,r=l,b=t;
  for(int j=0;j<frame.h;j++){
   const C* p=data+size_t(j)*frame.w;
   int a=0,z=frame.w-1;
   while(a<=z&&!(p[a]>>24))++a;
   if(a>z)continue;
   while(z>a&&!(p[z]>>24))--z;
   l=min(l,a);r=max(r,z);t=min(t,j);b=max(b,j);
  }
  if(r-l<5||b-t<5)return false;
  int n=(max(r-l+1,b-t+1)+2+31)&~31;
  if(n>1024)return false;
  if(centered){
   // A standalone contact retains exactly the system cursor dimensions
   // and hotspot, even on monitors scaled to 125% or 175%.
   n=centered;
   if(n<1||n>128||tipX-l>n/2||tipY-t>n/2||r-tipX>=n-n/2||b-tipY>=n-n/2)return false;
  }else{
   // Retain a high-water mark through turns, arm swings and fast flicks.
   // Repeated changes of cursor dimensions can restart driver composition.
   if(side<=n+64)smallFrames=0;
   if(side>=n&&(side<=n+64||++smallFrames<90))n=side;
  }
  if(!allocate(n))return false;
  int x=centered?side/2:clamp(hx<0?side/2:hx,tipX-l+1,side-2-(r-tipX));
  int y=centered?side/2:clamp(hy<0?side/2:hy,tipY-t+1,side-2-(b-tipY));
  if(hx!=x||hy!=y)changed=true;
  hx=x;hy=y;
  int ox=tipX-hx,oy=tipY-hy;
  for(int j=0;j<side;++j){
   C* row=bits+size_t(side)*j;
   int sy=oy+j;
   for(int i=0;i<side;++i){
    int sx=ox+i;
    C value=sy>=t&&sy<=b&&sx>=l&&sx<=r?straight(data[size_t(sy)*frame.w+sx]):0;
    changed|=row[i]!=value;row[i]=value;
   }
  }
  return true;
 }
 HCURSOR make()const{
  if(!color||!mask||hx<0||hy<0)return nullptr;
  ICONINFO info{FALSE,DWORD(hx),DWORD(hy),mask,color};
  return CreateIconIndirect(&info);
 }
 bool intact(HCURSOR cursor)const{
  ICONINFO info{};
  if(!cursor||!GetIconInfo(cursor,&info))return false;
  BITMAP bm{};
  bool ok=!info.fIcon&&info.xHotspot==DWORD(hx)&&info.yHotspot==DWORD(hy)&&
          GetObjectW(info.hbmColor,sizeof bm,&bm)&&bm.bmWidth==side&&bm.bmHeight==side;
  if(info.hbmColor)DeleteObject(info.hbmColor);
  if(info.hbmMask)DeleteObject(info.hbmMask);
  return ok;
 }
};
struct PreviewCursor {
 PreviewBitmap image;
 int active=-1;
 bool failed=false,settled=false,paired=false;
 double last=-1,verifyAt=-1;
 void reset(){active=-1;last=verifyAt=-1;failed=settled=paired=false;}
 bool compose(PointerLease& lease,const Surface& frame,int x,int y,int role,double now,int centered=0,bool pair=false){
  if(!lease.inUse()||failed||role<0||role>=cursorRoles)return false;
  // Desktop already paces the render to the active monitor. A second
  // 60 Hz clock makes the pet judder on a 120/144/165/240 Hz display.
  // Coalesce only duplicate reports within the same display frame.
  pair=pair&&!centered&&role<2;
  if(active==role&&paired==pair&&now-last<.002)return true;
  last=now;
  int prior=image.size();
  bool changed=false;
  if(image.capture(frame,x,y,changed,centered)){
   bool retained=paired==pair&&(active==role||(pair&&active>=0&&active<2));
   bool check=!retained||prior!=image.size()||now>=verifyAt;
   bool same=!changed&&retained;
   if((same||lease.publishPreview(image.make(),role,pair))&&
      (!check||(image.intact(systemShape(role))&&(!pair||image.intact(systemShape(role^1)))))){
    if(check)verifyAt=now+.32;
    paired=pair;active=role;return true;
   }
  }
  // Do not hide the regular layer if the driver rejected or resized
  // the cursor. Restore the full-size contact and stop retrying until exit.
  active=-1;paired=false;failed=true;
  if(!lease.finishPreview())lease.release();
  return false;
 }
};
}
