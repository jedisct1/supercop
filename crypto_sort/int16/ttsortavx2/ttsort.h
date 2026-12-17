/*
 * ttsort.h - Fast, formally verified constant-time SIMD sort (v0.1.0).
 * https://github.com/sortforge/ttsort
 */
#ifndef TTSORT_H
#define TTSORT_H

#include <stddef.h>
#include <stdint.h>

#define TTSORT_VERSION_MAJOR 0
#define TTSORT_VERSION_MINOR 1
#define TTSORT_VERSION_PATCH 0

#ifndef TTSORT_API
#if defined(_WIN32) && defined(TTSORT_SHARED)
#ifdef TTSORT_BUILDING
#define TTSORT_API __declspec(dllexport)
#else
#define TTSORT_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define TTSORT_API __attribute__((visibility("default")))
#else
#define TTSORT_API
#endif
#endif

#ifndef TTSORT_RESTRICT
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#define TTSORT_RESTRICT restrict
#elif defined(__GNUC__) || defined(__clang__) || defined(_MSC_VER)
#define TTSORT_RESTRICT __restrict
#else
#define TTSORT_RESTRICT
#endif
#endif

/* Element stride passed to ttsort_topk_scratch_bytes for topk_kv and argtopk. */
#define TTSORT_TOPK_KV_32_32_ELEM_BYTES 8u
#define TTSORT_TOPK_KV_64_ELEM_BYTES    16u

#ifdef __cplusplus
extern "C" {
#endif

/* Active backend name: avx512, avx2, neon, or portable. */
TTSORT_API const char *ttsort_backend_name(void);

/*
 * Strict C99 portable 128-bit value types (little-endian word order: lo then hi).
 * Avoids non-standard GNU __int128 for -Wpedantic / MSVC compatibility.
 */
typedef struct {
    uint64_t lo;
    uint64_t hi;
} ttsort_u128_t;

typedef struct {
    uint64_t lo;
    int64_t  hi;
} ttsort_i128_t;

/*
 * Constant-time in-place sort, ascending and descending.
 * Floats follow IEEE 754 totalOrder (-NaN < -Inf < -0.0 < +0.0 < +Inf < +NaN).
 * No-op when n <= 1.
 */
TTSORT_API void ttsort_int16(int16_t *x, long long n);
TTSORT_API void ttsort_int16_down(int16_t *x, long long n);
TTSORT_API void ttsort_uint16(uint16_t *x, long long n);
TTSORT_API void ttsort_uint16_down(uint16_t *x, long long n);

TTSORT_API void ttsort_int32(int32_t *x, long long n);
TTSORT_API void ttsort_int32_down(int32_t *x, long long n);
TTSORT_API void ttsort_uint32(uint32_t *x, long long n);
TTSORT_API void ttsort_uint32_down(uint32_t *x, long long n);
TTSORT_API void ttsort_float32(float *x, long long n);
TTSORT_API void ttsort_float32_down(float *x, long long n);

TTSORT_API void ttsort_int64(int64_t *x, long long n);
TTSORT_API void ttsort_int64_down(int64_t *x, long long n);
TTSORT_API void ttsort_uint64(uint64_t *x, long long n);
TTSORT_API void ttsort_uint64_down(uint64_t *x, long long n);
TTSORT_API void ttsort_float64(double *x, long long n);
TTSORT_API void ttsort_float64_down(double *x, long long n);

TTSORT_API void ttsort_uint128(ttsort_u128_t *x, long long n);
TTSORT_API void ttsort_uint128_down(ttsort_u128_t *x, long long n);
TTSORT_API void ttsort_int128(ttsort_i128_t *x, long long n);
TTSORT_API void ttsort_int128_down(ttsort_i128_t *x, long long n);

/*
 * Constant-time top-k selection into out[0..min(k,n)-1].
 * x and out must not overlap. topk writes ascending; topk_largest writes descending.
 */
TTSORT_API void ttsort_int32_topk(const int32_t *TTSORT_RESTRICT x, long long n,
                                  long long k, int32_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_int32_topk_largest(const int32_t *TTSORT_RESTRICT x, long long n,
                                          long long k, int32_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_uint32_topk(const uint32_t *TTSORT_RESTRICT x, long long n,
                                   long long k, uint32_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_uint32_topk_largest(const uint32_t *TTSORT_RESTRICT x, long long n,
                                           long long k, uint32_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_float32_topk(const float *TTSORT_RESTRICT x, long long n,
                                    long long k, float *TTSORT_RESTRICT out);
TTSORT_API void ttsort_float32_topk_largest(const float *TTSORT_RESTRICT x, long long n,
                                            long long k, float *TTSORT_RESTRICT out);
TTSORT_API void ttsort_int64_topk(const int64_t *TTSORT_RESTRICT x, long long n,
                                  long long k, int64_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_int64_topk_largest(const int64_t *TTSORT_RESTRICT x, long long n,
                                          long long k, int64_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_uint64_topk(const uint64_t *TTSORT_RESTRICT x, long long n,
                                   long long k, uint64_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_uint64_topk_largest(const uint64_t *TTSORT_RESTRICT x, long long n,
                                           long long k, uint64_t *TTSORT_RESTRICT out);
TTSORT_API void ttsort_float64_topk(const double *TTSORT_RESTRICT x, long long n,
                                    long long k, double *TTSORT_RESTRICT out);
TTSORT_API void ttsort_float64_topk_largest(const double *TTSORT_RESTRICT x, long long n,
                                            long long k, double *TTSORT_RESTRICT out);

/* Constant-time ascending and descending key-value sorts. keys and vals must not overlap. */
TTSORT_API void ttsort_kv_i32_u32(int32_t *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_i32_u32_down(int32_t *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_u32_u32(uint32_t *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_u32_u32_down(uint32_t *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f32_u32(float *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f32_u32_down(float *TTSORT_RESTRICT keys, uint32_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_i64_u64(int64_t *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_i64_u64_down(int64_t *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_u64_u64(uint64_t *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_u64_u64_down(uint64_t *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f32_u64(float *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f32_u64_down(float *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f64_u64(double *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);
TTSORT_API void ttsort_kv_f64_u64_down(double *TTSORT_RESTRICT keys, uint64_t *TTSORT_RESTRICT vals, long long n);

/*
 * Scratch size in bytes for zero-allocation topk_kv and argtopk (0 when k <= 32
 * or on size overflow; clamp k <= n before calling; includes 7 bytes of alignment
 * padding so any byte buffer suffices). Pass TTSORT_TOPK_KV_32_32_ELEM_BYTES for
 * f32_u32/i32_u32 and TTSORT_TOPK_KV_64_ELEM_BYTES for f32_u64/u64_u64/f64_u64
 * and argtopk.
 */
TTSORT_API size_t ttsort_topk_scratch_bytes(long long k, size_t elem_bytes);

/*
 * Constant-time top-k key-value selection into out_keys/out_vals[0..min(k,n)-1]
 * (ascending when largest == 0, descending when largest != 0; ties are unstable).
 * Inputs, outputs, and scratch must not overlap. Under TTSORT_NO_MALLOC, an
 * undersized or NULL scratch falls back to an O(n*k) in-place path. Scratch is
 * wiped before returning.
 */
TTSORT_API void ttsort_topk_kv_f32_u32(const float *TTSORT_RESTRICT keys,
                                       const uint32_t *TTSORT_RESTRICT vals,
                                       long long n, long long k,
                                       float *TTSORT_RESTRICT out_keys,
                                       uint32_t *TTSORT_RESTRICT out_vals,
                                       int largest, void *TTSORT_RESTRICT scratch,
                                       size_t scratch_bytes);
TTSORT_API void ttsort_topk_kv_f32_u64(const float *TTSORT_RESTRICT keys,
                                       const uint64_t *TTSORT_RESTRICT vals,
                                       long long n, long long k,
                                       float *TTSORT_RESTRICT out_keys,
                                       uint64_t *TTSORT_RESTRICT out_vals,
                                       int largest, void *TTSORT_RESTRICT scratch,
                                       size_t scratch_bytes);
TTSORT_API void ttsort_topk_kv_u64_u64(const uint64_t *TTSORT_RESTRICT keys,
                                       const uint64_t *TTSORT_RESTRICT vals,
                                       long long n, long long k,
                                       uint64_t *TTSORT_RESTRICT out_keys,
                                       uint64_t *TTSORT_RESTRICT out_vals,
                                       int largest, void *TTSORT_RESTRICT scratch,
                                       size_t scratch_bytes);
TTSORT_API void ttsort_topk_kv_f64_u64(const double *TTSORT_RESTRICT keys,
                                       const uint64_t *TTSORT_RESTRICT vals,
                                       long long n, long long k,
                                       double *TTSORT_RESTRICT out_keys,
                                       uint64_t *TTSORT_RESTRICT out_vals,
                                       int largest, void *TTSORT_RESTRICT scratch,
                                       size_t scratch_bytes);
TTSORT_API void ttsort_topk_kv_i32_u32(const int32_t *TTSORT_RESTRICT keys,
                                       const uint32_t *TTSORT_RESTRICT vals,
                                       long long n, long long k,
                                       int32_t *TTSORT_RESTRICT out_keys,
                                       uint32_t *TTSORT_RESTRICT out_vals,
                                       int largest, void *TTSORT_RESTRICT scratch,
                                       size_t scratch_bytes);

/*
 * Fused constant-time argtopk: synthesizes 0..n-1 indices in registers and
 * writes the indices of the min(k,n) smallest (largest == 0, ascending) or
 * largest (largest != 0, descending) keys into out_idx without mutating keys
 * (ties are unstable). keys, out_idx, and scratch must not overlap. Size
 * optional scratch with ttsort_topk_scratch_bytes(k, TTSORT_TOPK_KV_64_ELEM_BYTES).
 * Under TTSORT_NO_MALLOC, an undersized or NULL scratch falls back to an
 * O(n*k) constant-time in-place path. Scratch is wiped before returning.
 */
TTSORT_API void ttsort_argtopk_i32(const int32_t *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);
TTSORT_API void ttsort_argtopk_u32(const uint32_t *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);
TTSORT_API void ttsort_argtopk_f32(const float *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);
TTSORT_API void ttsort_argtopk_i64(const int64_t *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);
TTSORT_API void ttsort_argtopk_u64(const uint64_t *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);
TTSORT_API void ttsort_argtopk_f64(const double *TTSORT_RESTRICT keys,
                                   long long n, long long k,
                                   uint64_t *TTSORT_RESTRICT out_idx,
                                   int largest, void *TTSORT_RESTRICT scratch,
                                   size_t scratch_bytes);

/*
 * Scratch size in bytes for zero-allocation argsort (0 when n <= 1, includes
 * 7 bytes of alignment padding). Pass sizeof(key_t) as elem_bytes.
 */
TTSORT_API size_t ttsort_argsort_scratch_bytes(long long n, size_t elem_bytes);

/*
 * Constant-time argsort: writes permutation indices 0..n-1 into out_idx
 * ordering keys ascending (descending == 0) or descending (descending != 0)
 * without mutating keys (ties are unstable). keys, out_idx, and scratch must
 * not overlap. Under TTSORT_NO_MALLOC, an undersized or NULL scratch falls
 * back to an O(n^2) constant-time in-place path. Scratch is wiped before returning.
 */
TTSORT_API void ttsort_argsort_i32(const int32_t *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);
TTSORT_API void ttsort_argsort_u32(const uint32_t *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);
TTSORT_API void ttsort_argsort_f32(const float *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);
TTSORT_API void ttsort_argsort_i64(const int64_t *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);
TTSORT_API void ttsort_argsort_u64(const uint64_t *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);
TTSORT_API void ttsort_argsort_f64(const double *TTSORT_RESTRICT keys, long long n,
                                   uint64_t *TTSORT_RESTRICT out_idx, int descending,
                                   void *TTSORT_RESTRICT scratch, size_t scratch_bytes);

/*
 * Constant-time O(N) order-statistic selection: returns sorted[k].
 * Returns 0 / 0.0 when n <= 0; clamps k to [0, n - 1].
 */
TTSORT_API int16_t  ttsort_int16_select(const int16_t *x, long long n, long long k);
TTSORT_API uint16_t ttsort_uint16_select(const uint16_t *x, long long n, long long k);
TTSORT_API int32_t  ttsort_int32_select(const int32_t *x, long long n, long long k);
TTSORT_API uint32_t ttsort_uint32_select(const uint32_t *x, long long n, long long k);
TTSORT_API float    ttsort_float32_select(const float *x, long long n, long long k);
TTSORT_API int64_t  ttsort_int64_select(const int64_t *x, long long n, long long k);
TTSORT_API uint64_t ttsort_uint64_select(const uint64_t *x, long long n, long long k);
TTSORT_API double   ttsort_float64_select(const double *x, long long n, long long k);

/* Constant-time lower median at sorted[(n-1)/2]. Returns 0 / 0.0 when n <= 0. */
TTSORT_API int16_t  ttsort_int16_median(const int16_t *x, long long n);
TTSORT_API uint16_t ttsort_uint16_median(const uint16_t *x, long long n);
TTSORT_API int32_t  ttsort_int32_median(const int32_t *x, long long n);
TTSORT_API uint32_t ttsort_uint32_median(const uint32_t *x, long long n);
TTSORT_API float    ttsort_float32_median(const float *x, long long n);
TTSORT_API int64_t  ttsort_int64_median(const int64_t *x, long long n);
TTSORT_API uint64_t ttsort_uint64_median(const uint64_t *x, long long n);
TTSORT_API double   ttsort_float64_median(const double *x, long long n);

/*
 * Oblivious tight compaction (ORCompact): stably moves marked elements to
 * x[0..m-1] and returns m. Any non-zero byte in marks counts as marked.
 * Data and marks must not overlap. elem_bytes == 0 counts marks without reading buf.
 */
TTSORT_API long long ttsort_compact_u32(uint32_t *TTSORT_RESTRICT x,
                                        const uint8_t *TTSORT_RESTRICT marks, long long n);
TTSORT_API long long ttsort_compact_u64(uint64_t *TTSORT_RESTRICT x,
                                        const uint8_t *TTSORT_RESTRICT marks, long long n);
TTSORT_API long long ttsort_compact_bytes(void *TTSORT_RESTRICT buf,
                                          const uint8_t *TTSORT_RESTRICT marks,
                                          long long n, size_t elem_bytes);

#ifdef __cplusplus
}
#endif

#endif /* TTSORT_H */
