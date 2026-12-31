// Launch the actual release on an isolated non-input desktop. No mouse
// events, desktop switching, UI recording, or pointer changes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#pragma comment(lib,"user32")
struct Own{DWORD pid=0;HWND h=nullptr;};
static BOOL CALLBACK owned(HWND h,LPARAM data){
 auto& app=*reinterpret_cast<Own*>(data);
 DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(pid!=app.pid)return TRUE;
 wchar_t name[128]{};GetClassNameW(h,name,128);
 if(!wcscmp(name,L"PokeTrail.Desktop.2.3.3")){app.h=h;return FALSE;}
 return TRUE;
}
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 auto deskname=std::wstring(L"PokeTrailQA-")+std::to_wstring(GetCurrentProcessId());
 auto desktop=CreateDesktopW(deskname.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 if(!desktop){printf("No private QA desktop (%lu)\n",GetLastError());return 3;}
 STARTUPINFOW si{sizeof(si)};si.lpDesktop=deskname.data();
 PROCESS_INFORMATION pi{};auto path=std::wstring(L"\"")+argv[1]+L"\"";
 if(!CreateProcessW(argv[1],path.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
  printf("Process error %lu\n",GetLastError());CloseDesktop(desktop);return 4;
 }
 Own app{pi.dwProcessId};
 int code=1;DWORD status=0;
 WaitForInputIdle(pi.hProcess,4500);
 for(int i=0;i<60&&!app.h;i++){
  EnumDesktopWindows(desktop,owned,(LPARAM)&app);
  if(!app.h&&WaitForSingleObject(pi.hProcess,75)==WAIT_OBJECT_0)break;
 }
 if(app.h){
  RECT r{};GetClientRect(app.h,&r);
  DWORD_PTR answer=0;bool responsive=SendMessageTimeoutW(app.h,WM_NULL,0,0,SMTO_ABORTIFHUNG,3000,&answer)!=0;
  printf("Window %.0fx%.0f responsive=%d\n",double(r.right),double(r.bottom),int(responsive));
  auto hit=[&](int x,int y)->int{
   POINT pt{MulDiv(x,r.right,720),MulDiv(y,r.bottom,634)};ClientToScreen(app.h,&pt);
   DWORD_PTR reply=0;
   if(!SendMessageTimeoutW(app.h,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y),SMTO_ABORTIFHUNG,2500,&reply))return -1;
   return int(reply);
  };
  bool accessible=hit(496,28)==HTCLIENT&&hit(380,28)==HTCLIENT&&hit(300,28)==HTCAPTION&&hit(252,27)==HTCAPTION&&hit(360,180)==HTCLIENT;
  printf("Title bar drag area, update and replay buttons hit test %s\n",accessible?"PASS":"FAIL");
  if(responsive&&accessible&&r.right>200&&r.bottom>200)code=0;
  PostMessageW(app.h,WM_CLOSE,0,0);
 }else printf("No matching application window\n");
 if(WaitForSingleObject(pi.hProcess,6500)==WAIT_TIMEOUT){
  printf("Self-test failed to shut down\n");
  // This handle belongs solely to the QA process launched above.
  TerminateProcess(pi.hProcess,12);code=6;
 }
 GetExitCodeProcess(pi.hProcess,&status);
 CloseHandle(pi.hProcess);CloseHandle(pi.hThread);CloseDesktop(desktop);
 printf("release exit %lu\n",status);return code?code:int(status);
}
