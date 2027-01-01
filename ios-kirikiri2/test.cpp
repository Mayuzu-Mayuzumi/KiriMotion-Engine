// SPDX-License-Identifier: GPL-2.0-or-later
#include "Kiri2.h"
#include <cassert>
#include <cstdio>
int main(){
    uint32_t dst[11]={},src[11]={};
    assert(!k2_fill(nullptr,1,0) && !k2_blit(dst,src,-1,0,0));
    assert(k2_fill(src,11,0x80123456));
    for(int n=1;n<=9;++n) {
        for(int m=0;m<=4;++m) {
            assert(k2_fill(dst,11,0x77ffcc99));
            assert(k2_blit(dst+1,src,n,m,127));
            assert(dst[0]==0x77ffcc99 && dst[n+1]==0x77ffcc99);
            for(int i=1;i<=n;i++){
                if(m==0) assert(dst[i]==0xff123456);
                if(m==2) assert(dst[i]>>24==0x77);
                assert(dst[i]==dst[1] && dst[i]!=dst[0]);
            }
        }
    }
    auto *s=k2_create();assert(s && k2_length(s)==0);
    assert(k2_append(s,500,100,200) && k2_append(s,10,50,25));
    assert(k2_length(s)==225 && k2_position(s,199)==599);
    assert(k2_position(s,200)==10 && k2_position(s,224)==58);
    assert(k2_position(s,225)==-1 && !k2_append(s,INT64_MAX,1,1));
    k2_clear(s);assert(k2_length(s)==0 && k2_position(s,0)==-1);
    k2_destroy(s);puts("PASS KiriKiri2 TVPGL and PCM timeline");
}
