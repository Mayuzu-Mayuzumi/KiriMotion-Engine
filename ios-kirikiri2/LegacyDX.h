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
// Main thread only. PCM input is copied. Release voices before their graph.
typedef struct K2Audio K2Audio;
typedef struct K2Voice K2Voice;
K2Audio *k2_audio_create(void);
int k2_audio_destroy(K2Audio *);
K2Voice *k2_voice_create(K2Audio *,const int16_t *,uint32_t frames,uint32_t channels,uint32_t hz);
int k2_voice_gain(K2Voice *,float volume,float pan);
int k2_voice_start(K2Voice *,int loop);
int k2_voice_pause(K2Voice *,int pause);
void k2_voice_stop(K2Voice *);
void k2_voice_destroy(K2Voice *);
// One voice mixed into interleaved stereo float. Caller retains clip and cursor.
// ratio = source sample rate / output sample rate * pitch.
int k2_mix(float *dst,int frames,const int16_t *pcm,int samples,int channels,
           double *cursor,double ratio,float gainL,float gainR,int loop);
#ifdef __cplusplus
}
#endif
