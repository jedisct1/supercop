/*
 * ttsort (int16/ttsortavx512) - Fast, formally verified constant-time SIMD sort.
 * https://github.com/sortforge/ttsort (MIT OR Apache-2.0)
 */
#if !defined(__AVX512F__) || !defined(__AVX512BW__)
#error "ttsortavx512 (int16) requires AVX-512F + AVX-512BW"
#endif
#include "crypto_sort.h"
#include <immintrin.h>
#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_int16_ttsortavx512_##s
#endif

#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)
#define ttsort_avx512_int16       CRYPTO_NAMESPACE(avx512_int16)
#define ttsort_avx512_int16_down  CRYPTO_NAMESPACE(avx512_int16_down)
#define ttsort_avx512_uint16      CRYPTO_NAMESPACE(avx512_uint16)
#define ttsort_avx512_uint16_down CRYPTO_NAMESPACE(avx512_uint16_down)

#include "ttsort_internal.h"

volatile uint32_t ttsort_optblocker_32 = 0;
volatile uint64_t ttsort_optblocker_64 = 0;

#define S16_PFX avx512
#define S16_BACKEND 3
#include "ttsort_16.inc"

void crypto_sort(void *array, long long n) {
    ttsort_avx512_int16((int16_t *)array, n);
}
