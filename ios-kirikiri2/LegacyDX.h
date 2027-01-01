// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Native helpers. ARGB DWORDs, byte pitch and row-vector matrices.
typedef struct { float m[16]; } K2Matrix;
typedef struct {
    uint16_t buttons;
    uint8_t leftTrigger, rightTrigger;
    int16_t lx,ly,rx,ry;
} K2Gamepad;
int k2_multiply(K2Matrix *out,const K2Matrix *a,const K2Matrix *b);
int k2_transform(float out[3],const float xyz[3],const K2Matrix *m);
int k2_stretch(uint32_t *dst,int dw,int dh,int dp,const uint32_t *src,int sw,int sh,int sp,int opaque);
K2Gamepad k2_pad(uint16_t buttons,float lt,float rt,float lx,float ly,float rx,float ry);
int k2_read_pad(unsigned index,K2Gamepad *out);
// One voice mixed into interleaved stereo float. Caller retains clip and cursor.
// ratio = source sample rate / output sample rate * pitch.
int k2_mix(float *dst,int frames,const int16_t *pcm,int samples,int channels,
           double *cursor,double ratio,float gainL,float gainR,int loop);
#ifdef __cplusplus
}
#endif
