#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>
namespace science {
constexpr unsigned cloudWidth=200,cloudHeight=200;
constexpr size_t cloudPixels=cloudWidth*cloudHeight;
inline bool renderCloudBitmap(int orbital,uint16_t *pixels,size_t count){
    if(!pixels||count<cloudPixels||orbital<0||orbital>3)return false;
#include "cloud_points.inc"
    // The host precomputes the soft fill. Expanding these runs replaces the
    // old background clear, with no extra framebuffer or runtime float work.
    size_t pos=0;
    for(unsigned i=cloudRunOffsets[orbital];i<cloudRunOffsets[orbital+1];++i){
        const unsigned run=cloudDensityRuns[i]&0xfff;
        if(run==0||run>cloudPixels-pos)return false;
        std::fill_n(pixels+pos,run,cloudPalette[cloudDensityRuns[i]>>12]);
        pos+=run;
    }
    if(pos!=cloudPixels)return false;
    for(unsigned i=0;i<cloudCounts[orbital];++i){
        unsigned x=cloudPoints[orbital][2*i],y=cloudPoints[orbital][2*i+1];
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
            uint16_t &p=pixels[(y+dy)*cloudWidth+x+dx];
            unsigned r=(((p>>11)&31)*100+(0x08>>3)*155)/255;
            unsigned g=(((p>>5)&63)*100+(0x7c>>2)*155)/255;
            unsigned b=((p&31)*100+(0x75>>3)*155)/255;
            p=static_cast<uint16_t>((r<<11)|(g<<5)|b);
        }
    }
    return true;
}
}
