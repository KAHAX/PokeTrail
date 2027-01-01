#import "system_prompt.h"
#include "frame_budget.h"
#include <cassert>

static NSDictionary* panel(NSString* owner,int level,double alpha){
 return @{(id)kCGWindowOwnerName:owner,(id)kCGWindowLayer:@(level),(id)kCGWindowAlpha:@(alpha),
          (id)kCGWindowBounds:@{@"Width":@320,@"Height":@160}};
}

int main(){
 @autoreleasepool {
  using namespace pt;
  assert(systemFront(@"com.apple.tcc.AuthorizationPromptService"));
  assert(!systemFront(@"com.apple.UserNotificationCenter"));
  assert(!visiblePrompt(@[]));
  assert(!visiblePrompt(@[panel(@"Editor",8,1)]));
  assert(!visiblePrompt(@[panel(@"UserNotificationCenter",8,0)]));
  assert(visiblePrompt(@[panel(@"UserNotificationCenter",8,1)]));
  assert(visiblePrompt(@[panel(@"SecurityAgent",8,1)]));
  FrameBudget budget;
  int poses=0;
  for(int tick=0;tick<120;tick++){
   auto mode=budget.plan(tick/120.,120,false,false,false,true);
   assert(mode!=FrameBudget::Hold);
   poses+=mode==FrameBudget::Render;
  }
  assert(poses==30);
  assert(budget.plan(1,120,true,true,false)==FrameBudget::Render);
  assert(budget.plan(1.025,120,true,true,false)==FrameBudget::Hold);
  assert(budget.plan(1.05,120,false,false,true)==FrameBudget::Render);
 }
}
