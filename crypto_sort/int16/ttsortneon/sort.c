/*
 * ttsort (int16/ttsortneon) - Fast, formally verified constant-time SIMD sort.
 * https://github.com/sortforge/ttsort (MIT OR Apache-2.0)
 */
#if !defined(__aarch64__) && !defined(_M_ARM64)
#error "ttsortneon requires AArch64 NEON"
#endif
#include "crypto_sort.h"
#include <arm_neon.h>
#ifndef CRYPTO_NAMESPACE
#define CRYPTO_NAMESPACE(s) ttsort_sc_int16_ttsortneon_##s
#endif

#define ttsort_optblocker_32 CRYPTO_NAMESPACE(ob32)
#define ttsort_optblocker_64 CRYPTO_NAMESPACE(ob64)
#define ttsort_neon_int16       CRYPTO_NAMESPACE(neon_int16)
#define ttsort_neon_int16_down  CRYPTO_NAMESPACE(neon_int16_down)
#define ttsort_neon_uint16      CRYPTO_NAMESPACE(neon_uint16)
#define ttsort_neon_uint16_down CRYPTO_NAMESPACE(neon_uint16_down)

#include "ttsort_internal.h"

volatile uint32_t ttsort_optblocker_32 = 0;
volatile uint64_t ttsort_optblocker_64 = 0;

#define S16_PFX neon
#define S16_BACKEND 4
#include "ttsort_16.inc"

void crypto_sort(void *array, long long n) {
    ttsort_neon_int16((int16_t *)array, n);
}
