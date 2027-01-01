// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { K2_COPY_OPAQUE, K2_ALPHA, K2_KEEP_ALPHA, K2_ADDITIVE_ALPHA, K2_ALPHA_OPACITY };
// Native UInt32 ARGB pixels. Caller provides non-overlapping spans.
int k2_blit(uint32_t *dst,const uint32_t *src,int count,int mode,int opacity);
int k2_fill(uint32_t *dst,int count,uint32_t color);
typedef struct K2Timeline K2Timeline;
// All time values count PCM sample frames. Single owner per timeline.
K2Timeline *k2_create(void);
void k2_destroy(K2Timeline *);
int k2_append(K2Timeline *,int64_t start,int64_t sourceLength,int64_t renderedLength);
int64_t k2_position(const K2Timeline *,int64_t renderedFrame);
int64_t k2_length(const K2Timeline *);
void k2_clear(K2Timeline *);
#ifdef __cplusplus
}
#endif
