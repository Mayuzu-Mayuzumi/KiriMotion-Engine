// SPDX-License-Identifier: GPL-2.0-or-later
#include "LegacyDX.h"
#include <algorithm>
#include <cmath>
#include <cstring>
static_assert(sizeof(K2Gamepad)==12);
int k2_multiply(K2Matrix *out,const K2Matrix *a,const K2Matrix *b){
    if(!out||!a||!b) return 0;
    K2Matrix c{};
    for(int r=0;r<4;r++) for(int j=0;j<4;j++) for(int k=0;k<4;k++)
        c.m[4*r+j]+=a->m[4*r+k]*b->m[4*k+j];
    *out=c;
    return 1;
}
int k2_transform(float *out,const float *xyz,const K2Matrix *m){
    if(!out||!xyz||!m) return 0;
    float p[4];
    for(int i=0;i<4;i++)
        p[i]=xyz[0]*m->m[i]+xyz[1]*m->m[i+4]+xyz[2]*m->m[i+8]+m->m[i+12];
    if(!std::isfinite(p[3])||p[3]==0) return 0;
    for(int i=0;i<3;i++) out[i]=p[i]/p[3];
    return 1;
}
// Nearest-neighbor StretchRect for separate, non-overlapping 32-bit surfaces.
int k2_stretch(uint32_t *d,int dw,int dh,int dp,const uint32_t *s,int sw,int sh,int sp,int opaque){
    auto valid=[](int w,int h,int pitch){
        return w>0 && h>0 && w<=16384 && h<=16384 && pitch%4==0 &&
               pitch>=w*4 && int64_t(pitch)*h<=1073741824;
    };
    if(!d||!s||d==s||!valid(dw,dh,dp)||!valid(sw,sh,sp)) return 0;
    for(int y=0;y<dh;y++){
        auto row=s+((2*y+1)*sh/(2*dh))*(sp/4);
        for(int x=0;x<dw;x++) d[y*(dp/4)+x]=row[(2*x+1)*sw/(2*dw)]|(opaque?0xff000000u:0);
    }
    return 1;
}
K2Gamepad k2_pad(uint16_t b,float lt,float rt,float lx,float ly,float rx,float ry){
    auto axis=[](float f)->int16_t {
        if(!std::isfinite(f))return 0;
        return int16_t(std::lround(std::clamp(f,-1.f,1.f)*(f<0?32768:32767)));
    };
    auto trigger=[](float f)->uint8_t{
        return std::isfinite(f)?uint8_t(std::lround(std::clamp(f,0.f,1.f)*255)):0;
    };
    return {uint16_t(b&0xf3ff),trigger(lt),trigger(rt),axis(lx),axis(ly),axis(rx),axis(ry)};
}
int k2_mix(float *dst,int frames,const int16_t *pcm,int samples,int channels,
           double *cursor,double ratio,float l,float r,int loop){
    if(!dst||!pcm||!cursor||samples<=0||samples>0x3fffffff||frames<0||frames>0x3fffffff||
       (channels!=1&&channels!=2)||!std::isfinite(*cursor)||*cursor<0||*cursor>samples||
       !(ratio>0&&ratio<=1024)||!std::isfinite(l)||!std::isfinite(r)) return -1;
    double p=*cursor;
    int i=0;
    for(;i<frames;i++){
        if(p>=samples){if(!loop)break;p=std::fmod(p,samples);}
        int a=int(p),b=(a+1<samples)?a+1:(loop?0:a);
        float t=float(p-a);
        for(int c=0;c<2;c++){
            int k=c%channels;
            float v=(1-t)*pcm[a*channels+k]+t*pcm[b*channels+k];
            dst[i*2+c]+=v*((c?r:l)/32768.f);
        }
        p+=ratio;
    }
    *cursor=loop?std::fmod(p,samples):std::min(p,double(samples));
    return i;
}
