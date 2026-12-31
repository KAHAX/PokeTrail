#pragma once
#include "core.hpp"
#include "manifest.hpp"
#include <winhttp.h>
#include <bcrypt.h>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"bcrypt.lib")
namespace trail::releases {
using Bytes=vector<uint8_t>;
inline wstring label(int version){
 return std::to_wstring(version/1000000)+L"."+std::to_wstring(version/1000%1000)+L"."+std::to_wstring(version%1000);
}
inline bool hashBytes(const uint8_t* bytes,size_t count,Digest& hash){
 if(!bytes||!count||count>packageLimit)return false;
 BCRYPT_ALG_HANDLE alg=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
 auto status=BCryptHash(alg,nullptr,0,const_cast<PUCHAR>(bytes),ULONG(count),hash.data(),ULONG(hash.size()));
 BCryptCloseAlgorithmProvider(alg,0);
 return status>=0;
}
inline bool authentic(const uint8_t* message,size_t length,const uint8_t* signature){
 Digest hash{};
 if(!hashBytes(message,length,hash))return false;
 constexpr auto modulus=hexBytes(publisherModulus);
 static_assert(modulus.size()==signatureSize);
 const BCRYPT_RSAKEY_BLOB header{BCRYPT_RSAPUBLIC_MAGIC,3072,3,ULONG(modulus.size()),0,0};
 uint8_t blob[sizeof(header)+3+modulus.size()]{};
 memcpy(blob,&header,sizeof(header));
 blob[sizeof(header)]=blob[sizeof(header)+2]=1; // exponent 65537, big-endian
 memcpy(blob+sizeof(header)+3,modulus.data(),modulus.size());
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_KEY_HANDLE key=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_RSA_ALGORITHM,nullptr,0)<0)return false;
 BCRYPT_PSS_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM,32};
 bool ok=BCryptImportKeyPair(alg,nullptr,BCRYPT_RSAPUBLIC_BLOB,&key,blob,sizeof(blob),0)>=0&&
    BCryptVerifySignature(key,&padding,hash.data(),ULONG(hash.size()),const_cast<PUCHAR>(signature),
                          ULONG(signatureSize),BCRYPT_PAD_PSS)>=0;
 if(key)BCryptDestroyKey(key);
 BCryptCloseAlgorithmProvider(alg,0);
 return ok;
}
inline bool matches(const Bytes& bytes,const Package& package){
 Digest digest{};
 return bytes.size()==package.size&&hashBytes(bytes.data(),bytes.size(),digest)&&digest==package.hash;
}
struct HttpHandle {
 HINTERNET h;
 explicit HttpHandle(HINTERNET value):h(value){}
 HttpHandle(const HttpHandle&)=delete;
 ~HttpHandle(){if(h)WinHttpCloseHandle(h);}
};
struct Progress {
 std::atomic<int> percent{-1};
 std::atomic<bool> cancel{false};
};
inline bool get(const wstring& path,Bytes& bytes,DWORD limit,Progress& progress){
 bool feed=limit==feedLimit;
 HttpHandle session(WinHttpOpen(L"PokeTrail",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
              WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
 if(!session.h||!WinHttpSetTimeouts(session.h,4500,6000,6000,feed?8000:20000))return false;
 HttpHandle site(WinHttpConnect(session.h,L"poketrail.pages.dev",INTERNET_DEFAULT_HTTPS_PORT,0));
 if(!site.h)return false;
 HttpHandle request(WinHttpOpenRequest(site.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
                    WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
 DWORD disabled=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
 if(!request.h||!WinHttpSetOption(request.h,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))||
    !WinHttpSendRequest(request.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||
    !WinHttpReceiveResponse(request.h,nullptr))return false;
 DWORD status=0,length=sizeof(status);
 if(!WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
     WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX)||status!=200)return false;
 const auto deadline=GetTickCount64()+(feed?15000:300000);
 bytes.clear();bytes.reserve(limit);
 std::array<uint8_t,32768> buffer{};
 while(!progress.cancel&&GetTickCount64()<deadline){
  DWORD got=0;
  if(!WinHttpReadData(request.h,buffer.data(),DWORD(buffer.size()),&got)||got>limit-bytes.size())return false;
  if(!got)return !bytes.empty()&&(feed||bytes.size()==limit);
  bytes.insert(bytes.end(),buffer.begin(),buffer.begin()+got);
  if(!feed)progress.percent=int(bytes.size()*100/limit);
 }
 return false;
}
enum class Result { Checked,Prepared,Network,Untrusted,ReadOnly,StartFailed };
inline Result checkFeed(Release& release,Progress& progress){
 Bytes bytes;
 if(!get(L"/download/update-v1.bin",bytes,feedLimit,progress))return Result::Network;
 return readFeed(bytes.data(),bytes.size(),release,authentic)?Result::Checked:Result::Untrusted;
}
inline int fetch(){
 Release release;Progress progress;
 return checkFeed(release,progress)==Result::Checked?release.version:0;
}
}
