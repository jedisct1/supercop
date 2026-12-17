/*
 * ttsort (uint32/ttsortportable) - Fast, formally verified constant-time SIMD sort.
 * https://github.com/sortforge/ttsort (MIT OR Apache-2.0)
 */

#include "crypto_sort.h"

#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_uint32_ttsortportable_##s
#endif

/* Namespace all internal symbols to avoid link collisions across SUPERCOP. */
#define TTSORT_SUPERCOP_ONLY 1
#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)

#define ttsort_portable_int32             CRYPTO_NAMESPACE(portable_int32)
#define ttsort_portable_int32_down        CRYPTO_NAMESPACE(portable_int32_down)
#define ttsort_portable_uint32            CRYPTO_NAMESPACE(portable_uint32)
#define ttsort_portable_uint32_down       CRYPTO_NAMESPACE(portable_uint32_down)
#define ttsort_portable_float32           CRYPTO_NAMESPACE(portable_float32)
#define ttsort_portable_float32_down      CRYPTO_NAMESPACE(portable_float32_down)
#define ttsort_portable_int64             CRYPTO_NAMESPACE(portable_int64)
#define ttsort_portable_int64_down        CRYPTO_NAMESPACE(portable_int64_down)
#define ttsort_portable_uint64            CRYPTO_NAMESPACE(portable_uint64)
#define ttsort_portable_uint64_down       CRYPTO_NAMESPACE(portable_uint64_down)
#define ttsort_portable_float64           CRYPTO_NAMESPACE(portable_float64)
#define ttsort_portable_float64_down      CRYPTO_NAMESPACE(portable_float64_down)

#include "ttsort_backend.inc"

volatile uint32_t ttsort_optblocker_32 = 0;
volatile uint64_t ttsort_optblocker_64 = 0;

void crypto_sort(void *array, long long n) {
    ttsort_portable_uint32((uint32_t *)array, n);
}
