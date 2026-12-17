/*
 * Shared zero-XOR Lang 3-stage arbitrary-N merge template.
 * Define LM_PFX, LM_TY, LM_VEC, LM_LOAD, LM_STORE, LM_MM, LM_SCALAR_MM,
 * LM_TAIL_LOAD, LM_TAIL_STORE, LM_LANES, LM_MIN_Q before including this file.
 * Optional: LM_EMIT_1STAGE_2, LM_GUARD_SCALAR_TAIL, LM_SMALL_V_DECLS, LM_SMALL_V_HOOK.
 */
#define LM_CAT2(a, b) a##_##b
#define LM_CAT(a, b)  LM_CAT2(a, b)
#define LM_FN(name)   LM_CAT(LM_PFX, name)

#define LM_3STAGE_CORE(K, x0, x1, x2, x3, x4, x5, x6, x7) do { \
    if (K>4) { LM_MM(x0,x4); } \
    if (K>5) { LM_MM(x1,x5); } \
    if (K>6) { LM_MM(x2,x6); } \
    if (K>7) { LM_MM(x3,x7); } \
    LM_MM(x0,x2); LM_MM(x1,x3); \
    if (K>6) { LM_MM(x4,x6); } \
    if (K>7) { LM_MM(x5,x7); } \
    LM_MM(x0,x1); LM_MM(x2,x3); \
    if (K>5) { LM_MM(x4,x5); } \
    if (K>7) { LM_MM(x6,x7); } \
} while (0)

#define LM_DEF_UP(K) \
TTSORT_NOINLINE static void LM_FN(3stage_##K##_up)(LM_TY *x, long long p, long long n) { \
    for (long long i = 0; i < n; i += LM_LANES) { \
        LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i), x2=LM_LOAD(x+2*p+i), x3=LM_LOAD(x+3*p+i); \
        LM_VEC x4=(K>4)?LM_LOAD(x+4*p+i):x0, x5=(K>5)?LM_LOAD(x+5*p+i):x0; \
        LM_VEC x6=(K>6)?LM_LOAD(x+6*p+i):x0, x7=(K>7)?LM_LOAD(x+7*p+i):x0; \
        LM_3STAGE_CORE(K, x0, x1, x2, x3, x4, x5, x6, x7); \
        LM_STORE(x+i,x0); LM_STORE(x+p+i,x1); LM_STORE(x+2*p+i,x2); LM_STORE(x+3*p+i,x3); \
        if (K>4) { LM_STORE(x+4*p+i,x4); } \
        if (K>5) { LM_STORE(x+5*p+i,x5); } \
        if (K>6) { LM_STORE(x+6*p+i,x6); } \
        if (K>7) { LM_STORE(x+7*p+i,x7); } \
    } \
}
LM_DEF_UP(4)
LM_DEF_UP(5)
LM_DEF_UP(6)
LM_DEF_UP(7)
LM_DEF_UP(8)
#undef LM_DEF_UP

/* Single straddling vector at offset b: streams 0..K-2 are full vectors, stream K-1 pads rem..LM_LANES with +inf. */
#define LM_DEF_BDY(K) \
TTSORT_NOINLINE static void LM_FN(3stage_bdy_##K)(LM_TY *x, long long p, long long b, long long rem) { \
    LM_VEC x0=LM_LOAD(x+b), x1=LM_LOAD(x+p+b), x2=LM_LOAD(x+2*p+b), x3=LM_LOAD(x+3*p+b); \
    LM_VEC x4=(K==5)?LM_TAIL_LOAD(x+4*p+b,rem):LM_LOAD(x+4*p+b); \
    LM_VEC x5=(K==6)?LM_TAIL_LOAD(x+5*p+b,rem):((K>6)?LM_LOAD(x+5*p+b):x0); \
    LM_VEC x6=(K==7)?LM_TAIL_LOAD(x+6*p+b,rem):((K>7)?LM_LOAD(x+6*p+b):x0); \
    LM_VEC x7=(K==8)?LM_TAIL_LOAD(x+7*p+b,rem):x0; \
    LM_3STAGE_CORE(K, x0, x1, x2, x3, x4, x5, x6, x7); \
    LM_STORE(x+b,x0); LM_STORE(x+p+b,x1); LM_STORE(x+2*p+b,x2); LM_STORE(x+3*p+b,x3); \
    if (K>5) { LM_STORE(x+4*p+b,x4); } \
    if (K>6) { LM_STORE(x+5*p+b,x5); } \
    if (K>7) { LM_STORE(x+6*p+b,x6); } \
    if (K==5)      { LM_TAIL_STORE(x+4*p+b, rem, x4); } \
    else if (K==6) { LM_TAIL_STORE(x+5*p+b, rem, x5); } \
    else if (K==7) { LM_TAIL_STORE(x+6*p+b, rem, x6); } \
    else           { LM_TAIL_STORE(x+7*p+b, rem, x7); } \
}
LM_DEF_BDY(5)
LM_DEF_BDY(6)
LM_DEF_BDY(7)
LM_DEF_BDY(8)
#undef LM_DEF_BDY
#undef LM_3STAGE_CORE

TTSORT_NOINLINE static void LM_FN(3stage_8_down)(LM_TY *x, long long p) {
    for (long long i = 0; i < p; i += LM_LANES) {
        LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i), x2=LM_LOAD(x+2*p+i), x3=LM_LOAD(x+3*p+i);
        LM_VEC x4=LM_LOAD(x+4*p+i), x5=LM_LOAD(x+5*p+i), x6=LM_LOAD(x+6*p+i), x7=LM_LOAD(x+7*p+i);
        LM_MM(x4,x0); LM_MM(x5,x1); LM_MM(x6,x2); LM_MM(x7,x3);
        LM_MM(x2,x0); LM_MM(x3,x1); LM_MM(x6,x4); LM_MM(x7,x5);
        LM_MM(x1,x0); LM_MM(x3,x2); LM_MM(x5,x4); LM_MM(x7,x6);
        LM_STORE(x+i,x0); LM_STORE(x+p+i,x1); LM_STORE(x+2*p+i,x2); LM_STORE(x+3*p+i,x3);
        LM_STORE(x+4*p+i,x4); LM_STORE(x+5*p+i,x5); LM_STORE(x+6*p+i,x6); LM_STORE(x+7*p+i,x7);
    }
}

TTSORT_NOINLINE static void LM_FN(3stage_6_down)(LM_TY *x, long long p) {
    for (long long i = 0; i < p; i += LM_LANES) {
        LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i), x2=LM_LOAD(x+2*p+i);
        LM_VEC x3=LM_LOAD(x+3*p+i), x4=LM_LOAD(x+4*p+i), x5=LM_LOAD(x+5*p+i);
        LM_MM(x4,x0); LM_MM(x5,x1);
        LM_MM(x2,x0); LM_MM(x3,x1);
        LM_MM(x1,x0); LM_MM(x3,x2); LM_MM(x5,x4);
        LM_STORE(x+i,x0); LM_STORE(x+p+i,x1); LM_STORE(x+2*p+i,x2);
        LM_STORE(x+3*p+i,x3); LM_STORE(x+4*p+i,x4); LM_STORE(x+5*p+i,x5);
    }
}

TTSORT_NOINLINE static void LM_FN(2stage_4)(LM_TY *x, long long p, int down) {
    if (!down) {
        for (long long i = 0; i < p; i += LM_LANES) {
            LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i), x2=LM_LOAD(x+2*p+i), x3=LM_LOAD(x+3*p+i);
            LM_MM(x0,x2); LM_MM(x1,x3); LM_MM(x0,x1); LM_MM(x2,x3);
            LM_STORE(x+i,x0); LM_STORE(x+p+i,x1); LM_STORE(x+2*p+i,x2); LM_STORE(x+3*p+i,x3);
        }
    } else {
        for (long long i = 0; i < p; i += LM_LANES) {
            LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i), x2=LM_LOAD(x+2*p+i), x3=LM_LOAD(x+3*p+i);
            LM_MM(x2,x0); LM_MM(x3,x1); LM_MM(x1,x0); LM_MM(x3,x2);
            LM_STORE(x+i,x0); LM_STORE(x+p+i,x1); LM_STORE(x+2*p+i,x2); LM_STORE(x+3*p+i,x3);
        }
    }
}

#ifdef LM_EMIT_1STAGE_2
TTSORT_NOINLINE static void LM_FN(1stage_2)(LM_TY *x, long long p, int down) {
    if (!down) {
        for (long long i = 0; i < p; i += LM_LANES) {
            LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i);
            LM_MM(x0,x1);
            LM_STORE(x+i,x0); LM_STORE(x+p+i,x1);
        }
    } else {
        for (long long i = 0; i < p; i += LM_LANES) {
            LM_VEC x0=LM_LOAD(x+i), x1=LM_LOAD(x+p+i);
            LM_MM(x1,x0);
            LM_STORE(x+i,x0); LM_STORE(x+p+i,x1);
        }
    }
}
#endif

static void LM_FN(V_pow2)(LM_TY *x, long long n, int down);
#ifdef LM_SMALL_V_DECLS
LM_SMALL_V_DECLS
#endif

TTSORT_NOINLINE static void LM_FN(V_sort)(LM_TY *x, long long q, long long n) {
    while (n > 1) {
        if (n == (q << 1)) { LM_FN(V_pow2)(x, n, 0); return; }
#ifdef LM_SMALL_V_HOOK
        LM_SMALL_V_HOOK
#endif
        if (q >= LM_MIN_Q) {
            long long p = q >> 2;
            #define LM_STEP(K, KM1, r_expr) do { \
                long long tt_r = (r_expr); \
                long long tt_b = tt_r & ~((long long)(LM_LANES - 1)); \
                long long tt_rem = tt_r - tt_b; \
                long long tt_hi = tt_b + (tt_rem ? LM_LANES : 0); \
                if (tt_b > 0)  LM_FN(3stage_##K##_up)(x, p, tt_b); \
                if (tt_hi < p) LM_FN(3stage_##KM1##_up)(x + tt_hi, p, p - tt_hi); \
                if (tt_rem)    LM_FN(3stage_bdy_##K)(x, p, tt_b, tt_rem); \
            } while (0)
            if (7*p < n)      { LM_STEP(8, 7, n - 7*p); }
            else if (6*p < n) { LM_STEP(7, 6, n - 6*p); }
            else if (5*p < n) { LM_STEP(6, 5, n - 5*p); }
            else              { LM_STEP(5, 4, n - 4*p); }
            #undef LM_STEP
            while (n >= p) {
                LM_FN(V_pow2)(x, p, 0);
                x += p;
                n -= p;
            }
            if (n <= 1) return;
            while (q >= n) q >>= 1;
            continue;
        }
        long long d = n - q, i = 0;
        for (; i + LM_LANES <= d; i += LM_LANES) {
            LM_VEC a = LM_LOAD(x + i), b = LM_LOAD(x + q + i);
            LM_MM(a, b);
            LM_STORE(x + i, a); LM_STORE(x + q + i, b);
        }
        for (; i < d; i++) {
#if defined(LM_GUARD_SCALAR_TAIL) && (defined(__GNUC__) || defined(__clang__))
            __asm__ volatile("" : "+r"(i));
#endif
            LM_SCALAR_MM(&x[i], &x[q + i]);
        }
        LM_FN(V_pow2)(x, q, 0);
        x += q;
        n = d;
        while (q >= n && q > 1) q >>= 1;
    }
}

#undef LM_CAT2
#undef LM_CAT
#undef LM_FN
#undef LM_PFX
#undef LM_TY
#undef LM_VEC
#undef LM_LOAD
#undef LM_STORE
#undef LM_MM
#undef LM_SCALAR_MM
#undef LM_TAIL_LOAD
#undef LM_TAIL_STORE
#undef LM_LANES
#undef LM_MIN_Q
#undef LM_EMIT_1STAGE_2
#undef LM_GUARD_SCALAR_TAIL
#undef LM_SMALL_V_DECLS
#undef LM_SMALL_V_HOOK
