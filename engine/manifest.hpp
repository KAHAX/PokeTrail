#pragma once
#include "version.hpp"
#include "publisher.hpp"
#include <array>
#include <cstdint>
#include <cstring>
namespace trail::releases {
// "PokeTrail-1\n<canonical semver>\n" followed by two records (LE32 size,
// SHA-256) for the Windows executable and macOS ZIP, then RSA-PSS-SHA256.
// The wire format cannot specify hosts, paths, executables or arguments.
using Digest=std::array<uint8_t,32>;
struct Package { uint32_t size=0;Digest hash{}; };
struct Release { int version=0;Package windows,mac; };
constexpr size_t signatureSize=384,recordSize=36,feedLimit=512,packageLimit=25*1024*1024;
constexpr char prefix[]="PokeTrail-1\n";

template<size_t N> constexpr auto hexBytes(const char (&text)[N]){
 static_assert(N%2==1);
 std::array<uint8_t,N/2> bytes{};
 auto digit=[](char c){return c>='A'?c-'A'+10:c-'0';};
 for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(digit(text[i*2])*16+digit(text[i*2+1]));
 return bytes;
}
template<class Verify>
bool readFeed(const uint8_t* bytes,size_t size,Release& release,Verify verify){
 release={};
 constexpr size_t head=sizeof(prefix)-1;
 constexpr size_t fixed=head+1+recordSize*2+signatureSize;
 if(!bytes||size<fixed+5||size>fixed+11||memcmp(bytes,prefix,head))return false;
 size_t n=size-fixed;
 if(bytes[head+n]!='\n'||bytes[head+n-1]<'0'||bytes[head+n-1]>'9')return false;
 Release r{};
 r.version=parse(reinterpret_cast<const char*>(bytes+head),n);
 if(r.version<1000000)return false;
 const uint8_t* record=bytes+head+n+1;
 for(auto* package:{&r.windows,&r.mac}){
  for(unsigned i=0;i<4;i++)package->size|=uint32_t(record[i])<<(i*8);
  if(!package->size||package->size>packageLimit)return false;
  memcpy(package->hash.data(),record+4,package->hash.size());
  record+=recordSize;
 }
 if(!verify(bytes,size-signatureSize,record))return false;
 release=r;
 return true;
}
}
