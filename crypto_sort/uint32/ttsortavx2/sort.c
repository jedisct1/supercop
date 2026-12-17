/*
 * ttsort (uint32/ttsortavx2) - Fast, formally verified constant-time SIMD sort.
 * https://github.com/sortforge/ttsort (MIT OR Apache-2.0)
 */
#if !defined(__AVX2__)
#error "ttsortavx2 requires AVX2 (-mavx2 / -march=native)"
#endif
#include "crypto_sort.h"

#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_uint32_ttsortavx2_##s
#endif

/* Namespace all internal symbols to avoid link collisions across SUPERCOP. */
#define TTSORT_SUPERCOP_ONLY 1
#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)

#define ttsort_avx2_int32             CRYPTO_NAMESPACE(avx2_int32)
#define ttsort_avx2_int32_down        CRYPTO_NAMESPACE(avx2_int32_down)
#define ttsort_avx2_uint32            CRYPTO_NAMESPACE(avx2_uint32)
#define ttsort_avx2_uint32_down       CRYPTO_NAMESPACE(avx2_uint32_down)
#define ttsort_avx2_float32           CRYPTO_NAMESPACE(avx2_float32)
#define ttsort_avx2_float32_down      CRYPTO_NAMESPACE(avx2_float32_down)
#define ttsort_avx2_int64             CRYPTO_NAMESPACE(avx2_int64)
#define ttsort_avx2_int64_down        CRYPTO_NAMESPACE(avx2_int64_down)
#define ttsort_avx2_uint64            CRYPTO_NAMESPACE(avx2_uint64)
#define ttsort_avx2_uint64_down       CRYPTO_NAMESPACE(avx2_uint64_down)
#define ttsort_avx2_float64           CRYPTO_NAMESPACE(avx2_float64)
#define ttsort_avx2_float64_down      CRYPTO_NAMESPACE(avx2_float64_down)

#include "ttsort_backend.inc"

volatile uint32_t ttsort_optblocker_32 = 0;
volatile uint64_t ttsort_optblocker_64 = 0;

void crypto_sort(void *array, long long n) {
    ttsort_avx2_uint32((uint32_t *)array, n);
}
