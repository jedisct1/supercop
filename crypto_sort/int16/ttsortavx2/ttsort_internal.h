/* Internal declarations and shared constant-time helpers for ttsort. */
#ifndef TTSORT_INTERNAL_H
#define TTSORT_INTERNAL_H

#include "ttsort.h"
#include <limits.h>
#include <stddef.h>
#ifndef TTSORT_NO_MALLOC
#include <stdlib.h>
#endif
#include <string.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif

#ifndef TTSORT_MAX_STACK_BYTES
#ifdef TTSORT_NO_MALLOC
#define TTSORT_MAX_STACK_BYTES 4096
#else
#define TTSORT_MAX_STACK_BYTES 32768
#endif
#endif

#if defined(__GNUC__) && !defined(__clang__)
#define TTSORT_NOINLINE __attribute__((noinline, noclone))
#define TTSORT_ALIGN64  __attribute__((aligned(64)))
#define TTSORT_INTERNAL __attribute__((visibility("hidden")))
#elif defined(__clang__)
#define TTSORT_NOINLINE __attribute__((noinline))
#define TTSORT_ALIGN64  __attribute__((aligned(64)))
#define TTSORT_INTERNAL __attribute__((visibility("hidden")))
#elif defined(_MSC_VER)
#define TTSORT_NOINLINE __declspec(noinline)
#define TTSORT_ALIGN64  __declspec(align(64))
#define TTSORT_INTERNAL
#else
#define TTSORT_NOINLINE
#define TTSORT_ALIGN64
#define TTSORT_INTERNAL
#endif

#if defined(__clang__)
#define TTSORT_NOVEC _Pragma("clang loop vectorize(disable) interleave(disable)")
#else
#define TTSORT_NOVEC
#endif

TTSORT_INTERNAL extern volatile uint32_t ttsort_optblocker_32;
TTSORT_INTERNAL extern volatile uint64_t ttsort_optblocker_64;

static inline void ttsort_secure_zero(void *ptr, size_t n) {
    if (!ptr || n == 0u) return;
#if defined(__GNUC__) || defined(__clang__)
    __builtin_memset(ptr, 0, n);
    __asm__ volatile("" : : "r"(ptr) : "memory");
#else
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    for (size_t i = 0; i < n; i++) p[i] = 0u;
#endif
}

static inline void *ttsort_alloc(long long count, size_t elem_size) {
#ifdef TTSORT_NO_MALLOC
    (void)count;
    (void)elem_size;
    return NULL;
#else
    if (count <= 0 || elem_size == 0u ||
        (uint64_t)count > (uint64_t)(SIZE_MAX / elem_size)) {
        return NULL;
    }
    return malloc((size_t)count * elem_size);
#endif
}

static inline void ttsort_free(void *ptr) {
#ifdef TTSORT_NO_MALLOC
    (void)ptr;
#else
    free(ptr);
#endif
}

static inline void ttsort_free_zero(void *ptr, size_t n) {
    if (!ptr) return;
    ttsort_secure_zero(ptr, n);
    ttsort_free(ptr);
}

static inline void *ttsort_align8_scratch(void *scratch, size_t scratch_bytes,
                                          size_t *avail_out) {
    if (!scratch || scratch_bytes == 0u) {
        *avail_out = 0u;
        return NULL;
    }
    size_t pad = (size_t)((0u - (uintptr_t)scratch) & 7u);
    if (pad >= scratch_bytes) {
        *avail_out = 0u;
        return NULL;
    }
    *avail_out = scratch_bytes - pad;
    return (void *)((uint8_t *)scratch + pad);
}

static inline int ttsort_ctz64(uint64_t v) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_ctzll(v);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_AMD64) || defined(_M_ARM64))
    unsigned long idx = 0;
    _BitScanForward64(&idx, v);
    return (int)idx;
#else
    int c = 0;
    while (c < 63 && ((v >> c) & 1ULL) == 0ULL) c++;
    return c;
#endif
}

static inline uint32_t ttsort_ct_norm_mark(uint8_t m) {
    uint32_t v = (uint32_t)m;
    return (((v | (0u - v)) >> 31) & 1u) ^ (ttsort_optblocker_32 & 1u);
}

static inline uint64_t ttsort_ct_lt_u64(uint64_t a, uint64_t b) {
    uint64_t ob = ttsort_optblocker_64;
    uint64_t aa = a ^ ob;
    uint64_t d = aa - b;
    uint64_t hi = (~aa & b) | (~(aa ^ b) & (d ^ ob));
    return ((hi ^ ob) >> 63) & 1ULL;
}

static inline uint64_t ttsort_ct_ge_u64(uint64_t a, uint64_t b) {
    return 1ULL ^ ttsort_ct_lt_u64(a, b);
}

static inline uint64_t ttsort_mulhi64(uint64_t a, uint64_t b, uint64_t *lo_out) {
    uint64_t a_lo = (uint32_t)a, a_hi = a >> 32;
    uint64_t b_lo = (uint32_t)b, b_hi = b >> 32;
    uint64_t p0 = a_lo * b_lo;
    uint64_t p1 = a_lo * b_hi;
    uint64_t p2 = a_hi * b_lo;
    uint64_t p3 = a_hi * b_hi;
    uint64_t mid = (p0 >> 32) + (uint32_t)p1 + (uint32_t)p2;
    uint64_t hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    if (lo_out) *lo_out = (mid << 32) | (uint32_t)p0;
    return hi;
}

static inline size_t ttsort_checked_mul_size(uint64_t a, uint64_t b) {
    uint64_t lo = 0ULL;
    if (ttsort_mulhi64(a, b, &lo) != 0ULL || lo > (uint64_t)SIZE_MAX) return 0u;
    return (size_t)lo;
}

/* Compile-time layout assertions for type-punned IEEE-754 and 128-bit structs. */
typedef char ttsort_assert_f32_size[sizeof(float) == 4u ? 1 : -1];
typedef char ttsort_assert_f64_size[sizeof(double) == 8u ? 1 : -1];
typedef char ttsort_assert_u128_size[sizeof(ttsort_u128_t) == 16u ? 1 : -1];
typedef char ttsort_assert_i128_size[sizeof(ttsort_i128_t) == 16u ? 1 : -1];
typedef char ttsort_assert_u128_hi_off[offsetof(ttsort_u128_t, hi) == 8u ? 1 : -1];
typedef char ttsort_assert_i128_hi_off[offsetof(ttsort_i128_t, hi) == 8u ? 1 : -1];

static inline uint32_t ttsort_flip_f32_u32(uint32_t u) {
    uint32_t mask = (0u - (u >> 31)) ^ ttsort_optblocker_32;
    return u ^ (mask >> 1);
}

static inline uint64_t ttsort_flip_f64_u64(uint64_t u) {
    uint64_t mask = (0ULL - (u >> 63)) ^ ttsort_optblocker_64;
    return u ^ (mask >> 1);
}

static inline uint32_t ttsort_f32_to_ord_u32(float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    uint32_t mask = (0u - (u >> 31)) ^ ttsort_optblocker_32;
    return u ^ (mask | 0x80000000u);
}

static inline float ttsort_ord_u32_to_f32(uint32_t o) {
    uint32_t mask = ((o >> 31) - 1u) ^ ttsort_optblocker_32;
    uint32_t u = o ^ (mask | 0x80000000u);
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

static inline double ttsort_ord_u64_to_f64(uint64_t o) {
    uint64_t mask = ((o >> 63) - 1ULL) ^ ttsort_optblocker_64;
    uint64_t u = o ^ (mask | 0x8000000000000000ULL);
    double d;
    memcpy(&d, &u, sizeof d);
    return d;
}

static inline void ttsort_ct_minmax16(int16_t *pa, int16_t *pb) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    int32_t a = *pa, b = *pb, t = a;
    __asm__("cmp %2, %0\n\tcmovg %2, %0\n\tcmovg %1, %2"
            : "+r"(a), "+r"(t), "+r"(b)
            :
            : "cc");
    *pa = (int16_t)a;
    *pb = (int16_t)b;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    int32_t a = *pa, b = *pb, lo, hi;
    __asm__("cmp %w2, %w3\n\tcsel %w0, %w2, %w3, le\n\tcsel %w1, %w3, %w2, le"
            : "=&r"(lo), "=&r"(hi)
            : "r"(a), "r"(b)
            : "cc");
    *pa = (int16_t)lo;
    *pb = (int16_t)hi;
#else
    uint32_t ua = (uint16_t)*pa;
    uint32_t ub = (uint16_t)*pb;
    uint32_t sa = ua ^ 0x8000u;
    uint32_t sb = ub ^ 0x8000u;
    uint32_t borrow = (sb - sa) >> 31;
    uint32_t mask = (0u - borrow) ^ ttsort_optblocker_32;
    uint32_t sw = (ua ^ ub) & mask;
    *pa = (int16_t)(uint16_t)(ua ^ sw);
    *pb = (int16_t)(uint16_t)(ub ^ sw);
#endif
}

static inline void ttsort_ct_minmax128_s(int64_t *a_lo, int64_t *a_hi,
                                         int64_t *b_lo, int64_t *b_hi) {
    uint64_t aha = (uint64_t)*a_hi ^ 0x8000000000000000ULL;
    uint64_t bhb = (uint64_t)*b_hi ^ 0x8000000000000000ULL;
    uint64_t ala = (uint64_t)*a_lo ^ 0x8000000000000000ULL;
    uint64_t blb = (uint64_t)*b_lo ^ 0x8000000000000000ULL;
    uint64_t hi_gt = ttsort_ct_lt_u64(bhb, aha);
    uint64_t hi_eq = 1ULL ^ hi_gt ^ ttsort_ct_lt_u64(aha, bhb);
    uint64_t lo_gt = ttsort_ct_lt_u64(blb, ala);
    uint64_t sw = hi_gt | (hi_eq & lo_gt);
    uint64_t mask = (0ULL - sw) ^ ttsort_optblocker_64;
    uint64_t dhi = ((uint64_t)*a_hi ^ (uint64_t)*b_hi) & mask;
    uint64_t dlo = ((uint64_t)*a_lo ^ (uint64_t)*b_lo) & mask;
    *a_hi = (int64_t)((uint64_t)*a_hi ^ dhi);
    *b_hi = (int64_t)((uint64_t)*b_hi ^ dhi);
    *a_lo = (int64_t)((uint64_t)*a_lo ^ dlo);
    *b_lo = (int64_t)((uint64_t)*b_lo ^ dlo);
}

static inline void ttsort_ct_minmax_kv32(int32_t *ka, uint32_t *va, int32_t *kb, uint32_t *vb) {
    uint32_t uka = (uint32_t)*ka, ukb = (uint32_t)*kb;
    uint32_t sa = uka ^ 0x80000000u, sb = ukb ^ 0x80000000u;
    uint32_t borrow = (uint32_t)(((uint64_t)sb - (uint64_t)sa) >> 63);
    uint32_t m32 = (0u - borrow) ^ ttsort_optblocker_32;
    uint32_t swk = (uka ^ ukb) & m32;
    uint32_t swv = (*va ^ *vb) & m32;
    *ka = (int32_t)(uka ^ swk);
    *kb = (int32_t)(ukb ^ swk);
    *va ^= swv;
    *vb ^= swv;
}

static inline void ttsort_ct_minmax_kv64(int64_t *ka, uint64_t *va, int64_t *kb, uint64_t *vb) {
    uint64_t uka = (uint64_t)*ka, ukb = (uint64_t)*kb;
    uint64_t sa = uka ^ 0x8000000000000000ULL, sb = ukb ^ 0x8000000000000000ULL;
    uint64_t borrow = ttsort_ct_lt_u64(sb, sa);
    uint64_t mask = (0ULL - borrow) ^ ttsort_optblocker_64;
    uint64_t swk = (uka ^ ukb) & mask;
    uint64_t swv = (*va ^ *vb) & mask;
    *ka = (int64_t)(uka ^ swk);
    *kb = (int64_t)(ukb ^ swk);
    *va ^= swv;
    *vb ^= swv;
}

static inline void ttsort_ct_minmax_kv32_64(int32_t *ka, uint64_t *va, int32_t *kb, uint64_t *vb) {
    uint32_t uka = (uint32_t)*ka, ukb = (uint32_t)*kb;
    uint32_t sa = uka ^ 0x80000000u, sb = ukb ^ 0x80000000u;
    uint64_t borrow = ((uint64_t)sb - (uint64_t)sa) >> 63;
    uint64_t m64 = (0ULL - borrow) ^ ttsort_optblocker_64;
    uint32_t m32 = (uint32_t)m64;
    uint32_t swk = (uka ^ ukb) & m32;
    uint64_t swv = (*va ^ *vb) & m64;
    *ka = (int32_t)(uka ^ swk);
    *kb = (int32_t)(ukb ^ swk);
    *va ^= swv;
    *vb ^= swv;
}

static inline void ttsort_ct_minmax32(int32_t *pa, int32_t *pb) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    int32_t a = *pa, b = *pb, t = a;
    __asm__("cmp %2, %0\n\tcmovg %2, %0\n\tcmovg %1, %2"
            : "+r"(a), "+r"(t), "+r"(b)
            :
            : "cc");
    *pa = a;
    *pb = b;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    int32_t a = *pa, b = *pb, lo, hi;
    __asm__("cmp %w2, %w3\n\tcsel %w0, %w2, %w3, le\n\tcsel %w1, %w3, %w2, le"
            : "=&r"(lo), "=&r"(hi)
            : "r"(a), "r"(b)
            : "cc");
    *pa = lo;
    *pb = hi;
#else
    uint32_t ua = (uint32_t)*pa;
    uint32_t ub = (uint32_t)*pb;
    uint32_t sa = ua ^ 0x80000000u;
    uint32_t sb = ub ^ 0x80000000u;
    uint32_t borrow = (uint32_t)(((uint64_t)sb - (uint64_t)sa) >> 63);
    uint32_t mask = (0u - borrow) ^ ttsort_optblocker_32;
    uint32_t sw = (ua ^ ub) & mask;
    *pa = (int32_t)(ua ^ sw);
    *pb = (int32_t)(ub ^ sw);
#endif
}

static inline void ttsort_ct_minmax64(int64_t *pa, int64_t *pb) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    int64_t a = *pa, b = *pb, t = a;
    __asm__("cmp %2, %0\n\tcmovg %2, %0\n\tcmovg %1, %2"
            : "+r"(a), "+r"(t), "+r"(b)
            :
            : "cc");
    *pa = a;
    *pb = b;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    int64_t a = *pa, b = *pb, lo, hi;
    __asm__("cmp %2, %3\n\tcsel %0, %2, %3, le\n\tcsel %1, %3, %2, le"
            : "=&r"(lo), "=&r"(hi)
            : "r"(a), "r"(b)
            : "cc");
    *pa = lo;
    *pb = hi;
#else
    uint64_t ua = (uint64_t)*pa;
    uint64_t ub = (uint64_t)*pb;
    uint64_t sa = ua ^ 0x8000000000000000ULL;
    uint64_t sb = ub ^ 0x8000000000000000ULL;
    uint64_t borrow = ttsort_ct_lt_u64(sb, sa);
    uint64_t mask = (0ULL - borrow) ^ ttsort_optblocker_64;
    uint64_t sw = (ua ^ ub) & mask;
    *pa = (int64_t)(ua ^ sw);
    *pb = (int64_t)(ub ^ sw);
#endif
}

static inline void ttsort_flip_f32_scalar(float *x, long long start, long long n) {
    TTSORT_NOVEC
    for (long long i = start; i < n; i++) {
        uint32_t u;
        memcpy(&u, &x[i], sizeof u);
        u = ttsort_flip_f32_u32(u);
        memcpy(&x[i], &u, sizeof u);
    }
}

static inline void ttsort_flip_f64_scalar(double *x, long long start, long long n) {
    TTSORT_NOVEC
    for (long long i = start; i < n; i++) {
        uint64_t u;
        memcpy(&u, &x[i], sizeof u);
        u = ttsort_flip_f64_u64(u);
        memcpy(&x[i], &u, sizeof u);
    }
}

#define TTSORT_DEF_SMALL(NAME, TY, MM) \
static inline void NAME(TY *x, long long n) { \
    if (n <= 1) return; \
    if (n == 2) { MM(&x[0], &x[1]); return; } \
    if (n == 3) { MM(&x[1], &x[2]); MM(&x[0], &x[2]); MM(&x[0], &x[1]); return; } \
    if (n == 4) { \
        MM(&x[0], &x[1]); MM(&x[2], &x[3]); \
        MM(&x[0], &x[2]); MM(&x[1], &x[3]); MM(&x[1], &x[2]); \
        return; \
    } \
    if (n == 5) { \
        MM(&x[0], &x[1]); MM(&x[3], &x[4]); MM(&x[2], &x[4]); \
        MM(&x[2], &x[3]); MM(&x[1], &x[4]); MM(&x[0], &x[3]); \
        MM(&x[0], &x[2]); MM(&x[1], &x[3]); MM(&x[1], &x[2]); \
        return; \
    } \
    if (n == 6) { \
        MM(&x[1], &x[2]); MM(&x[4], &x[5]); MM(&x[0], &x[2]); \
        MM(&x[3], &x[5]); MM(&x[0], &x[1]); MM(&x[3], &x[4]); \
        MM(&x[2], &x[5]); MM(&x[0], &x[3]); MM(&x[1], &x[4]); \
        MM(&x[2], &x[4]); MM(&x[1], &x[3]); MM(&x[2], &x[3]); \
        return; \
    } \
    MM(&x[1], &x[2]); MM(&x[3], &x[4]); MM(&x[5], &x[6]); \
    MM(&x[0], &x[2]); MM(&x[3], &x[5]); MM(&x[4], &x[6]); \
    MM(&x[0], &x[1]); MM(&x[4], &x[5]); MM(&x[2], &x[6]); \
    MM(&x[0], &x[4]); MM(&x[1], &x[5]); MM(&x[0], &x[3]); \
    MM(&x[2], &x[5]); MM(&x[1], &x[3]); MM(&x[2], &x[4]); \
    MM(&x[2], &x[3]); \
}

TTSORT_DEF_SMALL(ttsort_sort_small32, int32_t, ttsort_ct_minmax32)
TTSORT_DEF_SMALL(ttsort_sort_small64, int64_t, ttsort_ct_minmax64)
#undef TTSORT_DEF_SMALL

#define TTSORT_DECL_BACKEND(B) \
    TTSORT_INTERNAL void ttsort_##B##_int16(int16_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int16_down(int16_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint16(uint16_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint16_down(uint16_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int32(int32_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int32_down(int32_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint32(uint32_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint32_down(uint32_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_float32(float *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_float32_down(float *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int64(int64_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int64_down(int64_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint64(uint64_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint64_down(uint64_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_float64(double *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_float64_down(double *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint128(ttsort_u128_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_uint128_down(ttsort_u128_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int128(ttsort_i128_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int128_down(ttsort_i128_t *x, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_int32_topk(const int32_t *x, long long n, long long k, int32_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_int32_topk_largest(const int32_t *x, long long n, long long k, int32_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_uint32_topk(const uint32_t *x, long long n, long long k, uint32_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_uint32_topk_largest(const uint32_t *x, long long n, long long k, uint32_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_float32_topk(const float *x, long long n, long long k, float *out); \
    TTSORT_INTERNAL void ttsort_##B##_float32_topk_largest(const float *x, long long n, long long k, float *out); \
    TTSORT_INTERNAL void ttsort_##B##_int64_topk(const int64_t *x, long long n, long long k, int64_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_int64_topk_largest(const int64_t *x, long long n, long long k, int64_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_uint64_topk(const uint64_t *x, long long n, long long k, uint64_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_uint64_topk_largest(const uint64_t *x, long long n, long long k, uint64_t *out); \
    TTSORT_INTERNAL void ttsort_##B##_float64_topk(const double *x, long long n, long long k, double *out); \
    TTSORT_INTERNAL void ttsort_##B##_float64_topk_largest(const double *x, long long n, long long k, double *out); \
    TTSORT_INTERNAL long long ttsort_##B##_compact_u32(uint32_t *x, const uint8_t *marks, long long n); \
    TTSORT_INTERNAL long long ttsort_##B##_compact_u64(uint64_t *x, const uint8_t *marks, long long n); \
    TTSORT_INTERNAL long long ttsort_##B##_compact_bytes(void *buf, const uint8_t *marks, long long n, size_t elem_bytes); \
    TTSORT_INTERNAL int16_t  ttsort_##B##_int16_select(const int16_t *x, long long n, long long k); \
    TTSORT_INTERNAL uint16_t ttsort_##B##_uint16_select(const uint16_t *x, long long n, long long k); \
    TTSORT_INTERNAL int32_t  ttsort_##B##_int32_select(const int32_t *x, long long n, long long k); \
    TTSORT_INTERNAL uint32_t ttsort_##B##_uint32_select(const uint32_t *x, long long n, long long k); \
    TTSORT_INTERNAL float    ttsort_##B##_float32_select(const float *x, long long n, long long k); \
    TTSORT_INTERNAL int64_t  ttsort_##B##_int64_select(const int64_t *x, long long n, long long k); \
    TTSORT_INTERNAL uint64_t ttsort_##B##_uint64_select(const uint64_t *x, long long n, long long k); \
    TTSORT_INTERNAL double   ttsort_##B##_float64_select(const double *x, long long n, long long k); \
    TTSORT_INTERNAL void ttsort_##B##_kv_i32_u32(int32_t *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_i32_u32_down(int32_t *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_u32_u32(uint32_t *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_u32_u32_down(uint32_t *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f32_u32(float *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f32_u32_down(float *keys, uint32_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_i64_u64(int64_t *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_i64_u64_down(int64_t *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_u64_u64(uint64_t *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_u64_u64_down(uint64_t *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f32_u64(float *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f32_u64_down(float *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f64_u64(double *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_kv_f64_u64_down(double *keys, uint64_t *vals, long long n); \
    TTSORT_INTERNAL void ttsort_##B##_topk_kv_f32_u32(const float *keys, const uint32_t *vals, long long n, long long k, \
                                                      float *out_keys, uint32_t *out_vals, int largest, \
                                                      void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_topk_kv_f32_u64(const float *keys, const uint64_t *vals, long long n, long long k, \
                                                      float *out_keys, uint64_t *out_vals, int largest, \
                                                      void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_topk_kv_u64_u64(const uint64_t *keys, const uint64_t *vals, long long n, long long k, \
                                                      uint64_t *out_keys, uint64_t *out_vals, int largest, \
                                                      void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_topk_kv_f64_u64(const double *keys, const uint64_t *vals, long long n, long long k, \
                                                      double *out_keys, uint64_t *out_vals, int largest, \
                                                      void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_topk_kv_i32_u32(const int32_t *keys, const uint32_t *vals, long long n, long long k, \
                                                      int32_t *out_keys, uint32_t *out_vals, int largest, \
                                                      void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_i32(const int32_t *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_u32(const uint32_t *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_f32(const float *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_i64(const int64_t *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_u64(const uint64_t *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argtopk_f64(const double *keys, long long n, long long k, \
                                                  uint64_t *out_idx, int largest, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_i32(const int32_t *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_u32(const uint32_t *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_f32(const float *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_i64(const int64_t *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_u64(const uint64_t *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes); \
    TTSORT_INTERNAL void ttsort_##B##_argsort_f64(const double *keys, long long n, uint64_t *out_idx, \
                                                  int descending, void *scratch, size_t scratch_bytes)

TTSORT_DECL_BACKEND(portable);
#ifdef TTSORT_ENABLE_AVX2
TTSORT_DECL_BACKEND(avx2);
#endif
#ifdef TTSORT_ENABLE_AVX512
TTSORT_DECL_BACKEND(avx512);
#endif
#ifdef TTSORT_ENABLE_NEON
TTSORT_DECL_BACKEND(neon);
#endif

#endif /* TTSORT_INTERNAL_H */
