/*
 * Portable C99 fallback backend.
 * Uses Batcher odd-even merge-exchange with branchless compare-exchange
 * and a volatile barrier to stop compilers from reintroducing branches.
 */
#include "ttsort_internal.h"

TTSORT_INTERNAL volatile uint32_t ttsort_optblocker_32;
TTSORT_INTERNAL volatile uint64_t ttsort_optblocker_64;

static inline void ct_reverse_i32(int32_t *x, long long n) {
    for (long long i = 0, j = n - 1; i < j; i++, j--) {
        int32_t t = x[i]; x[i] = x[j]; x[j] = t;
    }
}

static inline void ct_reverse_i64(int64_t *x, long long n) {
    for (long long i = 0, j = n - 1; i < j; i++, j--) {
        int64_t t = x[i]; x[i] = x[j]; x[j] = t;
    }
}

void ttsort_portable_int32(int32_t *x, long long n) {
    if (n < 2) return;
    long long top = 1;
    while (top < n - top) top += top;
    for (long long p = top; p > 0; p >>= 1) {
        long long q = top, r = 0, d = p;
        for (;;) {
            for (long long i = 0; i < n - d; ++i) {
                if ((i & p) == r) ttsort_ct_minmax32(&x[i], &x[i + d]);
            }
            if (q == p) break;
            d = q - p; q >>= 1; r = p;
        }
    }
}
void ttsort_portable_int32_down(int32_t *x, long long n) {
    if (n < 2) return;
    ttsort_portable_int32(x, n); ct_reverse_i32(x, n);
}
void ttsort_portable_uint32(uint32_t *x, long long n) {
    if (n < 2) return;
    for (long long i = 0; i < n; i++) x[i] ^= 0x80000000u;
    ttsort_portable_int32((int32_t *)x, n);
    for (long long i = 0; i < n; i++) x[i] ^= 0x80000000u;
}
void ttsort_portable_uint32_down(uint32_t *x, long long n) {
    if (n < 2) return;
    ttsort_portable_uint32(x, n); ct_reverse_i32((int32_t *)x, n);
}
void ttsort_portable_float32(float *x, long long n) {
    if (n < 2) return;
    ttsort_flip_f32_scalar(x, 0, n);
    ttsort_portable_int32((int32_t *)x, n);
    ttsort_flip_f32_scalar(x, 0, n);
}
void ttsort_portable_float32_down(float *x, long long n) {
    if (n < 2) return;
    ttsort_portable_float32(x, n); ct_reverse_i32((int32_t *)x, n);
}

void ttsort_portable_int64(int64_t *x, long long n) {
    if (n < 2) return;
    long long top = 1;
    while (top < n - top) top += top;
    for (long long p = top; p > 0; p >>= 1) {
        long long q = top, r = 0, d = p;
        for (;;) {
            for (long long i = 0; i < n - d; ++i) {
                if ((i & p) == r) ttsort_ct_minmax64(&x[i], &x[i + d]);
            }
            if (q == p) break;
            d = q - p; q >>= 1; r = p;
        }
    }
}
void ttsort_portable_int64_down(int64_t *x, long long n) {
    if (n < 2) return;
    ttsort_portable_int64(x, n); ct_reverse_i64(x, n);
}
void ttsort_portable_uint64(uint64_t *x, long long n) {
    if (n < 2) return;
    for (long long i = 0; i < n; i++) x[i] ^= 0x8000000000000000ULL;
    ttsort_portable_int64((int64_t *)x, n);
    for (long long i = 0; i < n; i++) x[i] ^= 0x8000000000000000ULL;
}
void ttsort_portable_uint64_down(uint64_t *x, long long n) {
    if (n < 2) return;
    ttsort_portable_uint64(x, n); ct_reverse_i64((int64_t *)x, n);
}
void ttsort_portable_float64(double *x, long long n) {
    if (n < 2) return;
    ttsort_flip_f64_scalar(x, 0, n);
    ttsort_portable_int64((int64_t *)x, n);
    ttsort_flip_f64_scalar(x, 0, n);
}
void ttsort_portable_float64_down(double *x, long long n) {
    if (n < 2) return;
    ttsort_portable_float64(x, n); ct_reverse_i64((int64_t *)x, n);
}

#ifndef TTSORT_SUPERCOP_ONLY
#define TOPK_FN             portable_topk_i32_impl
#define TOPK_TY             int32_t
#define TOPK_UTY            uint32_t
#define TOPK_MAX            INT32_MAX
#define TOPK_SCALAR_MM      ttsort_ct_minmax32
#define TOPK_SORT_FULL      ttsort_portable_int32
#define TOPK_SORT_POW2_ASC  ttsort_portable_int32(acc, B)
#define TOPK_SORT_POW2_DESC ttsort_portable_int32_down(blk, B)
#define TOPK_MERGE_POW2_ASC ttsort_portable_int32(acc, B)
#if TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    256
#else
#define TOPK_STACK_MAX_B    64
#endif
#define TOPK_MERGE_MIN      for (long long i = 0; i < B; i++) ttsort_ct_minmax32(&acc[i], &blk[i]);
#define TOPK_PUB_SMALL      ttsort_portable_int32_topk
#define TOPK_PUB_LARGE      ttsort_portable_int32_topk_largest
#define TOPK_PUB_U_SMALL    ttsort_portable_uint32_topk
#define TOPK_PUB_U_LARGE    ttsort_portable_uint32_topk_largest
#define TOPK_MASK_ZERO      0u
#define TOPK_MASK_ONES      0xFFFFFFFFu
#define TOPK_MASK_SIGN      0x80000000u
#define TOPK_MASK_SIGN_INV  0x7FFFFFFFu
#include "ttsort_topk.inc"

#define TOPK_FN             portable_topk_f32_impl
#define TOPK_TY             int32_t
#define TOPK_UTY            uint32_t
#define TOPK_FLOAT_TY       float
#define TOPK_SCALAR_FLIP    ttsort_flip_f32_u32
#define TOPK_MAX            INT32_MAX
#define TOPK_SCALAR_MM      ttsort_ct_minmax32
#define TOPK_SORT_FULL      ttsort_portable_int32
#define TOPK_SORT_POW2_ASC  ttsort_portable_int32(acc, B)
#define TOPK_SORT_POW2_DESC ttsort_portable_int32_down(blk, B)
#define TOPK_MERGE_POW2_ASC ttsort_portable_int32(acc, B)
#if TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    256
#else
#define TOPK_STACK_MAX_B    64
#endif
#define TOPK_MERGE_MIN      for (long long i = 0; i < B; i++) ttsort_ct_minmax32(&acc[i], &blk[i]);
#define TOPK_PUB_SMALL      ttsort_portable_float32_topk
#define TOPK_PUB_LARGE      ttsort_portable_float32_topk_largest
#define TOPK_MASK_ZERO      0u
#define TOPK_MASK_ONES      0xFFFFFFFFu
#include "ttsort_topk.inc"

#define TOPK_FN             portable_topk_i64_impl
#define TOPK_TY             int64_t
#define TOPK_UTY            uint64_t
#define TOPK_MAX            INT64_MAX
#define TOPK_SCALAR_MM      ttsort_ct_minmax64
#define TOPK_SORT_FULL      ttsort_portable_int64
#define TOPK_SORT_POW2_ASC  ttsort_portable_int64(acc, B)
#define TOPK_SORT_POW2_DESC ttsort_portable_int64_down(blk, B)
#define TOPK_MERGE_POW2_ASC ttsort_portable_int64(acc, B)
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    256
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    128
#else
#define TOPK_STACK_MAX_B    32
#endif
#define TOPK_MERGE_MIN      for (long long i = 0; i < B; i++) ttsort_ct_minmax64(&acc[i], &blk[i]);
#define TOPK_PUB_SMALL      ttsort_portable_int64_topk
#define TOPK_PUB_LARGE      ttsort_portable_int64_topk_largest
#define TOPK_PUB_U_SMALL    ttsort_portable_uint64_topk
#define TOPK_PUB_U_LARGE    ttsort_portable_uint64_topk_largest
#define TOPK_MASK_ZERO      0ULL
#define TOPK_MASK_ONES      0xFFFFFFFFFFFFFFFFULL
#define TOPK_MASK_SIGN      0x8000000000000000ULL
#define TOPK_MASK_SIGN_INV  0x7FFFFFFFFFFFFFFFULL
#include "ttsort_topk.inc"

#define TOPK_FN             portable_topk_f64_impl
#define TOPK_TY             int64_t
#define TOPK_UTY            uint64_t
#define TOPK_FLOAT_TY       double
#define TOPK_SCALAR_FLIP    ttsort_flip_f64_u64
#define TOPK_MAX            INT64_MAX
#define TOPK_SCALAR_MM      ttsort_ct_minmax64
#define TOPK_SORT_FULL      ttsort_portable_int64
#define TOPK_SORT_POW2_ASC  ttsort_portable_int64(acc, B)
#define TOPK_SORT_POW2_DESC ttsort_portable_int64_down(blk, B)
#define TOPK_MERGE_POW2_ASC ttsort_portable_int64(acc, B)
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    256
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    128
#else
#define TOPK_STACK_MAX_B    32
#endif
#define TOPK_MERGE_MIN      for (long long i = 0; i < B; i++) ttsort_ct_minmax64(&acc[i], &blk[i]);
#define TOPK_PUB_SMALL      ttsort_portable_float64_topk
#define TOPK_PUB_LARGE      ttsort_portable_float64_topk_largest
#define TOPK_MASK_ZERO      0ULL
#define TOPK_MASK_ONES      0xFFFFFFFFFFFFFFFFULL
#include "ttsort_topk.inc"

/* Oblivious tight compaction, O(N) select, in-place kv, topk_kv, argtopk, argsort, 16b & 128b. */
#define CMP_PFX     portable
#define CMP_BACKEND 1
#include "ttsort_compact.inc"

#define SEL_PFX     portable
#define SEL_BACKEND 1
#include "ttsort_select.inc"

#define KV_PFX        portable
#define KV_BACKEND    1
#define KV_SORT_INT64 ttsort_portable_int64
#include "ttsort_kv.inc"

#define S16_PFX     portable
#define S16_BACKEND 1
#include "ttsort_16.inc"

#define S128_PFX     portable
#define S128_BACKEND 1
#include "ttsort_128.inc"
#endif /* TTSORT_SUPERCOP_ONLY */

