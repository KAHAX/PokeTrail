#import "draw.h"
#include "pointer_visibility.h"
#include "cursor_backend.h"
#include "pinfilter.h"
#include "frame_budget.h"
#include "system_prompt.h"
#import "update.h"
using namespace trail;
using namespace pt;

@interface TrailView:NSView {
@public
 LiveScene live;
 double tx,ty;
}
@end
@implementation TrailView
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return NO;}
-(void)drawRect:(NSRect)dirty{
 auto ctx=[[NSGraphicsContext currentContext] CGContext];
 CGContextClearRect(ctx,[self bounds]);
 render(ctx,live.canvas,tx,ty);
}
@end

@interface ContactView:NSView {
@public
 Paint canvas;
 double tx,ty;
 int theme,link;
 float fractionX,fractionY,amount;
 Pin shape;
 bool waiting;
}
@end
@implementation ContactView
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return NO;}
-(void)drawRect:(NSRect)dirty{
 auto ctx=[[NSGraphicsContext currentContext] CGContext];
 CGContextClearRect(ctx,[self bounds]);
 render(ctx,canvas,tx,ty);
}
@end

@interface Cover:NSView {
@public
 Showcase demo;
 LiveScene example;
 BOOL previewMode;
 float elapsed,caught;
 int speciesID;
 double last;
 BOOL tapped;
 int spin;
}
-(void)preview:(NSButton*)sender;
@end
@implementation Cover
-(BOOL)isFlipped{return YES;}
-(void)preview:(NSButton*)sender{
 previewMode=YES;elapsed=0;caught=-1;last=0;tapped=NO;spin=0;
 example.pet.dizzy.turns.dice=uint32_t(uint64_t(now()*1.e7));
 example.pet.screen=rect(0,0,556,184);
 example.reset(speciesID,228,101,68);
 [self setNeedsDisplay:YES];
}
-(void)mouseDown:(NSEvent*)event{previewMode=NO;tapped=YES;}
-(void)scrollWheel:(NSEvent*)event{
 previewMode=NO;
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
 if(previewMode){
  dt=clamp(dt,.0001f,.06f);elapsed+=dt;
  float wrist=caught<0?elapsed:caught+.046f*(1-exp(-(elapsed-caught)/.046f));
  V point=V{278,101}+dir(trail::pi+tau*min(5.10f,wrist/.52f))*50;
  example.frame(point,dt,example.pet.screen,7,0,68.f,56,float(d));
  if(caught<0&&example.pet.dizzy.active())caught=elapsed;
  render(ctx,example.canvas,0,0);
  if(elapsed>(caught<0?7.25f:caught+4.48f))previewMode=NO;
  return;
 }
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
static bool loadingIcon(NSImage* icon,NSPoint spot){
 NSSize s=[icon size];
 if(s.width<8||s.height<8||abs(spot.x/s.width-.5)>.22||abs(spot.y/s.height-.5)>.22)return false;
 CGImageRef image=[icon CGImageForProposedRect:nullptr context:nil hints:nil];
 if(!image)return false;
 unsigned pixels[pt::tile*pt::tile]{};
 auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);if(!space)return false;
 auto ctx=CGBitmapContextCreate(pixels,pt::tile,pt::tile,8,pt::tile*4,space,
  kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
 CGColorSpaceRelease(space);if(!ctx)return false;
 CGContextDrawImage(ctx,CGRectMake(0,0,pt::tile,pt::tile),image);
 CGContextRelease(ctx);return pt::waitBall(pixels);
}
@interface PinSampler:NSObject {
 NSData* signatures[32];
 NSPoint hotspots[32];
 int kind[32],used;
 NSData* previous;
#ifndef PT_CROSS
 NSImage* lastStandard;
#endif
 NSPoint previousSpot;
 int form;
 int lastSeed;
 double verifiedAt;
}
-(int)sample;
@end
@implementation PinSampler
-(instancetype)init{
 self=[super init];
 if(self){
  NSCursor* cursors[]={[NSCursor arrowCursor],[NSCursor IBeamCursor],[NSCursor resizeLeftRightCursor],
                       [NSCursor resizeUpDownCursor],[NSCursor pointingHandCursor],[NSCursor openHandCursor],[NSCursor closedHandCursor]};
  auto add=[&](NSCursor* cursor,int shape){
   if(!cursor||used>=32)return;
   signatures[used]=[[cursor image] TIFFRepresentation];hotspots[used]=[cursor hotSpot];kind[used++]=shape;
  };
  constexpr int shapes[]={0,1,2,3,7,6,6};
  for(int i=0;i<7;i++)add(cursors[i],shapes[i]);
#if defined(PT_CROSS) || __MAC_OS_X_VERSION_MAX_ALLOWED >= 150000
  if([NSCursor respondsToSelector:@selector(frameResizeCursorFromPosition:inDirections:)]){
   constexpr int position[]={1,2,4,8,3,9,6,12},ids[]={3,2,3,2,4,5,5,4};
   for(int j=0;j<8;j++)for(int z=1;z<=3;z++){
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
#ifndef PT_CROSS
// System cursor snapshots can be freshly allocated at every poll. Only
// reuse a confirmed standard cursor if all bitmap resolutions still match.
-(BOOL)matchesStandard:(NSImage*)icon{
 if(!lastStandard||icon==lastStandard||!NSEqualSizes(icon.size,lastStandard.size))return NO;
 NSArray *old=lastStandard.representations,*fresh=icon.representations;
 if(!fresh.count||fresh.count!=old.count)return NO;
 for(NSUInteger i=0;i<fresh.count;i++){
  NSBitmapImageRep *a=old[i],*b=fresh[i];
  if(a==b||![a isMemberOfClass:[NSBitmapImageRep class]]||![b isMemberOfClass:[NSBitmapImageRep class]]||
     a.isPlanar||b.isPlanar||a.bitsPerSample!=8||b.bitsPerSample!=8||
     a.bitsPerPixel!=32||b.bitsPerPixel!=32||a.samplesPerPixel!=4||b.samplesPerPixel!=4||
     !a.hasAlpha||!b.hasAlpha||a.bitmapFormat!=b.bitmapFormat||
     a.pixelsWide!=b.pixelsWide||a.pixelsHigh!=b.pixelsHigh||!NSEqualSizes(a.size,b.size)||
     a.bytesPerRow!=b.bytesPerRow||a.bytesPerPlane<=0||a.bytesPerPlane!=b.bytesPerPlane||
     ![a.colorSpace isEqual:b.colorSpace])return NO;
  NSTIFFCompression ca{},cb{};
  float qa=0,qb=0;
  [a getCompression:&ca factor:&qa];[b getCompression:&cb factor:&qb];
  if(ca!=cb||qa!=qb)return NO;
  const auto *p=a.bitmapData,*q=b.bitmapData;
  if(!p||!q||memcmp(p,q,a.bytesPerPlane))return NO;
 }
 return YES;
}
#endif
-(int)sample{
 if(![NSCursor respondsToSelector:@selector(currentSystemCursor)])return 0;
 // Avoid repeatedly fetching and encoding all resolutions of an unchanged
 // cursor. Force a periodic resample, and never cache a missing sample.
 using Seed=int(*)();
 static Seed seed=(Seed)dlsym(RTLD_DEFAULT,"CGSCurrentCursorSeed");
 int serial=seed?seed():0;
 double t=now();
 if(serial&&serial==lastSeed&&previous&&form!=8&&t-verifiedAt<.25)return form;
 NSCursor* c=[NSCursor currentSystemCursor];if(!c){lastSeed=0;return -1;}
 lastSeed=serial;verifiedAt=t;
 NSPoint spot=[c hotSpot];NSImage* icon=[c image];
#ifndef PT_CROSS
 if(spot.x==previousSpot.x&&spot.y==previousSpot.y&&[self matchesStandard:icon])return form;
#endif
 NSData* bytes=[icon TIFFRepresentation];
 if(!bytes){lastSeed=0;return -1;}
 if([previous isEqualToData:bytes]&&previousSpot.x==spot.x&&previousSpot.y==spot.y)return form;
 previous=bytes;previousSpot=spot;
#ifndef PT_CROSS
 lastStandard=nil;
#endif
 form=0;
 for(int i=0;i<used;i++){
  if(abs(hotspots[i].x-spot.x)<.6&&abs(hotspots[i].y-spot.y)<.6&&[signatures[i] isEqualToData:bytes]){
#ifndef PT_CROSS
   lastStandard=icon;
#endif
   form=kind[i];return form;
  }
 }
 if(loadingIcon([c image],spot))form=8;
 return form;
}
@end

@interface TrailApp:NSObject<NSApplicationDelegate,NSWindowDelegate> {
 NSWindow *layer,*panel,*contactLayer;
 ContactView* marker;
 TrailView* overlay;
 Cover* portraitView;
 NSTextField *sizeText,*speedText,*distanceText,*detail;
 NSButton *pets[6],*checks[5],*use,*updateButton;
 NSMenuItem *names[6],*enableItem,*loginItem,*updateItem,*recordingItem;
 NSTimer *updateTimer,*latestTimer;
 BOOL checking,manualCheck,hasSymbol,installing;
 NSURLSessionDownloadTask* requestTask;
 NSTimer* downloadTimer;
 long long requestLimit;
 NSString* newer;
 NSStatusItem* status;
 PinSampler* sampler;
 PinFilter pinFilter;
 FrameBudget budget;
 SystemPrompt systemPrompt;
 int drawnPin,drawnFlags,drawnTheme,drawnSize,drawnPower,drawnDistance;
 float drawnScale;
 R drawnScreen;
 bool immediate,paintedMarks;
 NSTimer *timer,*dockTimer;
 double dockUntil;
 id globalEvents,localEvents;
 Settings prefs;
 PointerVisibility<CursorBackend> cursor;
 BOOL running,shown,closing,allowRecording,yieldingPointer;
 int asleep,buttons,sampleValue,refresh;
 double lastTick,lastPose,lastPin,lastMove,lastButton,interval;
 float dpi;
 V lastPoint;
 double lastScreen,lastSystemCheck;
 R monitor;
}
-(void)refill;
-(void)updatePointer;
-(void)schedule:(int)fps;
-(void)tick:(NSTimer*)timer;
-(void)begin;
-(void)end;
-(void)show:(id)sender;
-(void)toggleRecording:(id)sender;
-(void)react:(NSEvent*)event;
-(void)versionReceived:(NSData*)data;
-(void)checkVersion:(id)sender;
-(void)manualUpdate:(id)sender;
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
-(void)scheduleVersionCheck:(double)delay{
 [updateTimer invalidate];
 updateTimer=[NSTimer timerWithTimeInterval:delay target:self selector:@selector(checkVersion:) userInfo:nil repeats:NO];
 [[NSRunLoop mainRunLoop]addTimer:updateTimer forMode:NSRunLoopCommonModes];
}
-(void)updateCaption:(NSString*)title{
 [updateItem setTitle:title];[updateButton setTitle:title];
}
-(void)clearLatest:(NSTimer*)notice{
 if(notice!=latestTimer)return;
 latestTimer=nil;
 if(!closing&&!checking&&!installing&&!newer)[self updateCaption:@"检查并更新"];
}
-(void)endRequest{
 [downloadTimer invalidate];downloadTimer=nil;requestTask=nil;
}
-(void)pollDownload:(NSTimer*)sender{
 if(!requestTask)return;
 long long received=[requestTask countOfBytesReceived];
 if(received<0)return;
 if(received>requestLimit){[requestTask cancel];return;}
 if(installing)[self updateCaption:received==requestLimit?@"正在校验…":
                      [NSString stringWithFormat:@"下载中 %d%%",int(received*100/requestLimit)]];
}
-(void)manualUpdate:(id)sender{
 if(closing||manualCheck||installing)return;
 manualCheck=YES;
 if(!checking)[self checkVersion:nil];
}
-(void)requestUpdate:(NSData*)signedFeed package:(releases::Package)package{
 bool download=signedFeed!=nil;
 requestLimit=download?package.size:releases::feedLimit;
 NSString* path=download?[NSString stringWithFormat:@"https://poketrail.pages.dev/download/PokeTrail-%@-macOS.zip",newer]:
                         @"https://poketrail.pages.dev/download/update-v1.bin";
 auto url=[NSURL URLWithString:path];
 auto request=[NSURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:download?20.:8.];
 auto config=[NSURLSessionConfiguration ephemeralSessionConfiguration];
 [config setTimeoutIntervalForResource:download?300.:16.];
 auto session=[NSURLSession sessionWithConfiguration:config delegate:[PTUpdateDelegate new] delegateQueue:nil];
 __weak TrailApp* app=self;
 auto limit=requestLimit;
 requestTask=[session downloadTaskWithRequest:request completionHandler:^(NSURL* file,NSURLResponse* response,NSError* error){
  BOOL ok=!error&&file&&[[response URL]isEqual:url]&&[(NSHTTPURLResponse*)response statusCode]==200;
  NSData* data=ok?upgrade::bounded([file path],limit):nil;
  if(!download){
   [app performSelectorOnMainThread:@selector(versionReceived:) withObject:data waitUntilDone:NO];return;
  }
  if(!upgrade::matches(data,package)){
   [app performSelectorOnMainThread:@selector(updateFailed:) withObject:data?@"文件校验失败，已保留当前版本。":@"下载未完成，检查网络后可以重试。" waitUntilDone:NO];
   return;
  }
  auto token=upgrade::prepare(signedFeed,data);
  if(token)[app performSelectorOnMainThread:@selector(installPrepared:) withObject:token waitUntilDone:NO];
  else [app performSelectorOnMainThread:@selector(updateFailed:) withObject:@"请将 PokeTrail.app 放入有写入权限的“应用程序”文件夹后重试，或从官网手动更新。" waitUntilDone:NO];
 }];
 downloadTimer=[NSTimer timerWithTimeInterval:.15 target:self selector:@selector(pollDownload:) userInfo:nil repeats:YES];
 [[NSRunLoop mainRunLoop]addTimer:downloadTimer forMode:NSRunLoopCommonModes];
 [requestTask resume];[session finishTasksAndInvalidate];
}
-(void)checkVersion:(id)sender{
 if(closing||checking||installing)return;
 [latestTimer invalidate];latestTimer=nil;
 checking=YES;
 [self updateCaption:@"检查中…"];
 [self requestUpdate:nil package:releases::Package{}];
}
-(void)updateFailed:(NSString*)reason{
 if(closing)return;
 [self endRequest];
 checking=installing=manualCheck=NO;
 [self updateCaption:newer?[NSString stringWithFormat:@"一键更新 %@",newer]:@"检查并更新"];
 [self scheduleVersionCheck:10800.];
 notify(@"更新未完成",reason);
}
-(void)installPrepared:(NSString*)token{
 if(closing||!installing||!manualCheck)return;
 [self endRequest];
 [self updateCaption:@"准备重启…"];
 [self save];
 auto dir=upgrade::stage(token);
 if(!upgrade::directory(dir,true)||!upgrade::marked(dir,@"ready")||
    (running&&!upgrade::marker(dir,@"enabled"))||
    ([panel isVisible]&&![panel isMiniaturized]&&!upgrade::marker(dir,@"visible"))||
    !upgrade::marker(dir,@"commit")){
  [self updateFailed:@"无法写入应用所在文件夹，已保留当前版本。"];return;
 }
 [self quit:nil];
}
-(void)versionReceived:(NSData*)data{
 if(closing)return;
 [self endRequest];checking=NO;
 releases::Release release{};
 int v=upgrade::parseFeed(data,release)?release.version:0;
 if(v)newer=v>releases::current?upgrade::label(v):nil;
 NSString* title=newer?[NSString stringWithFormat:@"一键更新 %@",newer]:@"检查并更新";
 [self updateCaption:title];
 [[status button]setToolTip:newer?title:@"PokéTrail · 桌面伙伴"];
 [[status button]setTitle:newer?(hasSymbol?@"↑":@"PT ↑"):(hasSymbol?@"":@"PT")];
 [self scheduleVersionCheck:v?86400.:10800.];
 if(!manualCheck)return;
 if(v>releases::current){
  installing=YES;
  [self updateCaption:@"下载中 0%"];
  [self requestUpdate:data package:release.mac];return;
 }
 manualCheck=NO;
 if(!v)[self updateFailed:data?@"版本信息未通过验证，请稍后重试。":@"请检查网络连接，稍后重试。"];
 else {
  [self updateCaption:@"已是最新版本"];
  latestTimer=[NSTimer timerWithTimeInterval:2.6 target:self selector:@selector(clearLatest:) userInfo:nil repeats:NO];
  [[NSRunLoop mainRunLoop]addTimer:latestTimer forMode:NSRunLoopCommonModes];
 }
}
-(void)prepareMenu{
 status=[[NSStatusBar systemStatusBar]statusItemWithLength:NSVariableStatusItemLength];
 NSImage* symbol=[NSImage imageWithSystemSymbolName:@"pawprint.fill" accessibilityDescription:@"PokéTrail"];
 hasSymbol=symbol!=nil;
 if(symbol){[[status button]setImage:symbol];[[status button]setImagePosition:NSImageLeft];}
 else [[status button]setTitle:@"PT"];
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
 recordingItem=menuRow(menu,@"允许录屏显示伙伴",self,@selector(toggleRecording:));
 menuRow(menu,@"打开系统登录项…",self,@selector(openLogin:));
 updateItem=menuRow(menu,@"检查并更新",self,@selector(manualUpdate:));
 menuRow(menu,@"退出并还原指针",self,@selector(quit:));
 [status setMenu:menu];
}
-(void)preparePanel{
 panel=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,596,492)
  styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
  backing:NSBackingStoreBuffered defer:NO];
 [panel setReleasedWhenClosed:NO];[panel setTitle:@"PokéTrail  2.3.7   ·   宝可梦 3D 指针"];[panel setDelegate:self];[panel center];
 auto base=[panel contentView];
 portraitView=[[Cover alloc]initWithFrame:NSMakeRect(20,289,556,184)];[base addSubview:portraitView];
 auto replay=[NSButton buttonWithTitle:@"转晕彩蛋" target:portraitView action:@selector(preview:)];
 [replay setFrame:NSMakeRect(470,427,95,29)];[replay setFont:[NSFont systemFontOfSize:12.5]];
 [base addSubview:replay];
 for(int i=0;i<Count;i++){
  auto b=[[NSButton alloc]initWithFrame:NSMakeRect(18+i*94,193,89,84)];
  [b setBezelStyle:NSBezelStyleRegularSquare];[b setButtonType:NSButtonTypePushOnPushOff];
  [b setImage:portrait(i,49)];[b setImagePosition:NSImageAbove];
  [b setTag:i];[b setTitle:species(i)];[b setTarget:self];[b setAction:@selector(choose:)];
  [b setFont:[NSFont systemFontOfSize:13.]];[base addSubview:b];pets[i]=b;
 }
 sizeText=caption(base,@"伙伴大小",NSMakeRect(22,160,174,21),13,true);
 speedText=caption(base,@"跟随速度",NSMakeRect(214,160,174,21),13,true);
 distanceText=caption(base,@"指针间距",NSMakeRect(406,160,174,21),13,true);
 for(int j=0;j<3;j++){
  auto slider=[NSSlider sliderWithValue:(j==2?prefs.distance:j?prefs.power:prefs.size) minValue:(j?0:Smallest) maxValue:(j==2?MaxDistance:j?100:Biggest)
                         target:self action:@selector(adjust:)];
  [slider setFrame:NSMakeRect(18+j*192,131,176,23)];[slider setTag:j];[slider setContinuous:YES];
  [base addSubview:slider];
 }
 NSString* labels[]={@"白色描边",@"互动特效",@"自动透明",@"保留系统指针",@"登录时自动启用"};
 int X[]={19,120,221,318,442};
 for(int j=0;j<5;j++){
  auto b=[NSButton checkboxWithTitle:labels[j] target:self action:j==4?@selector(login:):@selector(configure:)];
  [b setFrame:NSMakeRect(X[j],87,j<3?96:124,27)];[b setTag:j];[b setFont:[NSFont systemFontOfSize:12.5]];
  [base addSubview:b];checks[j]=b;
 }
 detail=caption(base,@"",NSMakeRect(22,26,238,36),12);
 [detail setTextColor:[NSColor secondaryLabelColor]];
 updateButton=[NSButton buttonWithTitle:@"检查并更新" target:self action:@selector(manualUpdate:)];
 [updateButton setFrame:NSMakeRect(265,21,137,38)];[base addSubview:updateButton];
 use=[NSButton buttonWithTitle:@"启用桌面指针" target:self action:@selector(toggle:)];
 [use setFrame:NSMakeRect(406,21,174,38)];[use setKeyEquivalent:@"\r"];[base addSubview:use];
}
-(NSWindow*)makeOverlay:(int)span offset:(int)offset{
 NSWindow* tile=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,span,span) styleMask:NSWindowStyleMaskBorderless
                                   backing:NSBackingStoreBuffered defer:NO];
 [tile setReleasedWhenClosed:NO];[tile setHasShadow:NO];[tile setOpaque:NO];
 // Honored by legacy window sharing. ScreenCaptureKit may ignore it.
 // Only this non-interactive overlay is excluded, never the settings UI.
 [tile setSharingType:NSWindowSharingNone];
 [tile setBackgroundColor:[NSColor clearColor]];[tile setIgnoresMouseEvents:YES];[tile setHidesOnDeactivate:NO];[tile setCanHide:NO];
 [tile setLevel:CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey)+1+offset];
 [tile setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorStationary|
     NSWindowCollectionBehaviorIgnoresCycle|NSWindowCollectionBehaviorFullScreenAuxiliary];
 return tile;
}
-(void)prepareLayer{
 layer=[self makeOverlay:388 offset:0];
 contactLayer=[self makeOverlay:48 offset:1];
 marker=[[ContactView alloc]initWithFrame:NSMakeRect(0,0,48,48)];
 [contactLayer setContentView:marker];
 overlay=[[TrailView alloc]initWithFrame:NSMakeRect(0,0,388,388)];[layer setContentView:overlay];
 overlay->live.pet.dblTime=clamp(float([NSEvent doubleClickInterval]),.2f,.81f);
 sampler=[PinSampler new];
 overlay->live.pet.dizzy.turns.dice=uint32_t(uint64_t(now()*1.e7));
}
-(void)toggleRecording:(id)sender{
 allowRecording=!allowRecording;
 lastSystemCheck=0;
 [layer setSharingType:allowRecording?NSWindowSharingReadOnly:NSWindowSharingNone];
 [contactLayer setSharingType:allowRecording?NSWindowSharingReadOnly:NSWindowSharingNone];
 [recordingItem setState:allowRecording?NSControlStateValueOn:NSControlStateValueOff];
}
-(void)save{
 auto d=[NSUserDefaults standardUserDefaults];
 [d setInteger:prefs.theme forKey:@"species"];[d setInteger:prefs.size forKey:@"size"];[d setInteger:prefs.power forKey:@"power"];
 [d setInteger:prefs.distance forKey:@"distance"];
 [d setBool:prefs.keep forKey:@"keep"];[d setBool:!prefs.outline forKey:@"noBorder"];
 [d setBool:!prefs.effects forKey:@"simple"];[d setBool:!prefs.autoFade forKey:@"disableAutoFade"];
}
-(void)refill{
 int i=prefs.theme;
 for(int j=0;j<Count;j++){
  [pets[j]setState:i==j?NSControlStateValueOn:NSControlStateValueOff];
  [names[j]setState:i==j?NSControlStateValueOn:NSControlStateValueOff];
 }
 [sizeText setStringValue:[NSString stringWithFormat:@"伙伴大小   %d pt",prefs.size]];
 [speedText setStringValue:[NSString stringWithFormat:@"跟随速度   %d%%",prefs.power]];
 [distanceText setStringValue:[NSString stringWithFormat:@"指针间距   +%d pt",prefs.distance]];
 auto service=[SMAppService mainAppService];
 bool autoOn=[service status]==SMAppServiceStatusEnabled;
 bool values[]={prefs.outline,prefs.effects,prefs.autoFade,prefs.keep,autoOn};
 for(int j=0;j<5;j++)[checks[j]setState:values[j]?NSControlStateValueOn:NSControlStateValueOff];
 [loginItem setState:autoOn?NSControlStateValueOn:NSControlStateValueOff];
 NSString* label=running?@"暂停桌面指针":@"启用桌面指针";
 [use setTitle:label];[enableItem setTitle:label];
 NSString* note=!running?@"点击启用后，伙伴会跟随鼠标。":prefs.keep?@"正在跟随系统指针":!cursor.hidden?@"系统保留了原指针，伙伴继续跟随。":@"桌面已启用。关闭窗口后可从菜单栏管理。";
 if([service status]==SMAppServiceStatusRequiresApproval)note=@"请前往系统设置，允许 PokéTrail 在登录时打开。";
 [detail setStringValue:note];portraitView->speciesID=i;
}
-(void)choose:(id)sender{
 int next=int([sender tag]);if(!valid(next))return;
 if(!pt::load(next)){notify(@"无法读取伙伴",@"请保留完整的 PokeTrail.app，重新解压后再试。");[self refill];return;}
 prefs.theme=next;portraitView->previewMode=NO;portraitView->tapped=YES;
 [self save];[self refill];lastMove=now();
}
-(void)adjust:(NSSlider*)sender{
 int n=int(round([sender doubleValue]));
 if([sender tag]==2)prefs.distance=clamp(n,0,MaxDistance);
 else if([sender tag])prefs.power=clamp(n,0,100);else prefs.size=clamp(n,Smallest,Biggest);
 [self save];[self refill];lastMove=now();
}
-(void)configure:(NSButton*)sender{
 bool on=[sender state]==NSControlStateValueOn;
 switch([sender tag]){
 case 0:prefs.outline=on;break;
 case 1:prefs.effects=on;break;
 case 2:prefs.autoFade=on;break;
 case 3:prefs.keep=on;[self updatePointer];break;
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
-(void)stopDockCheck{
 [dockTimer invalidate];dockTimer=nil;dockUntil=0;
}
-(void)checkDock:(NSTimer*)sender{
 if(!running||prefs.keep||!shown||closing||asleep||yieldingPointer||now()>=dockUntil){
  [self stopDockCheck];return;
 }
 [self updatePointer];
}
-(void)dockInput:(V)p{
 if(prefs.keep||!shown||!cursor.background||closing||asleep||yieldingPointer)return;
 auto screens=[NSScreen screens];
 for(NSUInteger i=0;i<[screens count];i++){
  NSScreen* s=[screens objectAtIndex:i];
  NSRect rect=[s frame],v=[s visibleFrame];
  if(p.x<rect.origin.x||p.x>=rect.origin.x+rect.size.width||
     -p.y<rect.origin.y||-p.y>=rect.origin.y+rect.size.height)continue;
  if(p.x>v.origin.x+6&&p.x<v.origin.x+v.size.width-6&&-p.y>v.origin.y+6)return;
  // The Dock can show the arrow again after dispatching the button event.
  // Check only visibility during this short interval, never redraw at this rate.
  double t=now();
  if(!dockTimer){
   dockTimer=[NSTimer timerWithTimeInterval:.0025 target:self selector:@selector(checkDock:) userInfo:nil repeats:YES];
   [[NSRunLoop mainRunLoop]addTimer:dockTimer forMode:NSRunLoopCommonModes];
  }
  dockUntil=t+.14;
  if(cursor.retryAt>t+.005)cursor.retryAt=t+.005;
  [self updatePointer];
  return;
 }
}
-(void)updatePointer{
 bool wanted=running&&!prefs.keep&&!asleep&&shown&&!closing&&!yieldingPointer;
 bool prior=cursor.hidden;
 if(!wanted&&dockTimer)[self stopDockCheck];
 double t=now();
 cursor.update(t,wanted,[[NSApplication sharedApplication]isActive],t<dockUntil);
 if(prior!=cursor.hidden){
  if(!cursor.hidden)[contactLayer orderOut:nil];
  [self refill];
 }
}
-(void)applicationDidBecomeActive:(NSNotification*)n{
 if(!overlay)return;[self updatePointer];[self refill];
}
-(void)react:(NSEvent*)event{
 if(!running||asleep||closing||yieldingPointer)return;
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
 default:return;
 }
 if(kind<0)return;lastMove=now();immediate=true;
 V p=pointer();
 if(kind<6){
  [self dockInput:p];
  int flag=1<<(kind/2);bool on=!(kind&1);lastButton=lastMove;
  if(on==bool(buttons&flag))return;
  if(on)buttons|=flag;else buttons&=~flag;
 }
 overlay->live.input(kind,amount,p.x,p.y);
}
-(void)begin{
 if(running||closing)return;
 V p=pointer();overlay->live.pet.cfg.distance=prefs.distance;overlay->live.reset(prefs.theme,p.x,p.y,float(prefs.size));
 systemPrompt.invalidate();lastSystemCheck=0;
 buttons=0;sampleValue=0;pinFilter={};lastPin=0;lastTick=0;lastMove=lastButton=now();running=YES;
 NSEventMask mask=(1UL<<NSEventTypeLeftMouseDown)|(1UL<<NSEventTypeLeftMouseUp)|
 (1UL<<NSEventTypeRightMouseDown)|(1UL<<NSEventTypeRightMouseUp)|(1UL<<NSEventTypeOtherMouseDown)|
 (1UL<<NSEventTypeOtherMouseUp)|(1UL<<NSEventTypeScrollWheel);
 __weak TrailApp* app=self;
 globalEvents=[NSEvent addGlobalMonitorForEventsMatchingMask:mask handler:^(NSEvent* event){[app react:event];}];
 localEvents=[NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent*(NSEvent* event){[app react:event];return event;}];
 [self schedule:60];[self tick:nil];[self refill];
}
-(void)hideLayer{
 systemPrompt.invalidate();lastSystemCheck=0;
 shown=NO;[self updatePointer];[contactLayer orderOut:nil];[layer orderOut:nil];lastTick=0;
}
-(void)end{
 running=NO;
 if(localEvents){[NSEvent removeMonitor:localEvents];localEvents=nil;}
 if(globalEvents){[NSEvent removeMonitor:globalEvents];globalEvents=nil;}
 [self hideLayer];
}
-(void)frontChanged:(NSNotification*)n{
 if(!running||closing||asleep)return;
 lastSystemCheck=0;
 systemPrompt.invalidate();
 if(systemFront([[[NSWorkspace sharedWorkspace]frontmostApplication]bundleIdentifier])){
  yieldingPointer=YES;
  [self hideLayer];
 }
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
-(void)presentContact{
 auto& pet=overlay->live.pet;
 if(!shown||prefs.keep||!cursor.hidden||pet.cfg.keep){
  if([contactLayer isVisible])[contactLayer orderOut:nil];
  return;
 }
 // Keep the hotspot live while the body falls or catches up far away.
 V p=pet.tip;
 double x=floor(p.x)-24,y=floor(-p.y)-24;
 float fx=p.x-x,fy=p.y+y+48;
 bool visible=[contactLayer isVisible];
 int link=int(round(pet.linkAmount*255));
 bool waiting=pet.waiting.visible();
 bool redraw=!visible||marker->theme!=pet.id||marker->amount!=pet.letter.u||
   marker->shape!=pet.letter.form||marker->link!=link||waiting||marker->waiting||
   marker->fractionX!=fx||marker->fractionY!=fy||marker->canvas.scale!=dpi;
 auto origin=[contactLayer frame].origin;
 if(origin.x!=x||origin.y!=y)[contactLayer setFrameOrigin:NSPoint{x,y}];
 if(redraw){
  marker->tx=-x;marker->ty=y+48;
  marker->fractionX=fx;marker->fractionY=fy;marker->theme=pet.id;
  marker->shape=pet.letter.form;marker->amount=pet.letter.u;
  marker->link=link;marker->waiting=waiting;
  marker->canvas.begin(dpi);pet.paintContact(marker->canvas);
  [marker setNeedsDisplay:YES];[marker displayIfNeeded];
 }
 if(!visible)[contactLayer orderFrontRegardless];
}
-(void)tick:(NSTimer*)sender{
 @autoreleasepool {
  if(closing)return;
  if(!shown&&cursor.owned)[self updatePointer];
  if(asleep){[self schedule:2];return;}
  double t=now();
  bool visible=[panel isVisible]&&![panel isMiniaturized];
  bool previewing=visible&&portraitView->previewMode;
  if(visible&&t-lastPose>=(previewing?.014:[[NSApplication sharedApplication]isActive]?.031:.095)){
   lastPose=t;[portraitView setNeedsDisplay:YES];
  }
  if(!running){[self schedule:previewing?60:visible?30:3];return;}
  // Let macOS present its own pointer for secure prompts and screenshots.
  if(t-lastSystemCheck>=.025){
   lastSystemCheck=t;
   NSRunningApplication* app=[[NSWorkspace sharedWorkspace]frontmostApplication];
   yieldingPointer=systemPrompt.active(app,t);
  }
  if(yieldingPointer){
   if(shown)[self hideLayer];
   [self schedule:30];return;
  }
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
  bool reset=!lastTick||dt>.35f;
  if(reset){
   world.reset(prefs.theme,p.x,p.y,float(prefs.size));buttons=0;dt=.01f;
  }
  int mask=int([NSEvent pressedMouseButtons])&7;
  if(mask!=buttons&&t-lastButton>.028){
   for(int n=0;n<3;n++)if((mask^buttons)&(1<<n))world.input(n*2+!(mask&(1<<n)),0,p.x,p.y);
   [self dockInput:p];buttons=mask;lastMove=t;immediate=true;
  }
  if(pinFilter.pending()||t-lastPin>(t-lastMove<.15?.025:sampleValue==8?.047:.095)){
   sampleValue=pinFilter.accept([sampler sample],t,t-lastMove<.15);
   lastPin=t;
  }
  if(shown)[self updatePointer];
  int pin=sampleValue;
  int options=(prefs.outline?1:0)|(prefs.effects?2:0)|(prefs.autoFade?4:0)|((prefs.keep||!cursor.hidden)?8:0)|(pin==7?16:0);
  world.pet.cfg.theme=prefs.theme;world.pet.cfg.distance=prefs.distance;
  // Position, pointer shape, visibility and physics run on every tick.
  auto& pet=world.pet;
  world.advance(p,dt,monitor,options,pin==7?0:pin,float(prefs.size),float(prefs.power));
  bool busy=t-lastMove<.94||buttons||pet.wheel.active()||pet.dizzy.active()||
    pet.path.movingHome||pet.letter.changing()||pet.activeDetail();
  bool idle=!busy&&pet.idle>1.1f&&pet.anim.type==Act::None&&pet.pace<.012f&&
    abs(pet.path.yaw.v)<.12f&&pet.sparks.empty()&&(pet.nap<=0||pet.nap>1.6f);
  bool force=reset||!shown||immediate||pin!=drawnPin||options!=drawnFlags||
    prefs.theme!=drawnTheme||prefs.size!=drawnSize||prefs.power!=drawnPower||
    prefs.distance!=drawnDistance||dpi!=drawnScale||monitor.left!=drawnScreen.left||
    monitor.top!=drawnScreen.top||monitor.right!=drawnScreen.right||monitor.bottom!=drawnScreen.bottom;
  auto mode=budget.plan(t,refresh,idle,pet.nap>1.6f,force,
    !buttons&&!pet.dizzy.separated&&!pet.wheel.active()&&pet.anim.type==Act::None);
  [self schedule:busy?refresh:visible?60:40];lastTick=t;lastPoint=p;
  [self presentContact];
  if(mode==FrameBudget::Hold||(mode==FrameBudget::Reuse&&paintedMarks))return;
  immediate=false;
  drawnPin=pin;drawnFlags=options;drawnTheme=prefs.theme;drawnSize=prefs.size;
  drawnPower=prefs.power;drawnDistance=prefs.distance;drawnScale=dpi;drawnScreen=monitor;
  // Reposition the previous image between pose updates, with no bitmap copy.
  int span=int(ceil(max(float(prefs.size),world.pet.currentSize)*5.8f/2))*2+124;
  double x=floor(pet.anchor.x)-span*.5,y=floor(-pet.anchor.y)-span*.5;
  if(mode==FrameBudget::Render){
   // Click effects belong to desktop coordinates, even if the body moves.
   paintedMarks=false;
   if(pet.cfg.effects)for(auto& mark:pet.sparks){
    float mx=mark.p.x-x,my=mark.p.y+y+span;
    float room=min(min(mx,span-mx),min(my,span-my));
    mark.visibility=min(mark.visibility,smooth(33.f,75.f,room));
    paintedMarks|=mark.visibility>0;
   }
   world.draw(dpi,true);
   overlay->tx=-x;overlay->ty=y+span;
  }
  auto prior=[layer frame];
  if(prior.size.width!=span)[layer setFrame:NSMakeRect(x,y,span,span) display:NO];
  else if(prior.origin.x!=x||prior.origin.y!=y)[layer setFrameOrigin:NSPoint{x,y}];
  if(mode==FrameBudget::Render){[overlay setNeedsDisplay:YES];[overlay displayIfNeeded];}
  if(!shown){
   [layer orderFrontRegardless];shown=[layer isVisible];
   if(shown){
    [self updatePointer];[self refill];
    if(cursor.hidden&&!prefs.keep){
     pet.cfg.keep=false;[self presentContact];
    }
   }
  }
 }
}
-(void)applicationDidFinishLaunching:(NSNotification*)notification{
 auto d=[NSUserDefaults standardUserDefaults];
 prefs.theme=clamp(int([d integerForKey:@"species"]),0,5);
 if([d objectForKey:@"size"])prefs.size=clamp(int([d integerForKey:@"size"]),Smallest,Biggest);
 prefs.distance=clamp(int([d integerForKey:@"distance"]),0,MaxDistance);
 if([d objectForKey:@"power"])prefs.power=clamp(int([d integerForKey:@"power"]),0,100);
 prefs.keep=[d boolForKey:@"keep"];prefs.outline=![d boolForKey:@"noBorder"];
 prefs.effects=![d boolForKey:@"simple"];prefs.autoFade=![d boolForKey:@"disableAutoFade"];
 if(!pt::load(prefs.theme)){
  if(upgrade::restartDir&&!upgrade::restored){upgrade::marker(upgrade::restartDir,@"failed");[self quit:nil];return;}
  notify(@"无法读取 3D 模型",@"请重新解压整个下载包，将 PokeTrail.app 拖入“应用程序”后打开。");[self quit:nil];return;}
 [self prepareMenu];[self preparePanel];[self prepareLayer];[self refill];
 [self scheduleVersionCheck:4.8];
 auto center=[[NSWorkspace sharedWorkspace]notificationCenter];
 [center addObserver:self selector:@selector(frontChanged:) name:NSWorkspaceDidActivateApplicationNotification object:nil];
 [center addObserver:self selector:@selector(doze:) name:NSWorkspaceWillSleepNotification object:nil];
 [center addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
 [center addObserver:self selector:@selector(suspendUser:) name:NSWorkspaceSessionDidResignActiveNotification object:nil];
 [center addObserver:self selector:@selector(resumeUser:) name:NSWorkspaceSessionDidBecomeActiveNotification object:nil];
 [center addObserver:self selector:@selector(blank:) name:NSWorkspaceScreensDidSleepNotification object:nil];
 [center addObserver:self selector:@selector(unblank:) name:NSWorkspaceScreensDidWakeNotification object:nil];
 if(upgrade::restartFlags>=0){
  if(upgrade::restartFlags&1)[self begin];
  if((upgrade::restartFlags&2)||upgrade::restored)[self show:nil];
  upgrade::marker(upgrade::restartDir,@"started");
  [self updateCaption:upgrade::restored?@"已恢复原版本":@"已更新至 2.3.7"];
  if(upgrade::restored)notify(@"未能启用新版",@"已恢复之前的 PokéTrail。请检查应用程序文件夹的权限或系统提示。");
 }else if([d boolForKey:@"enabled"]||[[SMAppService mainAppService]status]==SMAppServiceStatusEnabled)[self begin];
 else [self show:nil];
}
-(void)applicationWillTerminate:(NSNotification*)notification{
 closing=YES;[latestTimer invalidate];latestTimer=nil;[requestTask cancel];[self endRequest];[updateTimer invalidate];updateTimer=nil;[timer invalidate];timer=nil;[self end];
 cursor.shutdown();
 [[[NSWorkspace sharedWorkspace]notificationCenter]removeObserver:self];
}
@end

int main(int argc,const char* argv[]){
 @autoreleasepool {
  if(argc==4&&!strcmp(argv[1],"--prepare-update"))
   return upgrade::worker([NSString stringWithUTF8String:argv[2]],atoi(argv[3]));
  if(argc==4&&(!strcmp(argv[1],"--update-restored")||!strcmp(argv[1],"--update-complete")))
   upgrade::resume(argv[2],argv[3],!strcmp(argv[1],"--update-restored"));
  NSApplication* app=[NSApplication sharedApplication];
  [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
  __attribute__((objc_precise_lifetime)) TrailApp* owner=[TrailApp new];
  [app setDelegate:owner];[app run];
 }
 return 0;
}
