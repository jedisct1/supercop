/* AVX2 small-N companion TU for ttsort (uint32/ttsortavx512). */
#if !defined(__AVX2__) || !defined(__AVX512F__) || !defined(__AVX512VL__) || !defined(__AVX512DQ__)
#error "ttsortavx512 requires AVX2 + AVX-512F + AVX-512VL + AVX-512DQ"
#endif
#include "crypto_sort.h"
#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_uint32_ttsortavx512_##s
#endif
#define TTSORT_SUPERCOP_ONLY 1
#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)
#define TTSORT_ENABLE_AVX2 1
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
#include "ttsort_avx2.inc"
