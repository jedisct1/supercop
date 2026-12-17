/*
 * In-Place Constant-Time SIMD 16-bit Sort Template (int16 / uint16, up / down).
 *
 * O(1) stack, zero malloc, 100% SIMD for all N across AVX-512BW (32 lanes),
 * AVX2 (16 lanes), ARM64 NEON (8 lanes), and portable C99.
 *
 * Required macros before #include:
 *   S16_PFX      - symbol prefix (avx512, avx2, neon, portable)
 *   S16_BACKEND  - 1 (portable), 2 (avx2), 3 (avx512), 4 (neon)
 */

#define S16_CAT2(a, b) a##_##b
#define S16_CAT(a, b)  S16_CAT2(a, b)
#define S16_FN(name)   S16_CAT(ttsort, S16_CAT(S16_PFX, name))

#if defined(__GNUC__) || defined(__clang__)
#define S16_AINLINE      static inline __attribute__((always_inline))
#define S16_NO_PBLEND(v) __asm__("" : "+x"(v))
#define S16_HIDE_COND(c) __asm__("" : "+r"(c))
#else
#define S16_AINLINE      static inline
#define S16_NO_PBLEND(v) ((void)(v))
#define S16_HIDE_COND(c) ((void)(c))
#endif

/* Vectorized involutive 16-bit XOR transform for domain/direction mapping. */
TTSORT_NOINLINE static void S16_FN(s16_xor_u16)(uint16_t *x, long long n, uint16_t mask) {
    long long i = 0;
#if S16_BACKEND == 3
    __m512i m = _mm512_set1_epi16((short)mask);
    for (; i + 32 <= n; i += 32) {
        __m512i v = _mm512_loadu_si512((const void *)(x + i));
        _mm512_storeu_si512((void *)(x + i), _mm512_xor_si512(v, m));
    }
#elif S16_BACKEND == 2
    __m256i m = _mm256_set1_epi16((short)mask);
    for (; i + 16 <= n; i += 16) {
        __m256i v = _mm256_loadu_si256((const __m256i *)(x + i));
        _mm256_storeu_si256((__m256i *)(x + i), _mm256_xor_si256(v, m));
    }
#elif S16_BACKEND == 4
    uint16x8_t m = vdupq_n_u16(mask);
    for (; i + 8 <= n; i += 8) {
        vst1q_u16(x + i, veorq_u16(vld1q_u16(x + i), m));
    }
#endif
    TTSORT_NOVEC
    for (; i < n; i++) {
        x[i] = (uint16_t)(x[i] ^ mask);
    }
}

/* Scalar power-of-2 bitonic merge (used for portable backend and n < LANES). */
TTSORT_NOINLINE static void S16_FN(s16_v_pow2_scalar)(int16_t *x, long long n, int down) {
    for (long long d = n >> 1; d > 0; d >>= 1) {
        for (long long b = 0; b < n; b += d << 1) {
            for (long long i = 0; i < d; i++) {
                if (!down) ttsort_ct_minmax16(&x[b + i], &x[b + d + i]);
                else       ttsort_ct_minmax16(&x[b + d + i], &x[b + i]);
            }
        }
    }
}

/* Backend-specific SIMD vector primitives and in-register bitonic networks. */

#if S16_BACKEND == 3
#define S16_LANES 32
#define S16_VEC   __m512i
#define S16_LD(p)    _mm512_loadu_si512((const void *)(p))
#define S16_ST(p, v) _mm512_storeu_si512((void *)(p), (v))

S16_AINLINE void S16_FN(s16_mm)(__m512i *a, __m512i *b) {
    __m512i lo = _mm512_min_epi16(*a, *b);
    *b = _mm512_max_epi16(*a, *b);
    *a = lo;
}

S16_AINLINE void S16_FN(s16_lane_step)(__m512i *v, __m512i p, __mmask32 hi) {
    __m512i lo = _mm512_min_epi16(*v, p);
    __m512i mx = _mm512_max_epi16(*v, p);
    *v = _mm512_mask_mov_epi16(lo, hi, mx);
}

/* 32-lane bitonic merge (5 stages: d = 16, 8, 4, 2, 1). */
S16_AINLINE void S16_FN(s16_v_lane)(__m512i *v, int down) {
    __mmask32 f = down ? 0xFFFFFFFFu : 0x00000000u;
    S16_FN(s16_lane_step)(v, _mm512_shuffle_i64x2(*v, *v, 0x4E), (__mmask32)(0xFFFF0000u ^ f));
    S16_FN(s16_lane_step)(v, _mm512_shuffle_i64x2(*v, *v, 0xB1), (__mmask32)(0xFF00FF00u ^ f));
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0x4E), (__mmask32)(0xF0F0F0F0u ^ f));
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0xB1), (__mmask32)(0xCCCCCCCCu ^ f));
    S16_FN(s16_lane_step)(v, _mm512_rol_epi32(*v, 16), (__mmask32)(0xAAAAAAAAu ^ f));
}

/* 32-lane bitonic sort (10 pre-merge stages + 5 v_lane stages = 15 stages). */
S16_AINLINE void S16_FN(s16_sort_lane)(__m512i *v, int down) {
    /* s = 2: d = 1 */
    S16_FN(s16_lane_step)(v, _mm512_rol_epi32(*v, 16), 0x66666666u);
    /* s = 4: d = 2, 1 */
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0xB1), 0x3C3C3C3Cu);
    S16_FN(s16_lane_step)(v, _mm512_rol_epi32(*v, 16), 0x5A5A5A5Au);
    /* s = 8: d = 4, 2, 1 */
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0x4E), 0x0FF00FF0u);
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0xB1), 0x33CC33CCu);
    S16_FN(s16_lane_step)(v, _mm512_rol_epi32(*v, 16), 0x55AA55AAu);
    /* s = 16: d = 8, 4, 2, 1 */
    S16_FN(s16_lane_step)(v, _mm512_shuffle_i64x2(*v, *v, 0xB1), 0x00FFFF00u);
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0x4E), 0x0F0FF0F0u);
    S16_FN(s16_lane_step)(v, _mm512_shuffle_epi32(*v, (_MM_PERM_ENUM)0xB1), 0x3333CCCCu);
    S16_FN(s16_lane_step)(v, _mm512_rol_epi32(*v, 16), 0x5555AAAAu);
    /* s = 32: d = 16, 8, 4, 2, 1 */
    S16_FN(s16_v_lane)(v, down);
}

#elif S16_BACKEND == 2
#define S16_LANES 16
#define S16_VEC   __m256i
#define S16_LD(p)    _mm256_loadu_si256((const __m256i *)(p))
#define S16_ST(p, v) _mm256_storeu_si256((__m256i *)(p), (v))

S16_AINLINE void S16_FN(s16_mm)(__m256i *a, __m256i *b) {
    __m256i lo = _mm256_min_epi16(*a, *b);
    *b = _mm256_max_epi16(*a, *b);
    *a = lo;
}

S16_AINLINE __m256i S16_FN(s16_swap1)(__m256i v) {
    return _mm256_shufflelo_epi16(_mm256_shufflehi_epi16(v, 0xB1), 0xB1);
}

/* 16-lane bitonic merge (4 stages: d = 8, 4, 2, 1), zero vpblendvb. */
S16_AINLINE void S16_FN(s16_v_lane)(__m256i *v, int down) {
    __m256i x = *v;
    int dn = down;
    S16_HIDE_COND(dn);
    if (!dn) {
        __m256i p = _mm256_permute2x128_si256(x, x, 0x01);
        x = _mm256_blend_epi32(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0xF0);
        p = _mm256_shuffle_epi32(x, 0x4E);
        x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0xF0);
        p = _mm256_shuffle_epi32(x, 0xB1);
        x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0xCC);
        p = S16_FN(s16_swap1)(x);
        x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0xAA);
    } else {
        __m256i p = _mm256_permute2x128_si256(x, x, 0x01);
        x = _mm256_blend_epi32(_mm256_max_epi16(x, p), _mm256_min_epi16(x, p), 0xF0);
        p = _mm256_shuffle_epi32(x, 0x4E);
        x = _mm256_blend_epi16(_mm256_max_epi16(x, p), _mm256_min_epi16(x, p), 0xF0);
        p = _mm256_shuffle_epi32(x, 0xB1);
        x = _mm256_blend_epi16(_mm256_max_epi16(x, p), _mm256_min_epi16(x, p), 0xCC);
        p = S16_FN(s16_swap1)(x);
        x = _mm256_blend_epi16(_mm256_max_epi16(x, p), _mm256_min_epi16(x, p), 0xAA);
    }
    *v = x;
}

/* 16-lane bitonic sort (6 pre-merge stages + 4 v_lane stages = 10 stages), zero vpblendvb. */
S16_AINLINE void S16_FN(s16_sort_lane)(__m256i *v, int down) {
    __m256i x = *v;
    __m256i p, lo, mx, m, diff;
    /* s = 2: d = 1, mask 0x6666 -> vpblendw 0x66 */
    p = S16_FN(s16_swap1)(x);
    x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0x66);
    /* s = 4: d = 2, mask 0x3C3C -> vpblendw 0x3C */
    p = _mm256_shuffle_epi32(x, 0xB1);
    x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0x3C);
    /* s = 4: d = 1, mask 0x5A5A -> vpblendw 0x5A */
    p = S16_FN(s16_swap1)(x);
    x = _mm256_blend_epi16(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0x5A);
    /* s = 8: d = 4, mask 0x0FF0 -> vpblendd 0x3C */
    p = _mm256_shuffle_epi32(x, 0x4E);
    x = _mm256_blend_epi32(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0x3C);
    /* s = 8: d = 2, mask 0x33CC -> vpblendd 0x5A */
    p = _mm256_shuffle_epi32(x, 0xB1);
    x = _mm256_blend_epi32(_mm256_min_epi16(x, p), _mm256_max_epi16(x, p), 0x5A);
    /* s = 8: d = 1, mask 0x55AA (differs across 128-bit halves) -> XOR+AND+NO_PBLEND */
    p = S16_FN(s16_swap1)(x);
    lo = _mm256_min_epi16(x, p);
    mx = _mm256_max_epi16(x, p);
    m = _mm256_setr_epi16(0, -1, 0, -1, 0, -1, 0, -1,
                          -1, 0, -1, 0, -1, 0, -1, 0);
    diff = _mm256_and_si256(_mm256_xor_si256(lo, mx), m);
    S16_NO_PBLEND(diff);
    x = _mm256_xor_si256(lo, diff);
    /* s = 16: d = 8, 4, 2, 1 */
    *v = x;
    S16_FN(s16_v_lane)(v, down);
}

#elif S16_BACKEND == 4
#define S16_LANES 8
#define S16_VEC   int16x8_t
#define S16_LD(p)    vld1q_s16((p))
#define S16_ST(p, v) vst1q_s16((p), (v))

S16_AINLINE void S16_FN(s16_mm)(int16x8_t *a, int16x8_t *b) {
    int16x8_t lo = vminq_s16(*a, *b);
    *b = vmaxq_s16(*a, *b);
    *a = lo;
}

S16_AINLINE void S16_FN(s16_lane_step)(int16x8_t *v, int16x8_t p, uint16x8_t hi) {
    int16x8_t lo = vminq_s16(*v, p);
    int16x8_t mx = vmaxq_s16(*v, p);
    *v = vbslq_s16(hi, mx, lo);
}

S16_AINLINE int16x8_t S16_FN(s16_swap2)(int16x8_t v) {
    return vreinterpretq_s16_s32(vrev64q_s32(vreinterpretq_s32_s16(v)));
}

/* 8-lane bitonic merge (3 stages: d = 4, 2, 1). */
S16_AINLINE void S16_FN(s16_v_lane)(int16x8_t *v, int down) {
    static const uint16_t m4[8] = {0u, 0u, 0u, 0u, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu};
    static const uint16_t m2[8] = {0u, 0u, 0xFFFFu, 0xFFFFu, 0u, 0u, 0xFFFFu, 0xFFFFu};
    static const uint16_t m1[8] = {0u, 0xFFFFu, 0u, 0xFFFFu, 0u, 0xFFFFu, 0u, 0xFFFFu};
    uint16x8_t f = vdupq_n_u16(down ? 0xFFFFu : 0u);
    S16_FN(s16_lane_step)(v, vextq_s16(*v, *v, 4), veorq_u16(vld1q_u16(m4), f));
    S16_FN(s16_lane_step)(v, S16_FN(s16_swap2)(*v), veorq_u16(vld1q_u16(m2), f));
    S16_FN(s16_lane_step)(v, vrev32q_s16(*v), veorq_u16(vld1q_u16(m1), f));
}

/* 8-lane bitonic sort (3 pre-merge stages + 3 v_lane stages = 6 stages). */
S16_AINLINE void S16_FN(s16_sort_lane)(int16x8_t *v, int down) {
    static const uint16_t m_s2_d1[8] = {0u, 0xFFFFu, 0xFFFFu, 0u, 0u, 0xFFFFu, 0xFFFFu, 0u};
    static const uint16_t m_s4_d2[8] = {0u, 0u, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0u, 0u};
    static const uint16_t m_s4_d1[8] = {0u, 0xFFFFu, 0u, 0xFFFFu, 0xFFFFu, 0u, 0xFFFFu, 0u};
    S16_FN(s16_lane_step)(v, vrev32q_s16(*v), vld1q_u16(m_s2_d1));
    S16_FN(s16_lane_step)(v, S16_FN(s16_swap2)(*v), vld1q_u16(m_s4_d2));
    S16_FN(s16_lane_step)(v, vrev32q_s16(*v), vld1q_u16(m_s4_d1));
    S16_FN(s16_v_lane)(v, down);
}

#else
#define S16_LANES 1
#endif

/* Power-of-2 bitonic merge, power-of-2 sort, and arbitrary-N merge/sort. */

#if S16_BACKEND == 1
TTSORT_NOINLINE static void S16_FN(s16_v_pow2)(int16_t *x, long long n, int down) {
    S16_FN(s16_v_pow2_scalar)(x, n, down);
}

TTSORT_NOINLINE static void S16_FN(s16_sort_pow2)(int16_t *x, long long n, int down) {
    for (long long len = 2; len <= n; len <<= 1) {
        long long bi = 0;
        for (long long b = 0; b < n; b += len, bi++) {
            S16_FN(s16_v_pow2)(x + b, len, (len == n) ? down : (int)(bi & 1LL));
        }
    }
}

TTSORT_NOINLINE static void S16_FN(s16_v_any)(int16_t *x, long long q, long long n) {
    while (n > 1) {
        if (n == (q << 1)) {
            S16_FN(s16_v_pow2)(x, n, 0);
            return;
        }
        long long d = n - q;
        for (long long i = 0; i < d; i++) {
            ttsort_ct_minmax16(&x[i], &x[q + i]);
        }
        S16_FN(s16_v_pow2)(x, q, 0);
        x += q;
        n = d;
        while (q >= n && q > 1) q >>= 1;
    }
}
#else
TTSORT_NOINLINE static void S16_FN(s16_v_pow2)(int16_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n < S16_LANES) {
        S16_FN(s16_v_pow2_scalar)(x, n, down);
        return;
    }
    long long len = n;
    while (len >= 4 * S16_LANES) {
        long long p = len >> 2;
        for (long long b = 0; b < n; b += len) {
            for (long long i = 0; i < p; i += S16_LANES) {
                S16_VEC v0 = S16_LD(x + b + i);
                S16_VEC v1 = S16_LD(x + b + p + i);
                S16_VEC v2 = S16_LD(x + b + 2 * p + i);
                S16_VEC v3 = S16_LD(x + b + 3 * p + i);
                int dn = down;
                S16_HIDE_COND(dn);
                if (!dn) {
                    S16_FN(s16_mm)(&v0, &v2); S16_FN(s16_mm)(&v1, &v3);
                    S16_FN(s16_mm)(&v0, &v1); S16_FN(s16_mm)(&v2, &v3);
                } else {
                    S16_FN(s16_mm)(&v2, &v0); S16_FN(s16_mm)(&v3, &v1);
                    S16_FN(s16_mm)(&v1, &v0); S16_FN(s16_mm)(&v3, &v2);
                }
                S16_ST(x + b + i, v0);
                S16_ST(x + b + p + i, v1);
                S16_ST(x + b + 2 * p + i, v2);
                S16_ST(x + b + 3 * p + i, v3);
            }
        }
        len >>= 2;
    }
    if (len == 2 * S16_LANES) {
        for (long long b = 0; b < n; b += 2 * S16_LANES) {
            S16_VEC v0 = S16_LD(x + b);
            S16_VEC v1 = S16_LD(x + b + S16_LANES);
            int dn = down;
            S16_HIDE_COND(dn);
            if (!dn) S16_FN(s16_mm)(&v0, &v1);
            else     S16_FN(s16_mm)(&v1, &v0);
            S16_ST(x + b, v0);
            S16_ST(x + b + S16_LANES, v1);
        }
    }
    for (long long b = 0; b < n; b += S16_LANES) {
        S16_VEC v0 = S16_LD(x + b);
        S16_FN(s16_v_lane)(&v0, down);
        S16_ST(x + b, v0);
    }
}

TTSORT_NOINLINE static void S16_FN(s16_sort_pow2)(int16_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n < S16_LANES) {
        for (long long len = 2; len <= n; len <<= 1) {
            long long bi = 0;
            for (long long b = 0; b < n; b += len, bi++) {
                S16_FN(s16_v_pow2_scalar)(x + b, len, (len == n) ? down : (int)(bi & 1LL));
            }
        }
        return;
    }
    long long bi = 0;
    for (long long b = 0; b < n; b += S16_LANES, bi++) {
        S16_VEC v0 = S16_LD(x + b);
        S16_FN(s16_sort_lane)(&v0, (n == S16_LANES) ? down : (int)(bi & 1LL));
        S16_ST(x + b, v0);
    }
    for (long long len = 2 * S16_LANES; len <= n; len <<= 1) {
        long long bi2 = 0;
        for (long long b = 0; b < n; b += len, bi2++) {
            S16_FN(s16_v_pow2)(x + b, len, (len == n) ? down : (int)(bi2 & 1LL));
        }
    }
}

TTSORT_NOINLINE static void S16_FN(s16_v_any)(int16_t *x, long long q, long long n) {
    while (n > 1) {
        if (n == (q << 1)) {
            S16_FN(s16_v_pow2)(x, n, 0);
            return;
        }
        long long d = n - q;
        long long i = 0;
        for (; i + S16_LANES <= d; i += S16_LANES) {
            S16_VEC va = S16_LD(x + i);
            S16_VEC vb = S16_LD(x + q + i);
            S16_FN(s16_mm)(&va, &vb);
            S16_ST(x + i, va);
            S16_ST(x + q + i, vb);
        }
        for (; i < d; i++) {
            S16_HIDE_COND(i);
            ttsort_ct_minmax16(&x[i], &x[q + i]);
        }
        S16_FN(s16_v_pow2)(x, q, 0);
        x += q;
        n = d;
        while (q >= n && q > 1) q >>= 1;
    }
}
#endif

static void S16_FN(s16_sort_any)(int16_t *x, long long n) {
    if (n <= 1) return;
    uint64_t rem = (uint64_t)n;
    long long suffix = 0;
    while (rem > 0) {
        long long size = (long long)(rem & (0ULL - rem));
        long long off = n - suffix - size;
        if (suffix == 0) {
            S16_FN(s16_sort_pow2)(x + off, size, 0);
        } else {
            S16_FN(s16_sort_pow2)(x + off, size, 1);
            S16_FN(s16_v_any)(x + off, size, size + suffix);
        }
        suffix += size;
        rem &= rem - 1ULL;
    }
}

/* Public backend entry points. */

void S16_FN(int16)(int16_t *x, long long n) {
    S16_FN(s16_sort_any)(x, n);
}

void S16_FN(int16_down)(int16_t *x, long long n) {
    if (n <= 1) return;
    S16_FN(s16_xor_u16)((uint16_t *)x, n, 0xFFFFu);
    S16_FN(s16_sort_any)(x, n);
    S16_FN(s16_xor_u16)((uint16_t *)x, n, 0xFFFFu);
}

void S16_FN(uint16)(uint16_t *x, long long n) {
    if (n <= 1) return;
    S16_FN(s16_xor_u16)(x, n, 0x8000u);
    S16_FN(s16_sort_any)((int16_t *)x, n);
    S16_FN(s16_xor_u16)(x, n, 0x8000u);
}

void S16_FN(uint16_down)(uint16_t *x, long long n) {
    if (n <= 1) return;
    S16_FN(s16_xor_u16)(x, n, 0x7FFFu);
    S16_FN(s16_sort_any)((int16_t *)x, n);
    S16_FN(s16_xor_u16)(x, n, 0x7FFFu);
}

#undef S16_CAT2
#undef S16_CAT
#undef S16_FN
#undef S16_AINLINE
#undef S16_NO_PBLEND
#undef S16_HIDE_COND
#undef S16_LANES
#ifdef S16_VEC
#undef S16_VEC
#endif
#ifdef S16_LD
#undef S16_LD
#endif
#ifdef S16_ST
#undef S16_ST
#endif
#undef S16_PFX
#undef S16_BACKEND
