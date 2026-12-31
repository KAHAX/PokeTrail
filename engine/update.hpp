#pragma once
#include "core.hpp"
#include "version.hpp"
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")
namespace trail::releases {
struct HttpHandle {
 HINTERNET h;
 explicit HttpHandle(HINTERNET value):h(value){}
 HttpHandle(const HttpHandle&)=delete;
 ~HttpHandle(){if(h)WinHttpCloseHandle(h);}
};
inline int fetch(){
 HttpHandle session(WinHttpOpen(L"PokeTrail",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
              WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
 if(!session.h||!WinHttpSetTimeouts(session.h,3500,4000,4000,5000))return 0;
 HttpHandle site(WinHttpConnect(session.h,L"poketrail.pages.dev",INTERNET_DEFAULT_HTTPS_PORT,0));
 if(!site.h)return 0;
 HttpHandle request(WinHttpOpenRequest(site.h,L"GET",L"/version.txt",nullptr,WINHTTP_NO_REFERER,
                    WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
 DWORD disabled=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
 if(!request.h||!WinHttpSetOption(request.h,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))||
    !WinHttpSendRequest(request.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||
    !WinHttpReceiveResponse(request.h,nullptr))return 0;
 DWORD status=0,length=sizeof(status);
 if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
     WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX)||status!=200)return 0;
 char bytes[14]{};DWORD n=0;
 while(n<sizeof(bytes)){
  DWORD got=0;
  if(!WinHttpReadData(request.h,bytes+n,DWORD(sizeof(bytes))-n,&got))return 0;
  if(!got)return parse(bytes,n);
  n+=got;
 }
 return 0;
}
inline wstring label(int version){
 return std::to_wstring(version/1000000)+L"."+std::to_wstring(version/1000%1000)+L"."+std::to_wstring(version%1000);
}
}
