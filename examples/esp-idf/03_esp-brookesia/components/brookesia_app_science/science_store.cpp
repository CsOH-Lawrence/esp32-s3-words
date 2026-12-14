#include "science_store.hpp"
#include "zlib.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#ifndef SCIENCE_DESKTOP_PREVIEW
#include "esp_heap_caps.h"
#endif
namespace science {
#include "science_meta.inc"
int formulaCount(){return sizeof(formulas)/sizeof(formulas[0]);}
namespace {
const uint8_t builtin[]={
#include "science_blob.inc"
};
uint32_t u32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
void *zalloc(void *,unsigned n,unsigned size){
#ifdef SCIENCE_DESKTOP_PREVIEW
    return std::calloc(n,size);
#else
    return heap_caps_calloc(n,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#endif
}
void zfree(void *,void *p){std::free(p);}
bool inflateRecord(const std::string &input,std::string &output,const std::string &dict){
    z_stream z{};z.zalloc=zalloc;z.zfree=zfree;
    if(inflateInit(&z)!=Z_OK)return false;
    z.next_in=reinterpret_cast<Bytef *>(const_cast<char *>(input.data()));z.avail_in=static_cast<uInt>(input.size());
    z.next_out=reinterpret_cast<Bytef *>(&output[0]);z.avail_out=static_cast<uInt>(output.size());
    int code=inflate(&z,Z_FINISH);
    if(code==Z_NEED_DICT&&!dict.empty()&&inflateSetDictionary(&z,reinterpret_cast<const Bytef *>(dict.data()),static_cast<uInt>(dict.size()))==Z_OK)
        code=inflate(&z,Z_FINISH);
    const bool ok=code==Z_STREAM_END&&z.total_out==output.size()&&z.avail_in==0;
    inflateEnd(&z);return ok;
}
bool load(FILE *f,int id,std::vector<std::string> &fields){
    size_t fileSize=sizeof(builtin);
    if(f){if(std::fseek(f,0,SEEK_END)!=0)return false;long n=std::ftell(f);if(n<24||n>4*1024*1024)return false;fileSize=static_cast<size_t>(n);}
    auto read=[&](size_t at,void *dest,size_t count){
        if(at>fileSize||count>fileSize-at)return false;
        if(f)return std::fseek(f,static_cast<long>(at),SEEK_SET)==0&&std::fread(dest,1,count,f)==count;
        std::memcpy(dest,builtin+at,count);return true;
    };
    uint8_t h[24],ix[12];if(!read(0,h,sizeof(h))||std::memcmp(h,"SCI2",4)||u32(h+4)!=2)return false;
    const uint32_t count=u32(h+8),dc=u32(h+16),dr=u32(h+20);
    if(count!=static_cast<uint32_t>(formulaCount()+elementCount)||u32(h+12)!=fileSize||id<0||static_cast<uint32_t>(id)>=count||dc==0||dc>32768||dr==0||dr>16384)return false;
    const size_t dictOffset=24+count*12;
    if(!read(24+id*12,ix,12))return false;
    const uint32_t offset=u32(ix),compressed=u32(ix+4),raw=u32(ix+8);
    if(offset<dictOffset+dc||compressed==0||compressed>65536||raw==0||raw>131072)return false;
    std::string dictionary(dr,'\0'),packed(dc,'\0'),result(raw,'\0');
    if(!read(dictOffset,&packed[0],dc)||!inflateRecord(packed,dictionary,""))return false;
    packed.resize(compressed);
    if(!read(offset,&packed[0],compressed)||!inflateRecord(packed,result,dictionary))return false;
    const size_t expected=id<formulaCount()?3u:5u;
    std::vector<std::string> parsed;parsed.reserve(expected);size_t start=0;
    for(size_t p=0;p<=result.size();++p)if(p==result.size()||result[p]=='\x1f'){
        if(parsed.size()==expected)return false;
        // Bound pagination metadata as well as the decompressed byte count.
        if(expected==5&&parsed.size()>=3){
            unsigned entries=0;
            for(size_t i=start;i<p;++i)if(result[i]=='\x1e'&&++entries>256)return false;
        }
        parsed.push_back(result.substr(start,p-start));start=p+1;
    }
    if(parsed.size()!=expected)return false;
    fields=std::move(parsed);return true;
}
}
bool Store::read(int record,std::vector<std::string> &fields){
    fields.clear();external_=false;
    if(!path_.empty()){
        FILE *f=std::fopen(path_.c_str(),"rb");
        if(f){bool ok=load(f,record,fields);std::fclose(f);if(ok){external_=true;return true;}}
    }
    return load(nullptr,record,fields);
}
}
