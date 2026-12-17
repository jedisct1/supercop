/*
 * ttsort (int16/ttsortavx2) - Fast, formally verified constant-time SIMD sort.
 * https://github.com/sortforge/ttsort (MIT OR Apache-2.0)
 */
#if !defined(__AVX2__)
#error "ttsortavx2 requires AVX2 (-mavx2 / -march=native)"
#endif
#include "crypto_sort.h"
#include <immintrin.h>
#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_int16_ttsortavx2_##s
#endif

#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)
#define ttsort_avx2_int16       CRYPTO_NAMESPACE(avx2_int16)
#define ttsort_avx2_int16_down  CRYPTO_NAMESPACE(avx2_int16_down)
#define ttsort_avx2_uint16      CRYPTO_NAMESPACE(avx2_uint16)
#define ttsort_avx2_uint16_down CRYPTO_NAMESPACE(avx2_uint16_down)

#include "ttsort_internal.h"

volatile uint32_t ttsort_optblocker_32 = 0;
volatile uint64_t ttsort_optblocker_64 = 0;

#define S16_PFX avx2
#define S16_BACKEND 2
#include "ttsort_16.inc"

void crypto_sort(void *array, long long n) {
    ttsort_avx2_int16((int16_t *)array, n);
}
