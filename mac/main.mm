#import "draw.h"
#include "cursor_guard.h"
#include "element_cursor.h"
using namespace trail;
using namespace pt;

#ifndef PT_CROSS
enum SpecialCursor {
 SpecialOpenHand=8,SpecialClosedHand,SpecialCrosshair,SpecialForbidden,
 SpecialZoomIn,SpecialZoomOut,SpecialCopy,SpecialDragLink,SpecialContext,
 SpecialDisappearing,SpecialVerticalText,SpecialEnd
};
// Prefer semantic text/link information when the native image is unknown
// or a standard cursor. Preserve application-specific special shapes.
static int resolveCursor(int classified,int semantic,bool hasNative) {
 if(semantic && classified<SpecialOpenHand)return semantic;
 if(classified<0)return hasNative ? SpecialEnd : 0;
 return classified;
}
static NSCursor *specialCursor(int type) {
 switch(type) {
 case SpecialOpenHand:return [NSCursor openHandCursor];
 case SpecialClosedHand:return [NSCursor closedHandCursor];
 case SpecialCrosshair:return [NSCursor crosshairCursor];
 case SpecialForbidden:return [NSCursor operationNotAllowedCursor];
 case SpecialCopy:return [NSCursor dragCopyCursor];
 case SpecialDragLink:return [NSCursor dragLinkCursor];
 case SpecialContext:return [NSCursor contextualMenuCursor];
 case SpecialDisappearing:return [NSCursor disappearingItemCursor];
 case SpecialVerticalText:return [NSCursor IBeamCursorForVerticalLayout];
 case SpecialZoomIn:if(@available(macOS 15.0,*))return [NSCursor zoomInCursor];break;
 case SpecialZoomOut:if(@available(macOS 15.0,*))return [NSCursor zoomOutCursor];break;
 }
 return nil;
}
// Preserve the hotspot and silhouette. Use the partner's accent
// for the fill and black for the outline of monochrome cursor images.
static CGImageRef tintedCursor(NSCursor *cursor,C color,CGSize *size,NSPoint *hot) {
 if(!cursor)return nullptr;
 NSImage *image=[cursor image];NSSize logical=[image size];
 if(logical.width<1||logical.height<1||logical.width>128||logical.height>128)return nullptr;
 NSRect rect=NSMakeRect(0,0,logical.width,logical.height);
 CGImageRef source=[image CGImageForProposedRect:&rect context:nil hints:nil];
 if(!source)return nullptr;
 int w=int(ceil(logical.width*2)),h=int(ceil(logical.height*2));
 CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
 if(!space)return nullptr;
 CGContextRef ctx=CGBitmapContextCreate(nullptr,w,h,8,w*4,space,
   kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
 CGColorSpaceRelease(space);
 if(!ctx)return nullptr;
 CGContextDrawImage(ctx,CGRectMake(0,0,w,h),source);
 auto data=(unsigned char*)CGBitmapContextGetData(ctx);
 if(!data){CGContextRelease(ctx);return nullptr;}
 for(size_t i=0;i<size_t(w)*h*4;i+=4) {
  unsigned a=data[i+3];if(!a)continue;
  // Preserve colored details in application-provided custom cursors.
  int low=min(int(data[i]),min(int(data[i+1]),int(data[i+2])));
  int high=max(int(data[i]),max(int(data[i+1]),int(data[i+2])));
  if(high-low>int(a*.18))continue;
  double light=(.2126*data[i]+.7152*data[i+1]+.0722*data[i+2])/a;
  light=clamp(light,0.,1.);
  for(int j=0;j<3;j++) {
   int accent=(color>>(16-8*j))&255;
   double value=accent*light;
   data[i+j]=(unsigned char)clamp(int(round(value*a/255.)),0,int(a));
  }
 }
 CGImageRef result=CGBitmapContextCreateImage(ctx);
 CGContextRelease(ctx);
 *size=CGSizeMake(logical.width,logical.height);*hot=[cursor hotSpot];
 return result;
}
#endif

@interface TrailView:NSView {
@public
 LiveScene live;
 double tx,ty;
#ifndef PT_CROSS
 CGImageRef glyphImage;
 CGSize glyphSize;
 NSPoint glyphHot;
 V glyphPoint;
 int glyphType,glyphTheme;
 NSData *glyphSignature;
 NSPoint glyphSignatureHot;
 float glyphAmount;
#endif
}
#ifndef PT_CROSS
-(void)glyph:(int)type native:(NSCursor*)native signature:(NSData*)signature theme:(int)theme point:(V)p dt:(float)dt;
#endif
@end
@implementation TrailView
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return NO;}
-(void)drawRect:(NSRect)dirty{
 auto ctx=[[NSGraphicsContext currentContext] CGContext];
 CGContextClearRect(ctx,[self bounds]);
 render(ctx,live.canvas,tx,ty);
#ifndef PT_CROSS
 if(glyphImage && glyphAmount>.001f) {
  CGContextSaveGState(ctx);
  CGContextTranslateCTM(ctx,tx,ty);
  CGContextTranslateCTM(ctx,glyphPoint.x,glyphPoint.y);
  float scale=.35f+.65f*glyphAmount;
  CGContextScaleCTM(ctx,scale,scale);
  CGContextSetAlpha(ctx,glyphAmount);
  // NSCursor hotspots use a top-left origin. Flip the CG image into
  // the view's flipped coordinate system.
  CGContextTranslateCTM(ctx,-glyphHot.x,glyphSize.height-glyphHot.y);
  CGContextScaleCTM(ctx,1,-1);
  CGContextDrawImage(ctx,CGRectMake(0,0,glyphSize.width,glyphSize.height),glyphImage);
  CGContextRestoreGState(ctx);
 }
#endif
}
#ifndef PT_CROSS
-(void)glyph:(int)type native:(NSCursor*)native signature:(NSData*)signature theme:(int)theme point:(V)p dt:(float)dt {
 bool want=type>=SpecialOpenHand && type<=SpecialEnd && native && signature;
 NSPoint hot=native ? [native hotSpot] : NSZeroPoint;
 bool changed=![glyphSignature isEqualToData:signature] ||
              abs(glyphSignatureHot.x-hot.x)>.1 || abs(glyphSignatureHot.y-hot.y)>.1;
 if(want && (changed || theme!=glyphTheme || !glyphImage)) {
  if(glyphImage)CGImageRelease(glyphImage);
  // Use the actual cursor supplied by the active application, including
  // custom shapes that do not appear in the system cursor catalogue.
  glyphImage=tintedCursor(native,themes[theme].accent,&glyphSize,&glyphHot);
  glyphType=type;glyphTheme=theme;glyphSignature=signature;glyphSignatureHot=hot;
 }
 glyphPoint=p;
 glyphAmount=clamp(glyphAmount+(want?1.f:-1.f)*dt*7.f,0.f,1.f);
 if(!want && type!=0)glyphAmount=0;
}
-(void)dealloc {if(glyphImage)CGImageRelease(glyphImage);}
#endif
@end

@interface Cover:NSView {
@public
 Showcase demo;
 int speciesID;
 double last;
 BOOL tapped;
 int spin;
}
@end
@implementation Cover
-(BOOL)isFlipped{return YES;}
-(void)mouseDown:(NSEvent*)event{tapped=YES;}
-(void)scrollWheel:(NSEvent*)event{
 double d=[event scrollingDeltaY];if(!d)d=[event scrollingDeltaX];
 if(abs(d)>.01)spin=d>0?4:8;
}
-(void)drawRect:(NSRect)dirty{
 if(!valid(speciesID)||!model(speciesID).nb)return;
 NSRect frame=[self bounds];
 auto ctx=[[NSGraphicsContext currentContext] CGContext];
 C c=themes[speciesID].paper;
 CGContextSetRGBFillColor(ctx,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.,1);
 CGContextFillRect(ctx,frame);
 auto p=[self convertPoint:[[self window] mouseLocationOutsideOfEventStream] fromView:nil];
 double d=[[self window]backingScaleFactor];
 double t=now();float dt=last?float(t-last):.01f;last=t;
 BOOL near=p.x>=0&&p.y>=0&&p.x<frame.size.width&&p.y<frame.size.height;
 float x=near?float((p.x-252)/258.):0,y=near?float((p.y-90)/117.):0;
 demo.show(speciesID,float(136*d),dt,x,y,spin|(tapped?1:0)|((near&&([NSEvent pressedMouseButtons]&1))?2:0));tapped=NO;spin=0;
 CGContextSetRGBFillColor(ctx,.11,.08,.03,.10);
 double origin=speciesID==Pika?252:278;
 CGContextFillEllipseInRect(ctx,CGRectMake(origin-57,151,114,13));
 render(ctx,demo.canvas,origin,89,1/d);
}
@end

// Only public cursor images are compared. No windows or screen contents
// are sampled. Unknown shapes fall back to a dot.
// Cursor TIFF encodings can differ between AppKit and WindowServer even
// when the rendered image is the same. Compare a small premultiplied image
// as a fallback to byte equality.
static constexpr int CursorPixels=32*32*4;
#ifndef PT_CROSS
static bool cursorPixels(NSImage *image,unsigned char *pixels) {
 if(!image)return false;
 memset(pixels,0,CursorPixels);
 CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
 if(!space)return false;
 CGContextRef ctx=CGBitmapContextCreate(pixels,32,32,8,32*4,space,
    kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
 CGColorSpaceRelease(space);
 if(!ctx)return false;
 NSRect rect=NSMakeRect(0,0,32,32);
 CGImageRef cg=[image CGImageForProposedRect:&rect context:nil hints:nil];
 if(cg)CGContextDrawImage(ctx,CGRectMake(0,0,32,32),cg);
 CGContextRelease(ctx);
 return cg!=nullptr;
}
#else
static bool cursorPixels(NSImage*,unsigned char*) {return false;}
#endif
@interface PinSampler:NSObject {
 NSData* signatures[64];
 unsigned char pictures[64][CursorPixels];
 bool hasPicture[64];
 NSPoint hotspots[64];
 int kind[64],used;
 NSData* previous;
 NSPoint previousSpot;
 int form;
}
-(int)sample;
-(int)classify:(NSCursor*)cursor;
-(NSData*)signature;
@end
@implementation PinSampler
-(instancetype)init{
 self=[super init];
 if(self){
  NSCursor* cursors[]={[NSCursor arrowCursor],[NSCursor IBeamCursor],[NSCursor resizeLeftRightCursor],
                       [NSCursor resizeUpDownCursor],[NSCursor pointingHandCursor],[NSCursor openHandCursor],[NSCursor closedHandCursor]};
  auto add=[&](NSCursor* cursor,int shape){
   if(!cursor||used>=64)return;
   signatures[used]=[[cursor image] TIFFRepresentation];
   hasPicture[used]=cursorPixels([cursor image],pictures[used]);
   hotspots[used]=[cursor hotSpot];kind[used++]=shape;
  };
  constexpr int shapes[]={0,1,2,3,7,
#ifndef PT_CROSS
   SpecialOpenHand,SpecialClosedHand
#else
   6,6
#endif
  };
  for(int i=0;i<7;i++)add(cursors[i],shapes[i]);
#ifndef PT_CROSS
  for(int k=SpecialOpenHand;k<SpecialEnd;k++)add(specialCursor(k),k);
#endif
#if defined(PT_CROSS) || __MAC_OS_X_VERSION_MAX_ALLOWED >= 150000
  if([NSCursor respondsToSelector:@selector(frameResizeCursorFromPosition:inDirections:)]){
   constexpr int position[]={1,2,4,8,3,9,6,12},ids[]={3,2,3,2,4,5,5,4};
   for(int j=0;j<int(sizeof(position)/sizeof(position[0]));j++)for(int z=1;z<=3;z++){
#ifdef PT_CROSS
    add([NSCursor frameResizeCursorFromPosition:position[j] inDirections:z],ids[j]);
#else
    if(@available(macOS 15.0,*))add([NSCursor frameResizeCursorFromPosition:(NSCursorFrameResizePosition)position[j] inDirections:(NSCursorFrameResizeDirections)z],ids[j]);
#endif
   }
  }
#endif
 }
 return self;
}
-(int)sample{
 if(![NSCursor respondsToSelector:@selector(currentSystemCursor)])return -1;
 return [self classify:[NSCursor currentSystemCursor]];
}
-(NSData*)signature{return previous;}
-(int)classify:(NSCursor*)c{
 if(!c)return -1;
 NSPoint spot=[c hotSpot];NSData* bytes=[[c image] TIFFRepresentation];
 if(!bytes)return -1;
 if([previous isEqualToData:bytes] && abs(previousSpot.x-spot.x)<.6 && abs(previousSpot.y-spot.y)<.6)return form;
 previous=bytes;previousSpot=spot;
 form=-1;
 for(int i=0;i<used;i++){
  if(abs(hotspots[i].x-spot.x)<.6&&abs(hotspots[i].y-spot.y)<.6&&[signatures[i] isEqualToData:bytes]){
   form=kind[i];break;
  }
 }
 if(form<0) {
  unsigned char pixels[CursorPixels];
  if(cursorPixels([c image],pixels)) {
   // Arrow images may be scaled or encoded differently by WindowServer.
   // Compare normalized geometry and hotspot before treating them as custom.
   NSSize actualSize=[[c image] size],arrowSize=[[NSCursor arrowCursor].image size];
   NSPoint arrowHot=[[NSCursor arrowCursor] hotSpot];
   if(used && hasPicture[0] && actualSize.width>0 && actualSize.height>0 &&
      arrowSize.width>0 && arrowSize.height>0) {
    double aspect=actualSize.width/actualSize.height,expected=arrowSize.width/arrowSize.height;
    double spotError=abs(spot.x/actualSize.width-arrowHot.x/arrowSize.width)+
                     abs(spot.y/actualSize.height-arrowHot.y/arrowSize.height);
    double delta=0;
    for(int j=0;j<CursorPixels;j++)delta+=abs(int(pixels[j])-int(pictures[0][j]));
    delta/=CursorPixels;
    if(abs(aspect-expected)<.16 && spotError<.22 && delta<20) return form=0;
   }
   double best=1e9,second=1e9;int matched=0;
   for(int i=1;i<used;i++) {
    if(!hasPicture[i] || abs(hotspots[i].x-spot.x)>1.5 || abs(hotspots[i].y-spot.y)>1.5)continue;
    double delta=0;
    for(int j=0;j<CursorPixels;j++)delta+=abs(int(pixels[j])-int(pictures[i][j]));
    delta/=CursorPixels;
    if(delta<best) {if(kind[i]!=matched)second=best;best=delta;matched=kind[i];}
    else if(kind[i]!=matched && delta<second)second=delta;
   }
   if(best<12 && (second-best>3 || best<2))form=matched;
  }
 }
 return form;
}
@end

@interface TrailApp:NSObject<NSApplicationDelegate,NSWindowDelegate> {
 NSWindow *layer,*panel;
 TrailView* overlay;
 Cover* portraitView;
 NSTextField *sizeText,*speedText,*detail;
 NSButton *pets[6],*checks[5],*use;
 NSMenuItem *names[6],*enableItem,*loginItem;
 NSStatusItem* status;
 PinSampler* sampler;
 NSCursor *nativeCursor;
 NSData *nativeSignature;
 NSTimer* timer;
 id globalEvents,localEvents;
 Settings prefs;
 cursor_guard::Client cursor;
 BOOL cursorFailed,accessibilityReady;
 BOOL running,hidden,shown,closing;
 int asleep,buttons,sampleValue,refresh;
 double lastTick,lastPose,lastPin,lastMove,lastButton,interval;
 double cursorVisibleSince,nextCursorRetry,cursorRetryDelay;
 float dpi;
 V lastPoint;
 double lastScreen;
 R monitor;
}
-(void)refill;
-(void)updatePointer;
-(void)schedule:(int)fps;
-(void)tick:(NSTimer*)timer;
-(void)begin;
-(void)end;
-(void)show:(id)sender;
-(void)react:(NSEvent*)event;
@end

static NSMenuItem* menuRow(NSMenu* menu,NSString* title,id host,SEL action,NSInteger tag=0){
 auto item=[[NSMenuItem alloc]initWithTitle:title action:action keyEquivalent:@""];
 [item setTarget:host];[item setTag:tag];[menu addItem:item];return item;
}
static NSTextField* caption(NSView* base,NSString* s,NSRect r,double pt,bool major=false){
 auto text=[NSTextField labelWithString:s];[text setFrame:r];[text setFont:[NSFont systemFontOfSize:pt weight:major?NSFontWeightSemibold:0.]];
 [base addSubview:text];return text;
}
@implementation TrailApp
-(void)prepareMenu{
 status=[[NSStatusBar systemStatusBar]statusItemWithLength:NSVariableStatusItemLength];
 NSImage* symbol=[NSImage imageWithSystemSymbolName:@"pawprint.fill" accessibilityDescription:@"PokéTrail"];
 if(symbol)[[status button]setImage:symbol];else [[status button]setTitle:@"PT"];
 [[status button]setToolTip:@"PokéTrail · 桌面伙伴"];
 NSMenu* menu=[[NSMenu alloc]initWithTitle:@"PokéTrail"];
 menuRow(menu,@"打开伙伴面板",self,@selector(show:));
 enableItem=menuRow(menu,@"启用桌面指针",self,@selector(toggle:));
 [menu addItem:[NSMenuItem separatorItem]];
 for(int i=0;i<Count;i++){
  names[i]=menuRow(menu,species(i),self,@selector(choose:),i);[names[i]setImage:portrait(i,24)];
 }
 [menu addItem:[NSMenuItem separatorItem]];
 loginItem=menuRow(menu,@"登录时自动启用",self,@selector(login:));
 menuRow(menu,@"打开系统登录项…",self,@selector(openLogin:));
 menuRow(menu,@"退出并还原指针",self,@selector(quit:));
 [status setMenu:menu];
}
-(void)preparePanel{
 panel=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,596,492)
  styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
  backing:NSBackingStoreBuffered defer:NO];
 [panel setReleasedWhenClosed:NO];[panel setTitle:@"PokéTrail  2.0   ·   宝可梦 3D 指针"];[panel setDelegate:self];[panel center];
 auto base=[panel contentView];
 portraitView=[[Cover alloc]initWithFrame:NSMakeRect(20,289,556,184)];[base addSubview:portraitView];
 for(int i=0;i<Count;i++){
  auto b=[[NSButton alloc]initWithFrame:NSMakeRect(18+i*94,193,89,84)];
  [b setBezelStyle:NSBezelStyleRegularSquare];[b setButtonType:NSButtonTypePushOnPushOff];
  [b setImage:portrait(i,49)];[b setImagePosition:NSImageAbove];
  [b setTag:i];[b setTitle:species(i)];[b setTarget:self];[b setAction:@selector(choose:)];
  [b setFont:[NSFont systemFontOfSize:13.]];[base addSubview:b];pets[i]=b;
 }
 sizeText=caption(base,@"伙伴大小",NSMakeRect(22,160,260,21),13,true);
 speedText=caption(base,@"跟随速度",NSMakeRect(310,160,260,21),13,true);
 for(int j=0;j<2;j++){
  auto slider=[NSSlider sliderWithValue:j?prefs.power:prefs.size minValue:j?0:Smallest maxValue:j?100:Biggest
                         target:self action:@selector(adjust:)];
  [slider setFrame:NSMakeRect(18+j*288,131,270,23)];[slider setTag:j];[slider setContinuous:YES];
  [base addSubview:slider];
 }
 NSString* labels[]={@"白色描边",@"互动特效",@"自动打盹",@"保留系统指针",@"登录时自动启用"};
 int X[]={19,120,221,318,442};
 for(int j=0;j<5;j++){
  auto b=[NSButton checkboxWithTitle:labels[j] target:self action:j==4?@selector(login:):@selector(configure:)];
  [b setFrame:NSMakeRect(X[j],87,j<3?96:124,27)];[b setTag:j];[b setFont:[NSFont systemFontOfSize:12.5]];
  [base addSubview:b];checks[j]=b;
 }
 detail=caption(base,@"",NSMakeRect(22,26,365,36),12);
 [detail setTextColor:[NSColor secondaryLabelColor]];
 use=[NSButton buttonWithTitle:@"启用桌面指针" target:self action:@selector(toggle:)];
 [use setFrame:NSMakeRect(406,21,174,38)];[use setKeyEquivalent:@"\r"];[base addSubview:use];
}
-(void)prepareLayer{
 layer=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,388,388) styleMask:NSWindowStyleMaskBorderless
                                   backing:NSBackingStoreBuffered defer:NO];
 [layer setReleasedWhenClosed:NO];[layer setHasShadow:NO];[layer setOpaque:NO];
 [layer setBackgroundColor:[NSColor clearColor]];[layer setIgnoresMouseEvents:YES];[layer setHidesOnDeactivate:NO];
 [layer setLevel:CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey)+1];
 [layer setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorStationary|
     NSWindowCollectionBehaviorIgnoresCycle|NSWindowCollectionBehaviorFullScreenAuxiliary];
 overlay=[[TrailView alloc]initWithFrame:NSMakeRect(0,0,388,388)];[layer setContentView:overlay];
 overlay->live.pet.dblTime=clamp(float([NSEvent doubleClickInterval]),.2f,.81f);
 sampler=[PinSampler new];
}
-(void)save{
 auto d=[NSUserDefaults standardUserDefaults];
 [d setInteger:prefs.theme forKey:@"species"];[d setInteger:prefs.size forKey:@"size"];[d setInteger:prefs.power forKey:@"power"];
 [d setBool:prefs.keep forKey:@"keep"];[d setBool:!prefs.outline forKey:@"noBorder"];
 [d setBool:!prefs.effects forKey:@"simple"];[d setBool:!prefs.nap forKey:@"awake"];
}
-(void)refill{
 int i=prefs.theme;
 for(int j=0;j<Count;j++){
  [pets[j]setState:i==j?NSControlStateValueOn:NSControlStateValueOff];
  [names[j]setState:i==j?NSControlStateValueOn:NSControlStateValueOff];
 }
 [sizeText setStringValue:[NSString stringWithFormat:@"伙伴大小   %d pt",prefs.size]];
 [speedText setStringValue:[NSString stringWithFormat:@"跟随速度   %d%%",prefs.power]];
 auto service=[SMAppService mainAppService];
 bool autoOn=[service status]==SMAppServiceStatusEnabled;
 bool values[]={prefs.outline,prefs.effects,prefs.nap,prefs.keep,autoOn};
 for(int j=0;j<5;j++)[checks[j]setState:values[j]?NSControlStateValueOn:NSControlStateValueOff];
 [loginItem setState:autoOn?NSControlStateValueOn:NSControlStateValueOff];
 NSString* label=running?@"暂停桌面指针":@"启用桌面指针";
 [use setTitle:label];[enableItem setTitle:label];
 NSString* note=!running?@"点击启用后，伙伴会跟随鼠标。":prefs.keep?@"正在跟随系统指针":!hidden?@"后台光标控制不可用，已保留系统指针。":@"桌面已启用。关闭窗口后可从菜单栏管理。";
 if(running && hidden && !accessibilityReady)note=@"允许辅助功能后，可识别输入框和链接。";
 if([service status]==SMAppServiceStatusRequiresApproval)note=@"请前往系统设置，允许 PokéTrail 在登录时打开。";
 [detail setStringValue:note];portraitView->speciesID=i;
}
-(void)choose:(id)sender{
 int next=int([sender tag]);if(!valid(next))return;
 if(!pt::load(next)){notify(@"无法读取伙伴",@"请保留完整的 PokeTrail.app，重新解压后再试。");[self refill];return;}
 prefs.theme=next;portraitView->tapped=YES;
 [self save];[self refill];lastMove=now();
}
-(void)adjust:(NSSlider*)sender{
 int n=int(round([sender doubleValue]));
 if([sender tag])prefs.power=clamp(n,0,100);else prefs.size=clamp(n,Smallest,Biggest);
 [self save];[self refill];lastMove=now();
}
-(void)configure:(NSButton*)sender{
 bool on=[sender state]==NSControlStateValueOn;
 switch([sender tag]){
 case 0:prefs.outline=on;break;
 case 1:prefs.effects=on;break;
 case 2:prefs.nap=on;break;
 case 3:prefs.keep=on;cursorFailed=NO;nextCursorRetry=0;cursorRetryDelay=0;[self updatePointer];break;
 }
 [self save];[self refill];lastMove=now();
}
-(void)openLogin:(id)sender{[SMAppService openSystemSettingsLoginItems];}
-(void)login:(id)sender{
 auto service=[SMAppService mainAppService];NSError* error=nil;
 if([service status]==SMAppServiceStatusEnabled){
  if(![service unregisterAndReturnError:&error])[self openLogin:sender];
 }else if([service status]==SMAppServiceStatusRequiresApproval)[self openLogin:sender];
 else{
  [self save];
  BOOL registered=[service registerAndReturnError:&error];
  if(!registered||[service status]!=SMAppServiceStatusEnabled){
   notify(@"确认登录项",@"请在“系统设置 › 通用 › 登录项”中查看 PokéTrail。如果列表里没有它，请用“＋”添加“应用程序”中的 PokeTrail.app。");
   [self openLogin:sender];
  }
 }
 [self refill];
}
-(void)show:(id)sender{
 [[NSApplication sharedApplication]activateIgnoringOtherApps:YES];
 if([panel isMiniaturized])[panel deminiaturize:nil];
 [self refill];[panel makeKeyAndOrderFront:nil];[self schedule:60];
}
-(void)windowDidBecomeKey:(NSNotification*)note{[self refill];}
-(BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)visible{
 [self show:nil];return NO;
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return NO;}
-(void)toggle:(id)sender{
 if(running)[self end];else [self begin];
 [[NSUserDefaults standardUserDefaults]setBool:running forKey:@"enabled"];
 [self save];[self refill];
}
-(void)quit:(id)sender{[[NSApplication sharedApplication]terminate:nil];}
-(void)releasePointer{
 cursor.stop();hidden=NO;cursorVisibleSince=0;
}
-(void)updatePointer{
 if(!running||prefs.keep||asleep||!shown){[self releasePointer];return;}
 double t=now();
 if(!hidden && t>=nextCursorRetry){
  hidden=cursor.start();cursorFailed=!hidden;
  if(!hidden) {
   cursorRetryDelay=cursorRetryDelay?min(8.,cursorRetryDelay*2):1.;
   nextCursorRetry=t+cursorRetryDelay;
  }
  if(hidden) {
   element_cursor::inspector().requestOnce();
   accessibilityReady=element_cursor::inspector().available();
  }
 }
}
-(void)applicationDidBecomeActive:(NSNotification*)n{
 if(!overlay)return;
 if(hidden)cursor.refresh();
 [self updatePointer];[self refill];
}
-(void)cursorTransition:(NSNotification*)n{
 if(running && hidden && !prefs.keep && !asleep)cursor.refresh();
}
-(void)react:(NSEvent*)event{
 if(!running||asleep||closing)return;
 int kind=-1;float amount=0;
 switch([event type]){
 case NSEventTypeLeftMouseDown:kind=0;break;
 case NSEventTypeLeftMouseUp:kind=1;break;
 case NSEventTypeRightMouseDown:kind=2;break;
 case NSEventTypeRightMouseUp:kind=3;break;
 case NSEventTypeOtherMouseDown:if([event buttonNumber]==2)kind=4;break;
 case NSEventTypeOtherMouseUp:if([event buttonNumber]==2)kind=5;break;
 case NSEventTypeScrollWheel:{
  double dy=[event scrollingDeltaY],dx=[event scrollingDeltaX];
  double step=abs(dy)>=abs(dx)?dy:dx;
  if(abs(step)<.01)return;
  kind=6;amount=clamp(float(step/([event hasPreciseScrollingDeltas]?34.:1.)),-4.f,4.f);break;
 }
 }
 if(kind<0)return;
 lastMove=now();
 V p=pointer();
 if(kind<6){
  int flag=1<<(kind/2);bool on=!(kind&1);lastButton=lastMove;
  if(on==bool(buttons&flag))return;
  if(on)buttons|=flag;else buttons&=~flag;
 }
 overlay->live.input(kind,amount,p.x,p.y);
}
-(void)begin{
 if(running||closing)return;
 V p=pointer();overlay->live.reset(prefs.theme,p.x,p.y,float(prefs.size));
 buttons=0;sampleValue=0;lastTick=0;lastMove=lastButton=now();running=YES;cursorFailed=NO;nextCursorRetry=0;cursorRetryDelay=0;
 NSEventMask mask=(1UL<<NSEventTypeLeftMouseDown)|(1UL<<NSEventTypeLeftMouseUp)|
 (1UL<<NSEventTypeRightMouseDown)|(1UL<<NSEventTypeRightMouseUp)|(1UL<<NSEventTypeOtherMouseDown)|
 (1UL<<NSEventTypeOtherMouseUp)|(1UL<<NSEventTypeScrollWheel);
 __weak TrailApp* app=self;
 globalEvents=[NSEvent addGlobalMonitorForEventsMatchingMask:mask handler:^(NSEvent* event){[app react:event];}];
 localEvents=[NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent*(NSEvent* event){[app react:event];return event;}];
 [self schedule:60];[self tick:nil];[self refill];
}
-(void)hideLayer{
 [self releasePointer];[layer orderOut:nil];shown=NO;lastTick=0;
}
-(void)end{
 running=NO;
 if(localEvents){[NSEvent removeMonitor:localEvents];localEvents=nil;}
 if(globalEvents){[NSEvent removeMonitor:globalEvents];globalEvents=nil;}
 [self hideLayer];
}
-(void)doze:(NSNotification*)n{asleep|=1;[self hideLayer];}
-(void)wake:(NSNotification*)n{asleep&=~1;lastMove=now();[self schedule:60];}
-(void)suspendUser:(NSNotification*)n{asleep|=2;[self hideLayer];}
-(void)resumeUser:(NSNotification*)n{asleep&=~2;lastMove=now();[self schedule:60];}
-(void)blank:(NSNotification*)n{asleep|=4;[self hideLayer];}
-(void)unblank:(NSNotification*)n{asleep&=~4;lastMove=now();[self schedule:60];}
-(void)schedule:(int)fps{
 if(closing)return;
 double next=1./fps;
 if(timer&&abs(interval-next)<.00001)return;
 interval=next;[timer invalidate];
 timer=[NSTimer timerWithTimeInterval:interval target:self selector:@selector(tick:) userInfo:nil repeats:YES];
 [timer setTolerance:interval*.035];
 [[NSRunLoop mainRunLoop]addTimer:timer forMode:NSRunLoopCommonModes];
}
-(void)tick:(NSTimer*)sender{
 @autoreleasepool {
  if(closing)return;
  if(asleep){[self schedule:2];return;}
  double t=now();
  bool visible=[panel isVisible]&&![panel isMiniaturized];
  if(visible&&t-lastPose>=.031){
   lastPose=t;[portraitView setNeedsDisplay:YES];
  }
  if(!running){[self schedule:visible?30:3];return;}
  V p=pointer();
  bool moved=(p-lastPoint).len2()>.00001f;
  if(moved)lastMove=t;
  if(!lastTick||!contains(monitor,p)||t-lastScreen>.66){
   lastScreen=t;
   monitor=screenFor(p,dpi,refresh);
  }
  if(width(monitor)<1||height(monitor)<1){[self hideLayer];return;}
  auto& world=overlay->live;
  float dt=lastTick?float(t-lastTick):.01f;
  if(!lastTick||dt>.35f){
   world.reset(prefs.theme,p.x,p.y,float(prefs.size));buttons=0;dt=.01f;
  }
  int mask=int([NSEvent pressedMouseButtons])&7;
  if(mask!=buttons&&t-lastButton>.028){
   for(int n=0;n<3;n++)if((mask^buttons)&(1<<n))world.input(n*2+!(mask&(1<<n)),0,p.x,p.y);
   buttons=mask;lastMove=t;
  }
  if(t-lastPin>(moved?.035:.18)){
   int classified=0;
   if(prefs.keep) {nativeCursor=nil;nativeSignature=nil;}
   else {
    nativeCursor=[NSCursor respondsToSelector:@selector(currentSystemCursor)] ? [NSCursor currentSystemCursor] : nil;
    classified=[sampler classify:nativeCursor];
    nativeSignature=[sampler signature];
   }
   int semantic=0;
#ifndef PT_CROSS
   sampleValue=resolveCursor(classified,0,nativeCursor!=nil);
#else
   sampleValue=max(0,classified);
#endif
   if(hidden && !prefs.keep) {
#ifndef PT_CROSS
    // NSEvent uses a bottom-left origin. Accessibility uses top-left
    // coordinates relative to the primary display.
    float screenHeight=float(CGDisplayBounds(CGMainDisplayID()).size.height);
    bool ready=element_cursor::inspector().available();
    if(ready!=bool(accessibilityReady)){accessibilityReady=ready;[self refill];}
    semantic=element_cursor::inspector().sample(p.x,screenHeight+p.y);
    sampleValue=resolveCursor(classified,semantic,nativeCursor!=nil);
#endif
   }
   lastPin=t;
   // AppKit can briefly show its cursor on clicks and focus changes.
   // Require sustained visibility before restarting the background guard.
   if(hidden) {
    bool alive=cursor.alive();
    bool visible=CGCursorIsVisible();
    if(visible && !cursorVisibleSince)cursorVisibleSince=t;
    if(!visible) {
     cursorVisibleSince=0;
     if(!cursorRetryDelay)cursorRetryDelay=1.;
    }
    if(!alive || (visible && t-cursorVisibleSince>2.0)) {
     [self releasePointer];cursorFailed=YES;
     cursorRetryDelay=cursorRetryDelay?min(8.,cursorRetryDelay*1.5):1.;
     nextCursorRetry=t+cursorRetryDelay;
     [self refill];
    }
   }
   if(!hidden && !prefs.keep && shown) {
    [self updatePointer];
    if(hidden)[self refill];
   }
  }
  int options=(prefs.outline?1:0)|(prefs.effects?2:0)|(prefs.nap?4:0)|((prefs.keep||!hidden)?8:0)|(sampleValue==7?16:0)|32;
  world.pet.cfg.theme=prefs.theme;
#ifndef PT_CROSS
  [overlay glyph:(!hidden || prefs.keep)?-1:sampleValue
          native:nativeCursor signature:nativeSignature theme:prefs.theme point:p dt:dt];
  bool external=hidden && !prefs.keep && (sampleValue>=8 || (sampleValue==0 && overlay->glyphAmount>.001f)) && overlay->glyphImage;
  world.frame(p,dt,monitor,options,sampleValue>=7?0:sampleValue,float(prefs.size),float(prefs.power),dpi,external,true);
  if(external && overlay->glyphAmount<1)
   contact(world.canvas,p,3.87f,themes[prefs.theme].accent,1-overlay->glyphAmount);
#else
  world.frame(p,dt,monitor,options,sampleValue==7?0:sampleValue,float(prefs.size),float(prefs.power),dpi);
#endif
  int span=int(ceil(max(float(prefs.size),world.pet.currentSize)*5.8f/2))*2+124;
  double x=floor(p.x)-span*.5,y=floor(-p.y)-span*.5;
  overlay->tx=-x;overlay->ty=y+span;
  auto prior=[layer frame];
  if(prior.size.width!=span)[layer setFrame:NSMakeRect(x,y,span,span) display:NO];
  else if(prior.origin.x!=x||prior.origin.y!=y)[layer setFrameOrigin:NSPoint{x,y}];
  [overlay setNeedsDisplay:YES];[overlay displayIfNeeded];
  if(!shown){
   [layer orderFrontRegardless];shown=[layer isVisible];
   if(shown){cursorFailed=NO;[self updatePointer];[self refill];}
  }
  bool busy=t-lastMove<.94||buttons||world.pet.wheel.active()||world.pet.dizzy.active()||
    world.pet.path.movingHome||world.pet.letter.changing()||world.pet.activeDetail();
  [self schedule:busy?refresh:visible?60:40];lastTick=t;lastPoint=p;
 }
}
-(void)applicationDidFinishLaunching:(NSNotification*)notification{
 auto d=[NSUserDefaults standardUserDefaults];
 prefs.theme=clamp(int([d integerForKey:@"species"]),0,5);
 if([d objectForKey:@"size"])prefs.size=clamp(int([d integerForKey:@"size"]),Smallest,Biggest);
 if([d objectForKey:@"power"])prefs.power=clamp(int([d integerForKey:@"power"]),0,100);
 prefs.keep=[d boolForKey:@"keep"];prefs.outline=![d boolForKey:@"noBorder"];
 prefs.effects=![d boolForKey:@"simple"];prefs.nap=![d boolForKey:@"awake"];
 if(!pt::load(prefs.theme)){notify(@"无法读取 3D 模型",@"请重新解压整个下载包，将 PokeTrail.app 拖入“应用程序”后打开。");[self quit:nil];return;}
 [self prepareMenu];[self preparePanel];[self prepareLayer];[self refill];
 auto center=[[NSWorkspace sharedWorkspace]notificationCenter];
#ifndef PT_CROSS
 [center addObserver:self selector:@selector(cursorTransition:) name:NSWorkspaceDidActivateApplicationNotification object:nil];
 [center addObserver:self selector:@selector(cursorTransition:) name:NSWorkspaceActiveSpaceDidChangeNotification object:nil];
#endif
 [center addObserver:self selector:@selector(doze:) name:NSWorkspaceWillSleepNotification object:nil];
 [center addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
 [center addObserver:self selector:@selector(suspendUser:) name:NSWorkspaceSessionDidResignActiveNotification object:nil];
 [center addObserver:self selector:@selector(resumeUser:) name:NSWorkspaceSessionDidBecomeActiveNotification object:nil];
 [center addObserver:self selector:@selector(blank:) name:NSWorkspaceScreensDidSleepNotification object:nil];
 [center addObserver:self selector:@selector(unblank:) name:NSWorkspaceScreensDidWakeNotification object:nil];
 if([d boolForKey:@"enabled"]||[[SMAppService mainAppService]status]==SMAppServiceStatusEnabled)[self begin];
 else [self show:nil];
}
-(void)applicationWillTerminate:(NSNotification*)notification{
 closing=YES;[timer invalidate];timer=nil;[self end];
 [[[NSWorkspace sharedWorkspace]notificationCenter]removeObserver:self];
}
@end

#ifndef PT_CROSS
static int testSpecialCursors() {
 [NSApplication sharedApplication];
 PinSampler *sampler=[PinSampler new];
 int failed=0,passed=0;
 TrailView *overlay=[[TrailView alloc]initWithFrame:NSMakeRect(0,0,100,100)];
 for(int k=SpecialOpenHand;k<SpecialEnd;k++) {
  NSCursor *cursor=specialCursor(k);
  if(!cursor){printf("SKIP %d unavailable\n",k);continue;}
  int actual=[sampler classify:cursor];
  CGSize size{};NSPoint hot{};
  CGImageRef image=tintedCursor(cursor,0xf6c84a,&size,&hot);
  NSData *signature=[sampler signature];
  [overlay glyph:actual native:cursor signature:signature theme:0 point:V{0,0} dt:.2f];
  bool ok=actual==k && image && overlay->glyphImage && overlay->glyphAmount>0 &&
          size.width>0 && size.height>0 &&
          hot.x>=0 && hot.y>=0 && hot.x<=size.width && hot.y<=size.height;
  printf("%s %d classified=%d size=%.0fx%.0f hotspot=%.1f,%.1f\n",
         ok?"PASS":"FAIL",k,actual,size.width,size.height,hot.x,hot.y);
  if(image)CGImageRelease(image);
  if(ok)passed++;else failed++;
 }
 NSImage *custom=[[NSImage alloc]initWithSize:NSMakeSize(17,19)];
 [custom lockFocus];
 [[NSColor colorWithCalibratedRed:1 green:.1 blue:.5 alpha:1] setFill];
 NSRectFill(NSMakeRect(3,4,9,12));
 [custom unlockFocus];
 NSCursor *cursor=[[NSCursor alloc]initWithImage:custom hotSpot:NSMakePoint(1,2)];
 int actual=[sampler classify:cursor];
 CGSize size{};NSPoint hot{};
 CGImageRef image=tintedCursor(cursor,0xf6c84a,&size,&hot);
 bool ok=actual<0 && image && size.width==17 && size.height==19 && hot.x==1 && hot.y==2;
 printf("%s custom cursor classified=%d hotspot=%.1f,%.1f\n",ok?"PASS":"FAIL",actual,hot.x,hot.y);
 if(image)CGImageRelease(image);
 if(ok)passed++;else failed++;
 bool priority=resolveCursor(-1,1,true)==1 && resolveCursor(0,1,true)==1 &&
               resolveCursor(-1,7,true)==7 && resolveCursor(SpecialCrosshair,1,true)==SpecialCrosshair &&
               resolveCursor(-1,0,false)==0 && resolveCursor(-1,0,true)==SpecialEnd &&
               resolveCursor(0,0,true)==0;
 NSCursor *arrow=[NSCursor arrowCursor];
 NSImage *scaled=[[arrow image] copy];
 NSSize original=[scaled size];
 [scaled setSize:NSMakeSize(original.width*1.5,original.height*1.5)];
 NSPoint spot=[arrow hotSpot];
 NSCursor *largeArrow=[[NSCursor alloc]initWithImage:scaled hotSpot:NSMakePoint(spot.x*1.5,spot.y*1.5)];
 bool normal=[sampler classify:largeArrow]==0;
 printf("%s scaled normal arrow stays circular\n",normal?"PASS":"FAIL");
 if(normal)passed++;else failed++;
 printf("%s cursor routing and semantic fallback\n",priority?"PASS":"FAIL");
 if(priority)passed++;else failed++;
 // Test the image path too, using a white interior and black border.
 NSImage *sample=[[NSImage alloc]initWithSize:NSMakeSize(20,20)];
 [sample lockFocus];
 [[NSColor blackColor]setFill];NSRectFill(NSMakeRect(0,0,20,20));
 [[NSColor whiteColor]setFill];NSRectFill(NSMakeRect(4,4,12,12));
 [sample unlockFocus];
 NSCursor *testCursor=[[NSCursor alloc]initWithImage:sample hotSpot:NSMakePoint(10,10)];
 CGSize tintSize{};NSPoint tintHot{};
 CGImageRef tinted=tintedCursor(testCursor,0x44aacc,&tintSize,&tintHot);
 bool pixels=false;
 if(tinted) {
  unsigned char data[20*20*4]={};
  CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
  CGContextRef ctx=CGBitmapContextCreate(data,20,20,8,80,space,
      kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
  CGColorSpaceRelease(space);
  if(ctx) {
   CGContextDrawImage(ctx,CGRectMake(0,0,20,20),tinted);
   auto center=&data[(10*20+10)*4],border=&data[(1*20+1)*4];
   pixels=abs(int(center[0])-0x44)<4 && abs(int(center[1])-0xaa)<4 &&
          abs(int(center[2])-0xcc)<4 && border[0]<4 && border[1]<4 && border[2]<4;
   CGContextRelease(ctx);
  }
  CGImageRelease(tinted);
 }
 printf("%s cursor image accent interior and black border\n",pixels?"PASS":"FAIL");
 if(pixels)passed++;else failed++;
 Paint paint;
 constexpr C accent=0x44aacc;
 paint.begin(1);pointerShape(paint,{0,0},accent,Pin::Dot,0,1,true);
 bool circle=!paint.ops.empty() && paint.ops.back().color==accent;
 paint.begin(1);pointerShape(paint,{0,0},accent,Pin::Beam,1,1,true);
 bool beam=paint.ops.size()>=4 && paint.ops.back().color==accent &&
           paint.ops[paint.ops.size()-2].color==0;
 paint.begin(1);pointerShape(paint,{0,0},accent,Pin::Horizontal,1,1,true);
 bool edge=paint.ops.size()>=4 && paint.ops.back().color==accent &&
           paint.ops[paint.ops.size()-2].color==0;
 printf("%s original circle, accent fill and black text and resize outlines\n",circle&&beam&&edge?"PASS":"FAIL");
 if(circle&&beam&&edge)passed++;else failed++;
 bool hover=pt::load(0);
 if(!hover){printf("FAIL hover test model load\n");return 1;}
 for(int hz:{60,144}) {
  Pet pet;pet.cfg.theme=0;V p{200,200};pet.reset(p);
  float dt=1.f/hz;
  for(int i=0;i<2*hz;i++)pet.advance(p,dt,false,false,false,false,Pin::Dot,true);
  hover &= abs(pet.opacity-.5f)<.01f;
  for(int i=0;i<hz;i++){p.x+=2;pet.advance(p,dt,false,false,false,false,Pin::Dot,true);}
  hover &= pet.opacity>.99f;
  for(int i=0;i<hz;i++)pet.advance(p,dt,false,false,false,true,Pin::Beam,true);
  hover &= abs(pet.opacity-.5f)<.01f;
  pet.event(Event::Down);
  for(int i=0;i<hz;i++)pet.advance(p,dt,false,false,false,true,Pin::Beam,true);
  hover &= pet.opacity>.99f;
 }
 printf("%s hover opacity and movement recovery\n",hover?"PASS":"FAIL");
 if(hover)passed++;else failed++;
 printf("%d passed, %d failed\n",passed,failed);
 return failed?1:0;
}
#endif

int main(int argc,char **argv){
 @autoreleasepool {
  if(argc==2 && strcmp(argv[1],"--cursor-guard")==0) return cursor_guard::serve();
#ifndef PT_CROSS
  if(argc==2 && strcmp(argv[1],"--cursor-glyph-test")==0) return testSpecialCursors();
#endif
  NSApplication* app=[NSApplication sharedApplication];
  [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
  __attribute__((objc_precise_lifetime)) TrailApp* owner=[TrailApp new];
  [app setDelegate:owner];[app run];
 }
 return 0;
}
