// SPDX-License-Identifier: GPL-2.0-or-later
#include "LegacyDX.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
    K2Matrix a={{1,0,0,0,0,1,0,0,0,0,1,0,1,2,3,1}};
    K2Matrix scale={{2,0,0,0,0,2,0,0,0,0,2,0,0,0,0,1}};
    assert(k2_multiply(&a,&a,&scale));
    float v[]={3,1,5};
    assert(k2_transform(v,v,&a) && v[0]==8 && v[1]==6 && v[2]==16);
    a.m[15]=0; assert(!k2_transform(v,v,&a));
    uint32_t src[]={1,2,9,3,4,9},d[20]={};
    assert(k2_stretch(d,4,4,20,src,2,2,12,1));
    assert(d[0]==0xff000001 && d[4]==0 && d[18]==0xff000004 && d[19]==0);
    assert(!k2_stretch(d,4,4,12,src,2,2,12,0));
    auto g=k2_pad(0xffff,-1,1,-1,1,0,NAN);
    assert(g.buttons==0xf3ff && !g.leftTrigger && g.rightTrigger==255);
    assert(g.lx==-32768 && g.ly==32767 && !g.rx && !g.ry);
    int16_t pcm[]={0,16384};
    float dest[10]={};double pos=0;
    assert(k2_mix(dest,5,pcm,2,1,&pos,.5,1,.5,1)==5);
    assert(dest[2]==.25f && dest[5]==.25f && dest[6]==.25f && pos==.5);
    pos=0;assert(k2_mix(dest,5,pcm,1,2,&pos,1,1,1,0)==1 && dest[1]==.5f);
    assert(k2_mix(dest,5,pcm,1,2,&pos,1,1,1,0)==0);
    assert(k2_mix(dest,5,pcm,1,2,&pos,NAN,1,1,0)<0);
#ifdef K2_IOS
    auto *audio=k2_audio_create();
    assert(audio && !k2_voice_create(audio,pcm,1,3,48000));
    auto *voice=k2_voice_create(audio,pcm,1,2,48000);
    assert(voice && k2_voice_gain(voice,1,0) && !k2_audio_destroy(audio));
    k2_voice_destroy(voice);
    assert(k2_audio_destroy(audio));
    K2Gamepad pad{};
    assert(!k2_read_pad(4,&pad));
#endif
    puts("PASS matrix, ARGB surfaces, controller and PCM interpolation");
}
