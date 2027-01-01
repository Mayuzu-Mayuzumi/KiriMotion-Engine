// SPDX-License-Identifier: GPL-2.0-or-later
#include "Kiri2.h"
#include "tjsCommHead.h"
#include "WaveSegmentQueue.h"
#include "tvpgl.h"
#include <mutex>
static std::once_flag initialized;
static bool ready(int count) {
    if(count<=0 || count>16777216) return false;
    try { std::call_once(initialized, []{TVPInitTVPGL();}); return true; }
    catch(...) {return false;}
}
int k2_fill(uint32_t *d,int n,uint32_t color) {
    if(!d || !ready(n)) return 0;
    TVPFillARGB(d,n,color);
    return 1;
}
int k2_blit(uint32_t *d,const uint32_t *s,int n,int mode,int opacity) {
    if(!d || !s || opacity<0 || opacity>255 || !ready(n)) return 0;
    switch(mode) {
    case K2_COPY_OPAQUE: TVPCopyOpaqueImage(d,s,n); break;
    case K2_ALPHA: TVPAlphaBlend_d(d,s,n); break;
    case K2_KEEP_ALPHA: TVPAlphaBlend_HDA(d,s,n); break;
    case K2_ADDITIVE_ALPHA: TVPAdditiveAlphaBlend_a(d,s,n); break;
    case K2_ALPHA_OPACITY: TVPAlphaBlend_do(d,s,n,opacity); break;
    default: return 0;
    }
    return 1;
}
struct K2Timeline { tTVPWaveSegmentQueue q; int64_t end=0; };
K2Timeline *k2_create() {try{return new K2Timeline;}catch(...){return nullptr;}}
void k2_destroy(K2Timeline *s) {delete s;}
int k2_append(K2Timeline *s,int64_t start,int64_t n,int64_t out) {
    constexpr int64_t limit=INT64_C(1)<<48;
    if(!s || start<0 || n<=0 || out<=0 || start>limit-n || s->end>limit-out) return 0;
    try {s->q.Enqueue(tTVPWaveSegment(start,n,out)); s->end+=out;return 1;}
    catch(...){return 0;}
}
int64_t k2_position(const K2Timeline *s,int64_t pos) {
    return s && pos>=0 && pos<s->end ? s->q.FilteredPositionToDecodePosition(pos) : -1;
}
int64_t k2_length(const K2Timeline *s) {return s?s->end:-1;}
void k2_clear(K2Timeline *s) {if(s){s->q.Clear();s->end=0;}}
