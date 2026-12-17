/* ARM64 NEON backend for int32x4 and int64x2. */
#if defined(__aarch64__) || defined(_M_ARM64)
#include "ttsort_internal.h"
#include <arm_neon.h>

#define LOAD32(p)     vld1q_s32((const int32_t *)(p))
#define STORE32(p, v) vst1q_s32((int32_t *)(p), (v))
#define LOAD64(p)     vld1q_s64((const int64_t *)(p))
#define STORE64(p, v) vst1q_s64((int64_t *)(p), (v))

static inline int32x4_t ttn32_tail_load(const int32_t *ptr, long long rem) {
    static const uint8_t ramp[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    static const int32_t off[4] = {0, 1, 2, 3};
    uint8_t sh_bytes = (uint8_t)(4u * (uint32_t)(4 - rem));
    uint8x16_t idx = vaddq_u8(vld1q_u8(ramp), vdupq_n_u8(sh_bytes));
    int32x4_t sh = vreinterpretq_s32_s8(vqtbl1q_s8(vreinterpretq_s8_s32(LOAD32(ptr + rem - 4)), idx));
    uint32x4_t mask = vcltq_s32(vld1q_s32(off), vdupq_n_s32((int32_t)rem));
    return vbslq_s32(mask, sh, vdupq_n_s32(INT32_MAX));
}

static inline void ttn32_tail_store(int32_t *ptr, long long rem, int32x4_t v) {
    static const uint8_t ramp[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    static const int32_t off[4] = {0, 1, 2, 3};
    long long sh = 4 - rem;
    uint8x16_t idx = vsubq_u8(vld1q_u8(ramp), vdupq_n_u8((uint8_t)(4u * (uint32_t)sh)));
    int32x4_t vsh = vreinterpretq_s32_s8(vqtbl1q_s8(vreinterpretq_s8_s32(v), idx));
    int32x4_t keep = LOAD32(ptr + rem - 4);
    uint32x4_t mask = vcltq_s32(vld1q_s32(off), vdupq_n_s32((int32_t)sh));
    STORE32(ptr + rem - 4, vbslq_s32(mask, keep, vsh));
}

static inline int64x2_t ttn64_tail_load(const int64_t *ptr, long long rem) {
    (void)rem;
    return vextq_s64(LOAD64(ptr - 1), vdupq_n_s64(INT64_MAX), 1);
}

static inline void ttn64_tail_store(int64_t *ptr, long long rem, int64x2_t v) {
    (void)rem;
    STORE64(ptr - 1, vzip1q_s64(LOAD64(ptr - 1), v));
}

#define MINMAX32_N(a, b) do { \
    int32x4_t tt_lo = vminq_s32((a), (b)); \
    (b) = vmaxq_s32((a), (b)); \
    (a) = tt_lo; \
} while (0)

#define MINMAX64_N(a, b) do { \
    uint64x2_t tt_m = vcgtq_s64((a), (b)); \
    int64x2_t tt_lo = vbslq_s64(tt_m, (b), (a)); \
    (b) = vbslq_s64(tt_m, (a), (b)); \
    (a) = tt_lo; \
} while (0)

#define SCALAR_MINMAX32(a, b) ttsort_ct_minmax32(&(a), &(b))
#define SCALAR_MINMAX64(a, b) ttsort_ct_minmax64(&(a), &(b))

static inline int32x4_t rev4_i32(int32x4_t v) {
    int32x4_t s = vrev64q_s32(v);
    return vextq_s32(s, s, 2);
}

static inline int64x2_t rev2_i64(int64x2_t v) {
    return vextq_s64(v, v, 1);
}

#define VPM_PFX     ttn32
#define VPM_TY      int32_t
#define VPM_VEC     int32x4_t
#define VPM_LOAD    LOAD32
#define VPM_STORE   STORE32
#define VPM_MM      MINMAX32_N
#define VPM_REV     rev4_i32
#define VPM_LANES   4
#define VPM_REGS_32 1
#include "ttsort_vpm.inc"

#define VPM_PFX     ttn64
#define VPM_TY      int64_t
#define VPM_VEC     int64x2_t
#define VPM_LOAD    LOAD64
#define VPM_STORE   STORE64
#define VPM_MM      MINMAX64_N
#define VPM_REV     rev2_i64
#define VPM_LANES   2
#define VPM_REGS_32 1
#include "ttsort_vpm.inc"

#define LM_PFX        ttn32
#define LM_TY         int32_t
#define LM_VEC        int32x4_t
#define LM_LOAD       LOAD32
#define LM_STORE      STORE32
#define LM_MM         MINMAX32_N
#define LM_SCALAR_MM  ttsort_ct_minmax32
#define LM_TAIL_LOAD  ttn32_tail_load
#define LM_TAIL_STORE ttn32_tail_store
#define LM_LANES      4
#define LM_MIN_Q      64
#define LM_SMALL_V_DECLS static void ttn32_V_8to16(int32_t *x, long long n); \
    static void ttn32_V_16to32(int32_t *x, long long n); \
    static void ttn32_V_32to64(int32_t *x, long long n);
#define LM_SMALL_V_HOOK  if (q == 8)  { ttn32_V_8to16(x, n); return; } \
            if (q == 16) { ttn32_V_16to32(x, n); return; } \
            if (q == 32) { ttn32_V_32to64(x, n); return; }
#include "ttsort_merge.inc"

/* int32x4 horizontal rounds, in-register leaves, and VPM-Sort */

static inline int32x4_t ttn32_V_4_reg(int32x4_t v) {
    int32x4_t p = vextq_s32(v, v, 2);
    int32x4_t lo = vminq_s32(v, p), hi = vmaxq_s32(v, p);
    v = vcombine_s32(vget_low_s32(lo), vget_high_s32(hi));
    p = vrev64q_s32(v);
    lo = vminq_s32(v, p); hi = vmaxq_s32(v, p);
    return vtrn1q_s32(lo, vrev64q_s32(hi));
}

static inline int32x4_t ttn32_sort_4_reg(int32x4_t v) {
    int32x4_t p = vrev64q_s32(v);
    int32x4_t lo = vminq_s32(v, p), hi = vmaxq_s32(v, p);
    int32x2_t a = vtrn1_s32(vget_low_s32(lo), vget_low_s32(hi));
    int32x2_t b = vtrn1_s32(vget_high_s32(hi), vget_high_s32(lo));
    return ttn32_V_4_reg(vcombine_s32(a, b));
}

static inline void ttn32_r1(int32x4_t *vk, int32x4_t *vm) {
    int32x4_t a = *vk, vp = vrev64q_s32(*vm);
    int32x4_t lo = vminq_s32(a, vp), hi = vmaxq_s32(a, vp);
    *vk = vtrn1q_s32(lo, vrev64q_s32(hi));
    *vm = vrev64q_s32(vtrn1q_s32(hi, vrev64q_s32(lo)));
}

static inline void ttn32_r2(int32x4_t *vk, int32x4_t *vm) {
    int32x4_t a = *vk, vp = rev4_i32(*vm);
    int32x4_t lo = vminq_s32(a, vp), hi = vmaxq_s32(a, vp);
    int32x4_t nk = vcombine_s32(vget_low_s32(lo), vget_high_s32(hi));
    int32x4_t nm = rev4_i32(vcombine_s32(vget_low_s32(hi), vget_high_s32(lo)));
    int32x4_t pk = vrev64q_s32(nk);
    *vk = vtrn1q_s32(vminq_s32(nk, pk), vrev64q_s32(vmaxq_s32(nk, pk)));
    int32x4_t pm = vrev64q_s32(nm);
    *vm = vtrn1q_s32(vminq_s32(nm, pm), vrev64q_s32(vmaxq_s32(nm, pm)));
}

#define TTN32_ZIP1_64(a, b) vreinterpretq_s32_s64(vzip1q_s64(vreinterpretq_s64_s32(a), vreinterpretq_s64_s32(b)))
#define TTN32_ZIP2_64(a, b) vreinterpretq_s32_s64(vzip2q_s64(vreinterpretq_s64_s32(a), vreinterpretq_s64_s32(b)))

#define TTN32_V_FINISH_PAIR(a, b, down) do { \
    int32x4_t tt_t0 = TTN32_ZIP1_64(a, b), tt_t1 = TTN32_ZIP2_64(a, b); \
    if (!(down)) { MINMAX32_N(tt_t0, tt_t1); } else { MINMAX32_N(tt_t1, tt_t0); } \
    int32x4_t tt_u0 = vtrn1q_s32(tt_t0, tt_t1), tt_u1 = vtrn2q_s32(tt_t0, tt_t1); \
    if (!(down)) { MINMAX32_N(tt_u0, tt_u1); } else { MINMAX32_N(tt_u1, tt_u0); } \
    (a) = vzip1q_s32(tt_u0, tt_u1); (b) = vzip2q_s32(tt_u0, tt_u1); \
} while (0)

static inline int32x4_t ttn32_load_tail(const int32_t *x, long long base, long long n) {
    static const uint8_t ramp[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    static const int32_t off[4] = {0, 1, 2, 3};
    long long pos = n < base + 4 ? n : base + 4;
    uint8_t sh_bytes = (uint8_t)(4u * ((4u - ((uint32_t)pos & 3u)) & 3u));
    int32x4_t raw = LOAD32(x + pos - 4);
    uint8x16_t idx = vaddq_u8(vld1q_u8(ramp), vdupq_n_u8(sh_bytes));
    int32x4_t sh = vreinterpretq_s32_s8(vqtbl1q_s8(vreinterpretq_s8_s32(raw), idx));
    uint32x4_t mask = vcltq_s32(vaddq_s32(vdupq_n_s32((int32_t)base), vld1q_s32(off)), vdupq_n_s32((int32_t)pos));
    return vbslq_s32(mask, sh, vdupq_n_s32(INT32_MAX));
}

static inline void ttn32_store_tail(int32_t *x, long long base, long long n, int32x4_t v) {
    static const uint8_t ramp[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    long long pos = n < base + 4 ? n : base + 4;
    uint8_t sh_bytes = (uint8_t)(4u * ((4u - ((uint32_t)pos & 3u)) & 3u));
    uint8x16_t idx = vsubq_u8(vld1q_u8(ramp), vdupq_n_u8(sh_bytes));
    int32x4_t sh = vreinterpretq_s32_s8(vqtbl1q_s8(vreinterpretq_s8_s32(v), idx));
    STORE32(x + pos - 4, sh);
}

#define TTN32_TRANSPOSE4(r0,r1,r2,r3) do { \
    int32x4_t tt_t0 = vtrn1q_s32(r0, r1), tt_t1 = vtrn2q_s32(r0, r1); \
    int32x4_t tt_t2 = vtrn1q_s32(r2, r3), tt_t3 = vtrn2q_s32(r2, r3); \
    r0 = TTN32_ZIP1_64(tt_t0, tt_t2); \
    r1 = TTN32_ZIP1_64(tt_t1, tt_t3); \
    r2 = TTN32_ZIP2_64(tt_t0, tt_t2); \
    r3 = TTN32_ZIP2_64(tt_t1, tt_t3); \
} while (0)

TTSORT_NOINLINE static void ttn32_sort_8(int32_t *x, int down) {
    int32x4_t v0 = LOAD32(x), v1 = LOAD32(x + 4);
    MINMAX32_N(v0, v1);
    ttn32_r1(&v0, &v1); MINMAX32_N(v0, v1);
    ttn32_r2(&v0, &v1); MINMAX32_N(v0, v1);
    int32x4_t o0 = vzip1q_s32(v0, v1), o1 = vzip2q_s32(v0, v1);
    if (!down) { STORE32(x, o0); STORE32(x + 4, o1); }
    else       { STORE32(x, rev4_i32(o1)); STORE32(x + 4, rev4_i32(o0)); }
}

TTSORT_NOINLINE static void ttn32_sort_16(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    if (down) { v0=vmvnq_s32(v0); v1=vmvnq_s32(v1); v2=vmvnq_s32(v2); v3=vmvnq_s32(v3); }
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v1,v2);
    v2 = vrev64q_s32(v2); v3 = vrev64q_s32(v3);
    MINMAX32_N(v1,v2); MINMAX32_N(v0,v3);
    v0 = vrev64q_s32(v0); v3 = vrev64q_s32(v3);
    MINMAX32_N(v1,v0); MINMAX32_N(v2,v3);
    int32x4_t a0 = vtrn1q_s32(v1,v0), a1 = vtrn2q_s32(v1,v0);
    int32x4_t a2 = vtrn1q_s32(v2,v3), a3 = vtrn2q_s32(v2,v3);
    MINMAX32_N(a0,a1); MINMAX32_N(a2,a3);
    a3 = rev4_i32(a3); a1 = rev4_i32(a1);
    MINMAX32_N(a0,a3); MINMAX32_N(a2,a1);
    MINMAX32_N(a0,a2); MINMAX32_N(a3,a1);
    int32x4_t b0 = vtrn1q_s32(a0,a2), b1 = vtrn2q_s32(a0,a2);
    int32x4_t b2 = vtrn1q_s32(a3,a1), b3 = vtrn2q_s32(a3,a1);
    MINMAX32_N(b0,b1); MINMAX32_N(b2,b3);
    int32x4_t c0 = TTN32_ZIP1_64(b0,b1), c1 = TTN32_ZIP2_64(b0,b1);
    int32x4_t c2 = TTN32_ZIP1_64(b2,b3), c3 = TTN32_ZIP2_64(b2,b3);
    MINMAX32_N(c0,c1); MINMAX32_N(c2,c3);
    v0 = vtrn1q_s32(c0,c1); v1 = vtrn2q_s32(c0,c1);
    v2 = vtrn1q_s32(c2,c3); v3 = vtrn2q_s32(c2,c3);
    if (down) { v0=vmvnq_s32(v0); v1=vmvnq_s32(v1); v2=vmvnq_s32(v2); v3=vmvnq_s32(v3); }
    STORE32(x, v0); STORE32(x+4, v1); STORE32(x+8, v2); STORE32(x+12, v3);
}

TTSORT_NOINLINE static void ttn32_sort_8to16(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x), v1=LOAD32(x+4);
    int32x4_t v2=ttn32_load_tail(x, 8, n), v3=ttn32_load_tail(x, 12, n);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v1,v2);
    v2 = vrev64q_s32(v2); v3 = vrev64q_s32(v3);
    MINMAX32_N(v1,v2); MINMAX32_N(v0,v3);
    v0 = vrev64q_s32(v0); v3 = vrev64q_s32(v3);
    MINMAX32_N(v1,v0); MINMAX32_N(v2,v3);
    int32x4_t a0 = vtrn1q_s32(v1,v0), a1 = vtrn2q_s32(v1,v0);
    int32x4_t a2 = vtrn1q_s32(v2,v3), a3 = vtrn2q_s32(v2,v3);
    MINMAX32_N(a0,a1); MINMAX32_N(a2,a3);
    a3 = rev4_i32(a3); a1 = rev4_i32(a1);
    MINMAX32_N(a0,a3); MINMAX32_N(a2,a1);
    MINMAX32_N(a0,a2); MINMAX32_N(a3,a1);
    int32x4_t b0 = vtrn1q_s32(a0,a2), b1 = vtrn2q_s32(a0,a2);
    int32x4_t b2 = vtrn1q_s32(a3,a1), b3 = vtrn2q_s32(a3,a1);
    MINMAX32_N(b0,b1); MINMAX32_N(b2,b3);
    int32x4_t c0 = TTN32_ZIP1_64(b0,b1), c1 = TTN32_ZIP2_64(b0,b1);
    int32x4_t c2 = TTN32_ZIP1_64(b2,b3), c3 = TTN32_ZIP2_64(b2,b3);
    MINMAX32_N(c0,c1); MINMAX32_N(c2,c3);
    v0 = vtrn1q_s32(c0,c1); v1 = vtrn2q_s32(c0,c1);
    v2 = vtrn1q_s32(c2,c3); v3 = vtrn2q_s32(c2,c3);
    ttn32_store_tail(x, 12, n, v3); ttn32_store_tail(x, 8, n, v2);
    STORE32(x+4, v1); STORE32(x, v0);
}

TTSORT_NOINLINE static void ttn32_sort_32(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16), v5=LOAD32(x+20), v6=LOAD32(x+24), v7=LOAD32(x+28);
    if (down) {
        v0=vmvnq_s32(v0); v1=vmvnq_s32(v1); v2=vmvnq_s32(v2); v3=vmvnq_s32(v3);
        v4=vmvnq_s32(v4); v5=vmvnq_s32(v5); v6=vmvnq_s32(v6); v7=vmvnq_s32(v7);
    }
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7);
    MINMAX32_N(v2,v4); MINMAX32_N(v3,v5); MINMAX32_N(v1,v4); MINMAX32_N(v3,v6);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6);
    TTN32_TRANSPOSE4(v0,v1,v2,v3);
    TTN32_TRANSPOSE4(v4,v5,v6,v7);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3);
    MINMAX32_N(v1,v2); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v4,v6);
    MINMAX32_N(v5,v7); MINMAX32_N(v5,v6); MINMAX32_N(v2,v4); MINMAX32_N(v3,v5);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6);
    int32x4_t eh0=TTN32_ZIP1_64(v0,v1), oh0=TTN32_ZIP2_64(v0,v1);
    int32x4_t eh1=TTN32_ZIP1_64(v2,v3), oh1=TTN32_ZIP2_64(v2,v3);
    int32x4_t eh2=TTN32_ZIP1_64(v4,v5), oh2=TTN32_ZIP2_64(v4,v5);
    int32x4_t eh3=TTN32_ZIP1_64(v6,v7), oh3=TTN32_ZIP2_64(v6,v7);
    MINMAX32_N(oh0,eh1); MINMAX32_N(oh1,eh2); MINMAX32_N(oh2,eh3); 
    int32x4_t es0=vextq_s32(eh0,eh1,2); MINMAX32_N(oh0,es0);
    int32x4_t es1=vextq_s32(eh1,eh2,2); MINMAX32_N(oh1,es1);
    int32x4_t es2=vextq_s32(eh2,eh3,2); MINMAX32_N(oh2,es2);
    int32x4_t es3=TTN32_ZIP2_64(eh3,oh3); MINMAX32_N(oh3,es3);
    int32x4_t ev0=vtrn1q_s32(oh0,es0), od0=vtrn2q_s32(oh0,es0);
    int32x4_t ev1=vtrn1q_s32(oh1,es1), od1=vtrn2q_s32(oh1,es1);
    int32x4_t ev2=vtrn1q_s32(oh2,es2), od2=vtrn2q_s32(oh2,es2);
    int32x4_t ev3=vtrn1q_s32(oh3,es3), od3=vtrn2q_s32(oh3,es3);
    od3 = vsetq_lane_s32(vgetq_lane_s32(eh0, 1), od3, 3);
    int32x4_t e3_0=vextq_s32(ev0,ev1,2); MINMAX32_N(od0,e3_0);
    int32x4_t e3_1=vextq_s32(ev1,ev2,2); MINMAX32_N(od1,e3_1);
    int32x4_t e3_2=vextq_s32(ev2,ev3,2); MINMAX32_N(od2,e3_2);
    int32x4_t e3_3=vsetq_lane_s32(vgetq_lane_s32(ev3,2), od3, 0);
    e3_3=vsetq_lane_s32(vgetq_lane_s32(ev0,1), e3_3, 3);
    MINMAX32_N(od3,e3_3);
    int32x4_t e1_0=vextq_s32(e3_3,e3_0,3); MINMAX32_N(od0,e1_0);
    int32x4_t e1_1=vextq_s32(e3_0,e3_1,3); MINMAX32_N(od1,e1_1);
    int32x4_t e1_2=vextq_s32(e3_1,e3_2,3); MINMAX32_N(od2,e1_2);
    int32x4_t e1_3=vextq_s32(e3_2,e3_3,3);
    e1_3=vsetq_lane_s32(vgetq_lane_s32(od3,2), e1_3, 2);
    e1_3=vsetq_lane_s32(vgetq_lane_s32(ev0,0), e1_3, 3);
    MINMAX32_N(od3,e1_3);
    if (!down) {
        x[0]=vgetq_lane_s32(eh0,0); x[1]=vgetq_lane_s32(od3,3); x[2]=vgetq_lane_s32(e1_3,3);
        STORE32(x+3, vzip1q_s32(od0,e1_0)); STORE32(x+7, vzip2q_s32(od0,e1_0));
        STORE32(x+11, vzip1q_s32(od1,e1_1)); STORE32(x+15, vzip2q_s32(od1,e1_1));
        STORE32(x+19, vzip1q_s32(od2,e1_2)); STORE32(x+23, vzip2q_s32(od2,e1_2));
        STORE32(x+27, vzip1q_s32(od3,e1_3)); x[31]=vgetq_lane_s32(od3,2);
    } else {
        x[0]=~vgetq_lane_s32(eh0,0); x[1]=~vgetq_lane_s32(od3,3); x[2]=~vgetq_lane_s32(e1_3,3);
        STORE32(x+3, vmvnq_s32(vzip1q_s32(od0,e1_0))); STORE32(x+7, vmvnq_s32(vzip2q_s32(od0,e1_0)));
        STORE32(x+11, vmvnq_s32(vzip1q_s32(od1,e1_1))); STORE32(x+15, vmvnq_s32(vzip2q_s32(od1,e1_1)));
        STORE32(x+19, vmvnq_s32(vzip1q_s32(od2,e1_2))); STORE32(x+23, vmvnq_s32(vzip2q_s32(od2,e1_2)));
        STORE32(x+27, vmvnq_s32(vzip1q_s32(od3,e1_3))); x[31]=~vgetq_lane_s32(od3,2);
    }
}

TTSORT_NOINLINE static void ttn32_sort_16to32(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=ttn32_load_tail(x, 16, n), v5=ttn32_load_tail(x, 20, n);
    int32x4_t v6=ttn32_load_tail(x, 24, n), v7=ttn32_load_tail(x, 28, n);
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7);
    MINMAX32_N(v2,v4); MINMAX32_N(v3,v5); MINMAX32_N(v1,v4); MINMAX32_N(v3,v6);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6);
    TTN32_TRANSPOSE4(v0,v1,v2,v3);
    TTN32_TRANSPOSE4(v4,v5,v6,v7);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3);
    MINMAX32_N(v1,v2); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v4,v6);
    MINMAX32_N(v5,v7); MINMAX32_N(v5,v6); MINMAX32_N(v2,v4); MINMAX32_N(v3,v5);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6);
    int32x4_t eh0=TTN32_ZIP1_64(v0,v1), oh0=TTN32_ZIP2_64(v0,v1);
    int32x4_t eh1=TTN32_ZIP1_64(v2,v3), oh1=TTN32_ZIP2_64(v2,v3);
    int32x4_t eh2=TTN32_ZIP1_64(v4,v5), oh2=TTN32_ZIP2_64(v4,v5);
    int32x4_t eh3=TTN32_ZIP1_64(v6,v7), oh3=TTN32_ZIP2_64(v6,v7);
    MINMAX32_N(oh0,eh1); MINMAX32_N(oh1,eh2); MINMAX32_N(oh2,eh3); 
    int32x4_t es0=vextq_s32(eh0,eh1,2); MINMAX32_N(oh0,es0);
    int32x4_t es1=vextq_s32(eh1,eh2,2); MINMAX32_N(oh1,es1);
    int32x4_t es2=vextq_s32(eh2,eh3,2); MINMAX32_N(oh2,es2);
    int32x4_t es3=TTN32_ZIP2_64(eh3,oh3); MINMAX32_N(oh3,es3);
    int32x4_t ev0=vtrn1q_s32(oh0,es0), od0=vtrn2q_s32(oh0,es0);
    int32x4_t ev1=vtrn1q_s32(oh1,es1), od1=vtrn2q_s32(oh1,es1);
    int32x4_t ev2=vtrn1q_s32(oh2,es2), od2=vtrn2q_s32(oh2,es2);
    int32x4_t ev3=vtrn1q_s32(oh3,es3), od3=vtrn2q_s32(oh3,es3);
    od3 = vsetq_lane_s32(vgetq_lane_s32(eh0, 1), od3, 3);
    int32x4_t e3_0=vextq_s32(ev0,ev1,2); MINMAX32_N(od0,e3_0);
    int32x4_t e3_1=vextq_s32(ev1,ev2,2); MINMAX32_N(od1,e3_1);
    int32x4_t e3_2=vextq_s32(ev2,ev3,2); MINMAX32_N(od2,e3_2);
    int32x4_t e3_3=vsetq_lane_s32(vgetq_lane_s32(ev3,2), od3, 0);
    e3_3=vsetq_lane_s32(vgetq_lane_s32(ev0,1), e3_3, 3);
    MINMAX32_N(od3,e3_3);
    int32x4_t e1_0=vextq_s32(e3_3,e3_0,3); MINMAX32_N(od0,e1_0);
    int32x4_t e1_1=vextq_s32(e3_0,e3_1,3); MINMAX32_N(od1,e1_1);
    int32x4_t e1_2=vextq_s32(e3_1,e3_2,3); MINMAX32_N(od2,e1_2);
    int32x4_t e1_3=vextq_s32(e3_2,e3_3,3);
    e1_3=vsetq_lane_s32(vgetq_lane_s32(od3,2), e1_3, 2);
    e1_3=vsetq_lane_s32(vgetq_lane_s32(ev0,0), e1_3, 3);
    MINMAX32_N(od3,e1_3);
    int32x4_t s0=vzip1q_s32(od0,e1_0), s1=vzip2q_s32(od0,e1_0);
    int32x4_t s2=vzip1q_s32(od1,e1_1), s3=vzip2q_s32(od1,e1_1);
    int32x4_t s4=vzip1q_s32(od2,e1_2), s5=vzip2q_s32(od2,e1_2);
    int32x4_t s6=vzip1q_s32(od3,e1_3);
    int32x4_t o0=vsetq_lane_s32(vgetq_lane_s32(od3,3), eh0, 1);
    o0=vsetq_lane_s32(vgetq_lane_s32(e1_3,3), o0, 2);
    o0=vsetq_lane_s32(vgetq_lane_s32(s0,0), o0, 3);
    int32x4_t o1=vextq_s32(s0,s1,1);
    int32x4_t o2=vextq_s32(s1,s2,1);
    int32x4_t o3=vextq_s32(s2,s3,1);
    int32x4_t o4=vextq_s32(s3,s4,1);
    int32x4_t o5=vextq_s32(s4,s5,1);
    int32x4_t o6=vextq_s32(s5,s6,1);
    int32x4_t o7=vextq_s32(s6, vextq_s32(od3,od3,2), 1);
    ttn32_store_tail(x, 28, n, o7);
    ttn32_store_tail(x, 24, n, o6);
    ttn32_store_tail(x, 20, n, o5);
    ttn32_store_tail(x, 16, n, o4);
    STORE32(x+12, o3);
    STORE32(x+8, o2);
    STORE32(x+4, o1);
    STORE32(x+0, o0);
}

TTSORT_NOINLINE static void ttn32_sort_64(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16), v5=LOAD32(x+20), v6=LOAD32(x+24), v7=LOAD32(x+28);
    int32x4_t v8=LOAD32(x+32), v9=LOAD32(x+36), v10=LOAD32(x+40), v11=LOAD32(x+44);
    int32x4_t v12=LOAD32(x+48), v13=LOAD32(x+52), v14=LOAD32(x+56), v15=LOAD32(x+60);
    if (down) {
        v0=vmvnq_s32(v0); v1=vmvnq_s32(v1); v2=vmvnq_s32(v2); v3=vmvnq_s32(v3);
        v4=vmvnq_s32(v4); v5=vmvnq_s32(v5); v6=vmvnq_s32(v6); v7=vmvnq_s32(v7);
        v8=vmvnq_s32(v8); v9=vmvnq_s32(v9); v10=vmvnq_s32(v10); v11=vmvnq_s32(v11);
        v12=vmvnq_s32(v12); v13=vmvnq_s32(v13); v14=vmvnq_s32(v14); v15=vmvnq_s32(v15);
    }
    MINMAX32_N(v0,v13); MINMAX32_N(v1,v12); MINMAX32_N(v2,v15); MINMAX32_N(v3,v14);
    MINMAX32_N(v4,v8); MINMAX32_N(v5,v6); MINMAX32_N(v7,v11); MINMAX32_N(v9,v10);
    MINMAX32_N(v0,v5); MINMAX32_N(v1,v7); MINMAX32_N(v2,v9); MINMAX32_N(v3,v4);
    MINMAX32_N(v6,v13); MINMAX32_N(v8,v14); MINMAX32_N(v10,v15); MINMAX32_N(v11,v12);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v8);
    MINMAX32_N(v7,v9); MINMAX32_N(v10,v11); MINMAX32_N(v12,v13); MINMAX32_N(v14,v15);
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v10); MINMAX32_N(v5,v11);
    MINMAX32_N(v6,v7); MINMAX32_N(v8,v9); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v12); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v8,v10); MINMAX32_N(v9,v11); MINMAX32_N(v13,v14); MINMAX32_N(v1,v4);
    MINMAX32_N(v2,v6); MINMAX32_N(v5,v8); MINMAX32_N(v7,v10); MINMAX32_N(v9,v13);
    MINMAX32_N(v11,v14); MINMAX32_N(v2,v4); MINMAX32_N(v3,v6); MINMAX32_N(v9,v12);
    MINMAX32_N(v11,v13); MINMAX32_N(v3,v5); MINMAX32_N(v6,v8); MINMAX32_N(v7,v9);
    MINMAX32_N(v10,v12); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6); MINMAX32_N(v7,v8);
    MINMAX32_N(v9,v10); MINMAX32_N(v11,v12); MINMAX32_N(v6,v7); MINMAX32_N(v8,v9);
    TTN32_TRANSPOSE4(v0,v1,v2,v3);
    TTN32_TRANSPOSE4(v4,v5,v6,v7);
    TTN32_TRANSPOSE4(v8,v9,v10,v11);
    TTN32_TRANSPOSE4(v12,v13,v14,v15);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3);
    MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v8,v9); MINMAX32_N(v10,v11); MINMAX32_N(v8,v10); MINMAX32_N(v9,v11);
    MINMAX32_N(v12,v13); MINMAX32_N(v14,v15); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15);
    MINMAX32_N(v9,v10); MINMAX32_N(v1,v2); MINMAX32_N(v13,v14); MINMAX32_N(v3,v12);
    MINMAX32_N(v11,v14); MINMAX32_N(v7,v13); MINMAX32_N(v1,v4); MINMAX32_N(v2,v8);
    MINMAX32_N(v5,v6); MINMAX32_N(v6,v9); MINMAX32_N(v2,v4); MINMAX32_N(v3,v8);
    MINMAX32_N(v5,v12); MINMAX32_N(v7,v12); MINMAX32_N(v6,v8); MINMAX32_N(v8,v10);
    MINMAX32_N(v3,v5); MINMAX32_N(v7,v9); MINMAX32_N(v11,v13); MINMAX32_N(v10,v12);
    MINMAX32_N(v3,v4); MINMAX32_N(v5,v6); MINMAX32_N(v9,v10); MINMAX32_N(v11,v12);
    MINMAX32_N(v7,v8);
    int32x4_t eh0=TTN32_ZIP1_64(v0,v1), oh0=TTN32_ZIP2_64(v0,v1);
    int32x4_t eh1=TTN32_ZIP1_64(v2,v3), oh1=TTN32_ZIP2_64(v2,v3);
    int32x4_t eh2=TTN32_ZIP1_64(v4,v5), oh2=TTN32_ZIP2_64(v4,v5);
    int32x4_t eh3=TTN32_ZIP1_64(v6,v7), oh3=TTN32_ZIP2_64(v6,v7);
    int32x4_t eh4=TTN32_ZIP1_64(v8,v9), oh4=TTN32_ZIP2_64(v8,v9);
    int32x4_t eh5=TTN32_ZIP1_64(v10,v11), oh5=TTN32_ZIP2_64(v10,v11);
    int32x4_t eh6=TTN32_ZIP1_64(v12,v13), oh6=TTN32_ZIP2_64(v12,v13);
    int32x4_t eh7=TTN32_ZIP1_64(v14,v15), oh7=TTN32_ZIP2_64(v14,v15);
    MINMAX32_N(oh0,eh1); MINMAX32_N(oh1,eh2); MINMAX32_N(oh2,eh3); MINMAX32_N(oh3,eh4); MINMAX32_N(oh4,eh5); MINMAX32_N(oh5,eh6); MINMAX32_N(oh6,eh7); 
    int32x4_t es0=vextq_s32(eh0,eh1,2); MINMAX32_N(oh0,es0);
    int32x4_t es1=vextq_s32(eh1,eh2,2); MINMAX32_N(oh1,es1);
    int32x4_t es2=vextq_s32(eh2,eh3,2); MINMAX32_N(oh2,es2);
    int32x4_t es3=vextq_s32(eh3,eh4,2); MINMAX32_N(oh3,es3);
    int32x4_t es4=vextq_s32(eh4,eh5,2); MINMAX32_N(oh4,es4);
    int32x4_t es5=vextq_s32(eh5,eh6,2); MINMAX32_N(oh5,es5);
    int32x4_t es6=vextq_s32(eh6,eh7,2); MINMAX32_N(oh6,es6);
    int32x4_t es7=TTN32_ZIP2_64(eh7,oh7); MINMAX32_N(oh7,es7);
    int32x4_t ev0=vtrn1q_s32(oh0,es0), od0=vtrn2q_s32(oh0,es0);
    int32x4_t ev1=vtrn1q_s32(oh1,es1), od1=vtrn2q_s32(oh1,es1);
    int32x4_t ev2=vtrn1q_s32(oh2,es2), od2=vtrn2q_s32(oh2,es2);
    int32x4_t ev3=vtrn1q_s32(oh3,es3), od3=vtrn2q_s32(oh3,es3);
    int32x4_t ev4=vtrn1q_s32(oh4,es4), od4=vtrn2q_s32(oh4,es4);
    int32x4_t ev5=vtrn1q_s32(oh5,es5), od5=vtrn2q_s32(oh5,es5);
    int32x4_t ev6=vtrn1q_s32(oh6,es6), od6=vtrn2q_s32(oh6,es6);
    int32x4_t ev7=vtrn1q_s32(oh7,es7), od7=vtrn2q_s32(oh7,es7);
    od7 = vsetq_lane_s32(vgetq_lane_s32(eh0, 1), od7, 3);
    int32x4_t e3_0=vextq_s32(ev0,ev1,2); MINMAX32_N(od0,e3_0);
    int32x4_t e3_1=vextq_s32(ev1,ev2,2); MINMAX32_N(od1,e3_1);
    int32x4_t e3_2=vextq_s32(ev2,ev3,2); MINMAX32_N(od2,e3_2);
    int32x4_t e3_3=vextq_s32(ev3,ev4,2); MINMAX32_N(od3,e3_3);
    int32x4_t e3_4=vextq_s32(ev4,ev5,2); MINMAX32_N(od4,e3_4);
    int32x4_t e3_5=vextq_s32(ev5,ev6,2); MINMAX32_N(od5,e3_5);
    int32x4_t e3_6=vextq_s32(ev6,ev7,2); MINMAX32_N(od6,e3_6);
    int32x4_t e3_7=vsetq_lane_s32(vgetq_lane_s32(ev7,2), od7, 0);
    e3_7=vsetq_lane_s32(vgetq_lane_s32(ev0,1), e3_7, 3);
    MINMAX32_N(od7,e3_7);
    int32x4_t e1_0=vextq_s32(e3_7,e3_0,3); MINMAX32_N(od0,e1_0);
    int32x4_t e1_1=vextq_s32(e3_0,e3_1,3); MINMAX32_N(od1,e1_1);
    int32x4_t e1_2=vextq_s32(e3_1,e3_2,3); MINMAX32_N(od2,e1_2);
    int32x4_t e1_3=vextq_s32(e3_2,e3_3,3); MINMAX32_N(od3,e1_3);
    int32x4_t e1_4=vextq_s32(e3_3,e3_4,3); MINMAX32_N(od4,e1_4);
    int32x4_t e1_5=vextq_s32(e3_4,e3_5,3); MINMAX32_N(od5,e1_5);
    int32x4_t e1_6=vextq_s32(e3_5,e3_6,3); MINMAX32_N(od6,e1_6);
    int32x4_t e1_7=vextq_s32(e3_6,e3_7,3);
    e1_7=vsetq_lane_s32(vgetq_lane_s32(od7,2), e1_7, 2);
    e1_7=vsetq_lane_s32(vgetq_lane_s32(ev0,0), e1_7, 3);
    MINMAX32_N(od7,e1_7);
    if (!down) {
        x[0]=vgetq_lane_s32(eh0,0); x[1]=vgetq_lane_s32(od7,3); x[2]=vgetq_lane_s32(e1_7,3);
        STORE32(x+3, vzip1q_s32(od0,e1_0)); STORE32(x+7, vzip2q_s32(od0,e1_0));
        STORE32(x+11, vzip1q_s32(od1,e1_1)); STORE32(x+15, vzip2q_s32(od1,e1_1));
        STORE32(x+19, vzip1q_s32(od2,e1_2)); STORE32(x+23, vzip2q_s32(od2,e1_2));
        STORE32(x+27, vzip1q_s32(od3,e1_3)); STORE32(x+31, vzip2q_s32(od3,e1_3));
        STORE32(x+35, vzip1q_s32(od4,e1_4)); STORE32(x+39, vzip2q_s32(od4,e1_4));
        STORE32(x+43, vzip1q_s32(od5,e1_5)); STORE32(x+47, vzip2q_s32(od5,e1_5));
        STORE32(x+51, vzip1q_s32(od6,e1_6)); STORE32(x+55, vzip2q_s32(od6,e1_6));
        STORE32(x+59, vzip1q_s32(od7,e1_7)); x[63]=vgetq_lane_s32(od7,2);
    } else {
        x[0]=~vgetq_lane_s32(eh0,0); x[1]=~vgetq_lane_s32(od7,3); x[2]=~vgetq_lane_s32(e1_7,3);
        STORE32(x+3, vmvnq_s32(vzip1q_s32(od0,e1_0))); STORE32(x+7, vmvnq_s32(vzip2q_s32(od0,e1_0)));
        STORE32(x+11, vmvnq_s32(vzip1q_s32(od1,e1_1))); STORE32(x+15, vmvnq_s32(vzip2q_s32(od1,e1_1)));
        STORE32(x+19, vmvnq_s32(vzip1q_s32(od2,e1_2))); STORE32(x+23, vmvnq_s32(vzip2q_s32(od2,e1_2)));
        STORE32(x+27, vmvnq_s32(vzip1q_s32(od3,e1_3))); STORE32(x+31, vmvnq_s32(vzip2q_s32(od3,e1_3)));
        STORE32(x+35, vmvnq_s32(vzip1q_s32(od4,e1_4))); STORE32(x+39, vmvnq_s32(vzip2q_s32(od4,e1_4)));
        STORE32(x+43, vmvnq_s32(vzip1q_s32(od5,e1_5))); STORE32(x+47, vmvnq_s32(vzip2q_s32(od5,e1_5)));
        STORE32(x+51, vmvnq_s32(vzip1q_s32(od6,e1_6))); STORE32(x+55, vmvnq_s32(vzip2q_s32(od6,e1_6)));
        STORE32(x+59, vmvnq_s32(vzip1q_s32(od7,e1_7))); x[63]=~vgetq_lane_s32(od7,2);
    }
}

TTSORT_NOINLINE static void ttn32_sort_32to64(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16), v5=LOAD32(x+20), v6=LOAD32(x+24), v7=LOAD32(x+28);
    int32x4_t v8=ttn32_load_tail(x, 32, n), v9=ttn32_load_tail(x, 36, n);
    int32x4_t v10=ttn32_load_tail(x, 40, n), v11=ttn32_load_tail(x, 44, n);
    int32x4_t v12=ttn32_load_tail(x, 48, n), v13=ttn32_load_tail(x, 52, n);
    int32x4_t v14=ttn32_load_tail(x, 56, n), v15=ttn32_load_tail(x, 60, n);
    MINMAX32_N(v0,v13); MINMAX32_N(v1,v12); MINMAX32_N(v2,v15); MINMAX32_N(v3,v14);
    MINMAX32_N(v4,v8); MINMAX32_N(v5,v6); MINMAX32_N(v7,v11); MINMAX32_N(v9,v10);
    MINMAX32_N(v0,v5); MINMAX32_N(v1,v7); MINMAX32_N(v2,v9); MINMAX32_N(v3,v4);
    MINMAX32_N(v6,v13); MINMAX32_N(v8,v14); MINMAX32_N(v10,v15); MINMAX32_N(v11,v12);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v8);
    MINMAX32_N(v7,v9); MINMAX32_N(v10,v11); MINMAX32_N(v12,v13); MINMAX32_N(v14,v15);
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v10); MINMAX32_N(v5,v11);
    MINMAX32_N(v6,v7); MINMAX32_N(v8,v9); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15);
    MINMAX32_N(v1,v2); MINMAX32_N(v3,v12); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v8,v10); MINMAX32_N(v9,v11); MINMAX32_N(v13,v14); MINMAX32_N(v1,v4);
    MINMAX32_N(v2,v6); MINMAX32_N(v5,v8); MINMAX32_N(v7,v10); MINMAX32_N(v9,v13);
    MINMAX32_N(v11,v14); MINMAX32_N(v2,v4); MINMAX32_N(v3,v6); MINMAX32_N(v9,v12);
    MINMAX32_N(v11,v13); MINMAX32_N(v3,v5); MINMAX32_N(v6,v8); MINMAX32_N(v7,v9);
    MINMAX32_N(v10,v12); MINMAX32_N(v3,v4); MINMAX32_N(v5,v6); MINMAX32_N(v7,v8);
    MINMAX32_N(v9,v10); MINMAX32_N(v11,v12); MINMAX32_N(v6,v7); MINMAX32_N(v8,v9);
    TTN32_TRANSPOSE4(v0,v1,v2,v3);
    TTN32_TRANSPOSE4(v4,v5,v6,v7);
    TTN32_TRANSPOSE4(v8,v9,v10,v11);
    TTN32_TRANSPOSE4(v12,v13,v14,v15);
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v0,v2); MINMAX32_N(v1,v3);
    MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7);
    MINMAX32_N(v8,v9); MINMAX32_N(v10,v11); MINMAX32_N(v8,v10); MINMAX32_N(v9,v11);
    MINMAX32_N(v12,v13); MINMAX32_N(v14,v15); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15);
    MINMAX32_N(v9,v10); MINMAX32_N(v1,v2); MINMAX32_N(v13,v14); MINMAX32_N(v3,v12);
    MINMAX32_N(v11,v14); MINMAX32_N(v7,v13); MINMAX32_N(v1,v4); MINMAX32_N(v2,v8);
    MINMAX32_N(v5,v6); MINMAX32_N(v6,v9); MINMAX32_N(v2,v4); MINMAX32_N(v3,v8);
    MINMAX32_N(v5,v12); MINMAX32_N(v7,v12); MINMAX32_N(v6,v8); MINMAX32_N(v8,v10);
    MINMAX32_N(v3,v5); MINMAX32_N(v7,v9); MINMAX32_N(v11,v13); MINMAX32_N(v10,v12);
    MINMAX32_N(v3,v4); MINMAX32_N(v5,v6); MINMAX32_N(v9,v10); MINMAX32_N(v11,v12);
    MINMAX32_N(v7,v8);
    int32x4_t eh0=TTN32_ZIP1_64(v0,v1), oh0=TTN32_ZIP2_64(v0,v1);
    int32x4_t eh1=TTN32_ZIP1_64(v2,v3), oh1=TTN32_ZIP2_64(v2,v3);
    int32x4_t eh2=TTN32_ZIP1_64(v4,v5), oh2=TTN32_ZIP2_64(v4,v5);
    int32x4_t eh3=TTN32_ZIP1_64(v6,v7), oh3=TTN32_ZIP2_64(v6,v7);
    int32x4_t eh4=TTN32_ZIP1_64(v8,v9), oh4=TTN32_ZIP2_64(v8,v9);
    int32x4_t eh5=TTN32_ZIP1_64(v10,v11), oh5=TTN32_ZIP2_64(v10,v11);
    int32x4_t eh6=TTN32_ZIP1_64(v12,v13), oh6=TTN32_ZIP2_64(v12,v13);
    int32x4_t eh7=TTN32_ZIP1_64(v14,v15), oh7=TTN32_ZIP2_64(v14,v15);
    MINMAX32_N(oh0,eh1); MINMAX32_N(oh1,eh2); MINMAX32_N(oh2,eh3); MINMAX32_N(oh3,eh4); MINMAX32_N(oh4,eh5); MINMAX32_N(oh5,eh6); MINMAX32_N(oh6,eh7); 
    int32x4_t es0=vextq_s32(eh0,eh1,2); MINMAX32_N(oh0,es0);
    int32x4_t es1=vextq_s32(eh1,eh2,2); MINMAX32_N(oh1,es1);
    int32x4_t es2=vextq_s32(eh2,eh3,2); MINMAX32_N(oh2,es2);
    int32x4_t es3=vextq_s32(eh3,eh4,2); MINMAX32_N(oh3,es3);
    int32x4_t es4=vextq_s32(eh4,eh5,2); MINMAX32_N(oh4,es4);
    int32x4_t es5=vextq_s32(eh5,eh6,2); MINMAX32_N(oh5,es5);
    int32x4_t es6=vextq_s32(eh6,eh7,2); MINMAX32_N(oh6,es6);
    int32x4_t es7=TTN32_ZIP2_64(eh7,oh7); MINMAX32_N(oh7,es7);
    int32x4_t ev0=vtrn1q_s32(oh0,es0), od0=vtrn2q_s32(oh0,es0);
    int32x4_t ev1=vtrn1q_s32(oh1,es1), od1=vtrn2q_s32(oh1,es1);
    int32x4_t ev2=vtrn1q_s32(oh2,es2), od2=vtrn2q_s32(oh2,es2);
    int32x4_t ev3=vtrn1q_s32(oh3,es3), od3=vtrn2q_s32(oh3,es3);
    int32x4_t ev4=vtrn1q_s32(oh4,es4), od4=vtrn2q_s32(oh4,es4);
    int32x4_t ev5=vtrn1q_s32(oh5,es5), od5=vtrn2q_s32(oh5,es5);
    int32x4_t ev6=vtrn1q_s32(oh6,es6), od6=vtrn2q_s32(oh6,es6);
    int32x4_t ev7=vtrn1q_s32(oh7,es7), od7=vtrn2q_s32(oh7,es7);
    od7 = vsetq_lane_s32(vgetq_lane_s32(eh0, 1), od7, 3);
    int32x4_t e3_0=vextq_s32(ev0,ev1,2); MINMAX32_N(od0,e3_0);
    int32x4_t e3_1=vextq_s32(ev1,ev2,2); MINMAX32_N(od1,e3_1);
    int32x4_t e3_2=vextq_s32(ev2,ev3,2); MINMAX32_N(od2,e3_2);
    int32x4_t e3_3=vextq_s32(ev3,ev4,2); MINMAX32_N(od3,e3_3);
    int32x4_t e3_4=vextq_s32(ev4,ev5,2); MINMAX32_N(od4,e3_4);
    int32x4_t e3_5=vextq_s32(ev5,ev6,2); MINMAX32_N(od5,e3_5);
    int32x4_t e3_6=vextq_s32(ev6,ev7,2); MINMAX32_N(od6,e3_6);
    int32x4_t e3_7=vsetq_lane_s32(vgetq_lane_s32(ev7,2), od7, 0);
    e3_7=vsetq_lane_s32(vgetq_lane_s32(ev0,1), e3_7, 3);
    MINMAX32_N(od7,e3_7);
    int32x4_t e1_0=vextq_s32(e3_7,e3_0,3); MINMAX32_N(od0,e1_0);
    int32x4_t e1_1=vextq_s32(e3_0,e3_1,3); MINMAX32_N(od1,e1_1);
    int32x4_t e1_2=vextq_s32(e3_1,e3_2,3); MINMAX32_N(od2,e1_2);
    int32x4_t e1_3=vextq_s32(e3_2,e3_3,3); MINMAX32_N(od3,e1_3);
    int32x4_t e1_4=vextq_s32(e3_3,e3_4,3); MINMAX32_N(od4,e1_4);
    int32x4_t e1_5=vextq_s32(e3_4,e3_5,3); MINMAX32_N(od5,e1_5);
    int32x4_t e1_6=vextq_s32(e3_5,e3_6,3); MINMAX32_N(od6,e1_6);
    int32x4_t e1_7=vextq_s32(e3_6,e3_7,3);
    e1_7=vsetq_lane_s32(vgetq_lane_s32(od7,2), e1_7, 2);
    e1_7=vsetq_lane_s32(vgetq_lane_s32(ev0,0), e1_7, 3);
    MINMAX32_N(od7,e1_7);
    int32x4_t s0=vzip1q_s32(od0,e1_0), s1=vzip2q_s32(od0,e1_0);
    int32x4_t s2=vzip1q_s32(od1,e1_1), s3=vzip2q_s32(od1,e1_1);
    int32x4_t s4=vzip1q_s32(od2,e1_2), s5=vzip2q_s32(od2,e1_2);
    int32x4_t s6=vzip1q_s32(od3,e1_3), s7=vzip2q_s32(od3,e1_3);
    int32x4_t s8=vzip1q_s32(od4,e1_4), s9=vzip2q_s32(od4,e1_4);
    int32x4_t s10=vzip1q_s32(od5,e1_5), s11=vzip2q_s32(od5,e1_5);
    int32x4_t s12=vzip1q_s32(od6,e1_6), s13=vzip2q_s32(od6,e1_6);
    int32x4_t s14=vzip1q_s32(od7,e1_7);
    int32x4_t o0=vsetq_lane_s32(vgetq_lane_s32(od7,3), eh0, 1);
    o0=vsetq_lane_s32(vgetq_lane_s32(e1_7,3), o0, 2);
    o0=vsetq_lane_s32(vgetq_lane_s32(s0,0), o0, 3);
    int32x4_t o1=vextq_s32(s0,s1,1);
    int32x4_t o2=vextq_s32(s1,s2,1);
    int32x4_t o3=vextq_s32(s2,s3,1);
    int32x4_t o4=vextq_s32(s3,s4,1);
    int32x4_t o5=vextq_s32(s4,s5,1);
    int32x4_t o6=vextq_s32(s5,s6,1);
    int32x4_t o7=vextq_s32(s6,s7,1);
    int32x4_t o8=vextq_s32(s7,s8,1);
    int32x4_t o9=vextq_s32(s8,s9,1);
    int32x4_t o10=vextq_s32(s9,s10,1);
    int32x4_t o11=vextq_s32(s10,s11,1);
    int32x4_t o12=vextq_s32(s11,s12,1);
    int32x4_t o13=vextq_s32(s12,s13,1);
    int32x4_t o14=vextq_s32(s13,s14,1);
    int32x4_t o15=vextq_s32(s14, vextq_s32(od7,od7,2), 1);
    ttn32_store_tail(x, 60, n, o15);
    ttn32_store_tail(x, 56, n, o14);
    ttn32_store_tail(x, 52, n, o13);
    ttn32_store_tail(x, 48, n, o12);
    ttn32_store_tail(x, 44, n, o11);
    ttn32_store_tail(x, 40, n, o10);
    ttn32_store_tail(x, 36, n, o9);
    ttn32_store_tail(x, 32, n, o8);
    STORE32(x+28, o7);
    STORE32(x+24, o6);
    STORE32(x+20, o5);
    STORE32(x+16, o4);
    STORE32(x+12, o3);
    STORE32(x+8, o2);
    STORE32(x+4, o1);
    STORE32(x+0, o0);
}

TTSORT_NOINLINE static void ttn32_V_16(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    if (!down) {
        MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); 
        MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); 
        TTN32_V_FINISH_PAIR(v0, v1, 0);
        TTN32_V_FINISH_PAIR(v2, v3, 0);
    } else {
        MINMAX32_N(v2,v0); MINMAX32_N(v3,v1); 
        MINMAX32_N(v1,v0); MINMAX32_N(v3,v2); 
        TTN32_V_FINISH_PAIR(v0, v1, 1);
        TTN32_V_FINISH_PAIR(v2, v3, 1);
    }
    STORE32(x+0,v0); STORE32(x+4,v1); STORE32(x+8,v2); STORE32(x+12,v3);
}

TTSORT_NOINLINE static void ttn32_V_8to16(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x+0);
    int32x4_t v1=LOAD32(x+4);
    int32x4_t v2=ttn32_load_tail(x, 8, n);
    int32x4_t v3=ttn32_load_tail(x, 12, n);
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); 
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); 
    TTN32_V_FINISH_PAIR(v0, v1, 0);
    TTN32_V_FINISH_PAIR(v2, v3, 0);
    ttn32_store_tail(x, 12, n, v3);
    ttn32_store_tail(x, 8, n, v2);
    STORE32(x+4, v1);
    STORE32(x+0, v0);
}

TTSORT_NOINLINE static void ttn32_V_32(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16), v5=LOAD32(x+20), v6=LOAD32(x+24), v7=LOAD32(x+28);
    if (!down) {
        MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7); 
        MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7); 
        MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); 
        TTN32_V_FINISH_PAIR(v0, v1, 0);
        TTN32_V_FINISH_PAIR(v2, v3, 0);
        TTN32_V_FINISH_PAIR(v4, v5, 0);
        TTN32_V_FINISH_PAIR(v6, v7, 0);
    } else {
        MINMAX32_N(v4,v0); MINMAX32_N(v5,v1); MINMAX32_N(v6,v2); MINMAX32_N(v7,v3); 
        MINMAX32_N(v2,v0); MINMAX32_N(v3,v1); MINMAX32_N(v6,v4); MINMAX32_N(v7,v5); 
        MINMAX32_N(v1,v0); MINMAX32_N(v3,v2); MINMAX32_N(v5,v4); MINMAX32_N(v7,v6); 
        TTN32_V_FINISH_PAIR(v0, v1, 1);
        TTN32_V_FINISH_PAIR(v2, v3, 1);
        TTN32_V_FINISH_PAIR(v4, v5, 1);
        TTN32_V_FINISH_PAIR(v6, v7, 1);
    }
    STORE32(x+0,v0); STORE32(x+4,v1); STORE32(x+8,v2); STORE32(x+12,v3);
    STORE32(x+16,v4); STORE32(x+20,v5); STORE32(x+24,v6); STORE32(x+28,v7);
}

TTSORT_NOINLINE static void ttn32_V_16to32(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x+0);
    int32x4_t v1=LOAD32(x+4);
    int32x4_t v2=LOAD32(x+8);
    int32x4_t v3=LOAD32(x+12);
    int32x4_t v4=ttn32_load_tail(x, 16, n);
    int32x4_t v5=ttn32_load_tail(x, 20, n);
    int32x4_t v6=ttn32_load_tail(x, 24, n);
    int32x4_t v7=ttn32_load_tail(x, 28, n);
    MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7); 
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7); 
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); 
    TTN32_V_FINISH_PAIR(v0, v1, 0);
    TTN32_V_FINISH_PAIR(v2, v3, 0);
    TTN32_V_FINISH_PAIR(v4, v5, 0);
    TTN32_V_FINISH_PAIR(v6, v7, 0);
    ttn32_store_tail(x, 28, n, v7);
    ttn32_store_tail(x, 24, n, v6);
    ttn32_store_tail(x, 20, n, v5);
    ttn32_store_tail(x, 16, n, v4);
    STORE32(x+12, v3);
    STORE32(x+8, v2);
    STORE32(x+4, v1);
    STORE32(x+0, v0);
}

TTSORT_NOINLINE static void ttn32_V_64(int32_t *x, int down) {
    int32x4_t v0=LOAD32(x+0), v1=LOAD32(x+4), v2=LOAD32(x+8), v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16), v5=LOAD32(x+20), v6=LOAD32(x+24), v7=LOAD32(x+28);
    int32x4_t v8=LOAD32(x+32), v9=LOAD32(x+36), v10=LOAD32(x+40), v11=LOAD32(x+44);
    int32x4_t v12=LOAD32(x+48), v13=LOAD32(x+52), v14=LOAD32(x+56), v15=LOAD32(x+60);
    if (!down) {
        MINMAX32_N(v0,v8); MINMAX32_N(v1,v9); MINMAX32_N(v2,v10); MINMAX32_N(v3,v11); MINMAX32_N(v4,v12); MINMAX32_N(v5,v13); MINMAX32_N(v6,v14); MINMAX32_N(v7,v15); 
        MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7); MINMAX32_N(v8,v12); MINMAX32_N(v9,v13); MINMAX32_N(v10,v14); MINMAX32_N(v11,v15); 
        MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7); MINMAX32_N(v8,v10); MINMAX32_N(v9,v11); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15); 
        MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v8,v9); MINMAX32_N(v10,v11); MINMAX32_N(v12,v13); MINMAX32_N(v14,v15); 
        TTN32_V_FINISH_PAIR(v0, v1, 0);
        TTN32_V_FINISH_PAIR(v2, v3, 0);
        TTN32_V_FINISH_PAIR(v4, v5, 0);
        TTN32_V_FINISH_PAIR(v6, v7, 0);
        TTN32_V_FINISH_PAIR(v8, v9, 0);
        TTN32_V_FINISH_PAIR(v10, v11, 0);
        TTN32_V_FINISH_PAIR(v12, v13, 0);
        TTN32_V_FINISH_PAIR(v14, v15, 0);
    } else {
        MINMAX32_N(v8,v0); MINMAX32_N(v9,v1); MINMAX32_N(v10,v2); MINMAX32_N(v11,v3); MINMAX32_N(v12,v4); MINMAX32_N(v13,v5); MINMAX32_N(v14,v6); MINMAX32_N(v15,v7); 
        MINMAX32_N(v4,v0); MINMAX32_N(v5,v1); MINMAX32_N(v6,v2); MINMAX32_N(v7,v3); MINMAX32_N(v12,v8); MINMAX32_N(v13,v9); MINMAX32_N(v14,v10); MINMAX32_N(v15,v11); 
        MINMAX32_N(v2,v0); MINMAX32_N(v3,v1); MINMAX32_N(v6,v4); MINMAX32_N(v7,v5); MINMAX32_N(v10,v8); MINMAX32_N(v11,v9); MINMAX32_N(v14,v12); MINMAX32_N(v15,v13); 
        MINMAX32_N(v1,v0); MINMAX32_N(v3,v2); MINMAX32_N(v5,v4); MINMAX32_N(v7,v6); MINMAX32_N(v9,v8); MINMAX32_N(v11,v10); MINMAX32_N(v13,v12); MINMAX32_N(v15,v14); 
        TTN32_V_FINISH_PAIR(v0, v1, 1);
        TTN32_V_FINISH_PAIR(v2, v3, 1);
        TTN32_V_FINISH_PAIR(v4, v5, 1);
        TTN32_V_FINISH_PAIR(v6, v7, 1);
        TTN32_V_FINISH_PAIR(v8, v9, 1);
        TTN32_V_FINISH_PAIR(v10, v11, 1);
        TTN32_V_FINISH_PAIR(v12, v13, 1);
        TTN32_V_FINISH_PAIR(v14, v15, 1);
    }
    STORE32(x+0,v0); STORE32(x+4,v1); STORE32(x+8,v2); STORE32(x+12,v3);
    STORE32(x+16,v4); STORE32(x+20,v5); STORE32(x+24,v6); STORE32(x+28,v7);
    STORE32(x+32,v8); STORE32(x+36,v9); STORE32(x+40,v10); STORE32(x+44,v11);
    STORE32(x+48,v12); STORE32(x+52,v13); STORE32(x+56,v14); STORE32(x+60,v15);
}

TTSORT_NOINLINE static void ttn32_V_32to64(int32_t *x, long long n) {
    int32x4_t v0=LOAD32(x+0);
    int32x4_t v1=LOAD32(x+4);
    int32x4_t v2=LOAD32(x+8);
    int32x4_t v3=LOAD32(x+12);
    int32x4_t v4=LOAD32(x+16);
    int32x4_t v5=LOAD32(x+20);
    int32x4_t v6=LOAD32(x+24);
    int32x4_t v7=LOAD32(x+28);
    int32x4_t v8=ttn32_load_tail(x, 32, n);
    int32x4_t v9=ttn32_load_tail(x, 36, n);
    int32x4_t v10=ttn32_load_tail(x, 40, n);
    int32x4_t v11=ttn32_load_tail(x, 44, n);
    int32x4_t v12=ttn32_load_tail(x, 48, n);
    int32x4_t v13=ttn32_load_tail(x, 52, n);
    int32x4_t v14=ttn32_load_tail(x, 56, n);
    int32x4_t v15=ttn32_load_tail(x, 60, n);
    MINMAX32_N(v0,v8); MINMAX32_N(v1,v9); MINMAX32_N(v2,v10); MINMAX32_N(v3,v11); MINMAX32_N(v4,v12); MINMAX32_N(v5,v13); MINMAX32_N(v6,v14); MINMAX32_N(v7,v15); 
    MINMAX32_N(v0,v4); MINMAX32_N(v1,v5); MINMAX32_N(v2,v6); MINMAX32_N(v3,v7); MINMAX32_N(v8,v12); MINMAX32_N(v9,v13); MINMAX32_N(v10,v14); MINMAX32_N(v11,v15); 
    MINMAX32_N(v0,v2); MINMAX32_N(v1,v3); MINMAX32_N(v4,v6); MINMAX32_N(v5,v7); MINMAX32_N(v8,v10); MINMAX32_N(v9,v11); MINMAX32_N(v12,v14); MINMAX32_N(v13,v15); 
    MINMAX32_N(v0,v1); MINMAX32_N(v2,v3); MINMAX32_N(v4,v5); MINMAX32_N(v6,v7); MINMAX32_N(v8,v9); MINMAX32_N(v10,v11); MINMAX32_N(v12,v13); MINMAX32_N(v14,v15); 
    TTN32_V_FINISH_PAIR(v0, v1, 0);
    TTN32_V_FINISH_PAIR(v2, v3, 0);
    TTN32_V_FINISH_PAIR(v4, v5, 0);
    TTN32_V_FINISH_PAIR(v6, v7, 0);
    TTN32_V_FINISH_PAIR(v8, v9, 0);
    TTN32_V_FINISH_PAIR(v10, v11, 0);
    TTN32_V_FINISH_PAIR(v12, v13, 0);
    TTN32_V_FINISH_PAIR(v14, v15, 0);
    ttn32_store_tail(x, 60, n, v15);
    ttn32_store_tail(x, 56, n, v14);
    ttn32_store_tail(x, 52, n, v13);
    ttn32_store_tail(x, 48, n, v12);
    ttn32_store_tail(x, 44, n, v11);
    ttn32_store_tail(x, 40, n, v10);
    ttn32_store_tail(x, 36, n, v9);
    ttn32_store_tail(x, 32, n, v8);
    STORE32(x+28, v7);
    STORE32(x+24, v6);
    STORE32(x+20, v5);
    STORE32(x+16, v4);
    STORE32(x+12, v3);
    STORE32(x+8, v2);
    STORE32(x+4, v1);
    STORE32(x+0, v0);
}

static void ttn32_vpm_finish_buf(int32_t *x, int32_t *tmp, long long M, int down) {
    ttn32_vpm_vsort(x, M);
    for (long long k = 0; k < (M >> 1); k++) {
        int32x4_t vk = LOAD32(x + 4*k), vm = LOAD32(x + 4*(M-1-k));
        ttn32_r1(&vk, &vm);
        STORE32(x + 4*k, vk); STORE32(x + 4*(M-1-k), vm);
    }
    ttn32_vmerge_up(x, M);
    for (long long k = 0; k < (M >> 1); k++) {
        int32x4_t vk = LOAD32(x + 4*k), vm = LOAD32(x + 4*(M-1-k));
        ttn32_r2(&vk, &vm);
        STORE32(tmp + 4*k, vk); STORE32(tmp + 4*(M-1-k), vm);
    }
    ttn32_vmerge_up(tmp, M);
    for (long long r = 0; r < M; r += 4) {
        int32x4_t r0=LOAD32(tmp+4*(r+0)), r1=LOAD32(tmp+4*(r+1)), r2=LOAD32(tmp+4*(r+2)), r3=LOAD32(tmp+4*(r+3));
        TTN32_TRANSPOSE4(r0, r1, r2, r3);
        if (!down) {
            STORE32(x+0*M+r, r0); STORE32(x+1*M+r, r1); STORE32(x+2*M+r, r2); STORE32(x+3*M+r, r3);
        } else {
            long long dr = M - 4 - r;
            STORE32(x+3*M+dr, rev4_i32(r0)); STORE32(x+2*M+dr, rev4_i32(r1));
            STORE32(x+1*M+dr, rev4_i32(r2)); STORE32(x+0*M+dr, rev4_i32(r3));
        }
    }
}

#if TTSORT_MAX_STACK_BYTES >= 2048
TTSORT_NOINLINE static void ttn32_vpm_leaf_small(int32_t *x, long long n, int down) {
    TTSORT_ALIGN64 int32_t tmp[512];
    ttn32_vpm_finish_buf(x, tmp, n >> 2, down);
    ttsort_secure_zero(tmp, (size_t)n * sizeof *tmp);
}
#endif
#if TTSORT_MAX_STACK_BYTES >= 16384
TTSORT_NOINLINE static void ttn32_vpm_leaf_l1(int32_t *x, long long n, int down) {
    TTSORT_ALIGN64 int32_t tmp[4096];
    ttn32_vpm_finish_buf(x, tmp, n >> 2, down);
    ttsort_secure_zero(tmp, (size_t)n * sizeof *tmp);
}
#endif

TTSORT_NOINLINE static void ttn32_V_8(int32_t *x, int down) {
    int32x4_t v0 = LOAD32(x), v1 = LOAD32(x + 4);
    if (!down) { MINMAX32_N(v0, v1); TTN32_V_FINISH_PAIR(v0, v1, 0); }
    else       { MINMAX32_N(v1, v0); TTN32_V_FINISH_PAIR(v0, v1, 1); }
    STORE32(x, v0); STORE32(x + 4, v1);
}

static void ttn32_V_pow2(int32_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n == 2)  { if (!down) SCALAR_MINMAX32(x[0], x[1]); else SCALAR_MINMAX32(x[1], x[0]); return; }
    if (n == 4)  { int32x4_t v = ttn32_V_4_reg(LOAD32(x)); if (down) v = rev4_i32(v); STORE32(x, v); return; }
    if (n == 8)  { ttn32_V_8(x, down); return; }
    if (n == 16) { ttn32_V_16(x, down); return; }
    if (n == 32) { ttn32_V_32(x, down); return; }
    if (n == 64) { ttn32_V_64(x, down); return; }
    if (n == 128){
        if (!down) ttn32_3stage_8_up(x, 16, 16); else ttn32_3stage_8_down(x, 16);
        for (int i = 0; i < 8; i++) ttn32_V_16(x + 16*i, down);
        return;
    }
    if (n == 256){
        ttn32_2stage_4(x, 64, down);
        for (int i = 0; i < 4; i++) ttn32_V_64(x + 64*i, down);
        return;
    }
    if (n >= 32768) {
        long long p = n >> 2;
        ttn32_2stage_4(x, p, down);
        for (int i = 0; i < 4; i++) ttn32_V_pow2(x + p*i, p, down);
        return;
    }
    long long p = n >> 3;
    if (!down) ttn32_3stage_8_up(x, p, p); else ttn32_3stage_8_down(x, p);
    for (int i = 0; i < 8; i++) ttn32_V_pow2(x + p*i, p, down);
}

static void ttn32_sort_pow2(int32_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n == 2)   { if (!down) SCALAR_MINMAX32(x[0], x[1]); else SCALAR_MINMAX32(x[1], x[0]); return; }
    if (n == 4)   { int32x4_t v = ttn32_sort_4_reg(LOAD32(x)); if (down) v = rev4_i32(v); STORE32(x, v); return; }
    if (n == 8)   { ttn32_sort_8(x, down); return; }
    if (n == 16)  { ttn32_sort_16(x, down); return; }
    if (n == 32)  { ttn32_sort_32(x, down); return; }
    if (n == 64)  { ttn32_sort_64(x, down); return; }
    if (n == 128) {
        ttn32_sort_64(x, !down);
        ttn32_sort_64(x + 64, down);
        ttn32_V_pow2(x, 128, down);
        return;
    }
#if TTSORT_MAX_STACK_BYTES >= 2048
    if (n <= 512) { ttn32_vpm_leaf_small(x, n, down); return; }
#endif
#if TTSORT_MAX_STACK_BYTES >= 16384
    if (n <= 4096){ ttn32_vpm_leaf_l1(x, n, down); return; }
#endif
    long long h = n >> 1;
    ttn32_sort_pow2(x, h, !down);
    ttn32_sort_pow2(x + h, h, down);
    ttn32_V_pow2(x, n, down);
}

static inline void ttn32_pad_in(int32_t *buf, const int32_t *x, long long n, long long cap) {
    int32x4_t inf = vdupq_n_s32(INT32_MAX);
    long long k = n & ~3LL;
    for (long long i = 0; i < k; i += 4) STORE32(buf + i, LOAD32(x + i));
    int32x4_t v = LOAD32(x + n - 4);
    int32x4_t tail;
    switch (n & 3) {
        case 1:  tail = vextq_s32(v, inf, 3); break;
        case 2:  tail = vextq_s32(v, inf, 2); break;
        case 3:  tail = vextq_s32(v, inf, 1); break;
        default: tail = inf; break;
    }
    STORE32(buf + k, tail);
    for (long long i = k + 4; i < cap; i += 4) STORE32(buf + i, inf);
}

static inline void ttn32_pad_out(int32_t *x, const int32_t *buf, long long n) {
    for (long long i = 0; i + 4 < n; i += 4) STORE32(x + i, LOAD32(buf + i));
    STORE32(x + n - 4, LOAD32(buf + n - 4));
}

static void ttn32_sort_3q2(int32_t *x, long long q) {
    long long r = q >> 2;
    ttn32_sort_pow2(x, 4 * r, 1);
    ttn32_sort_pow2(x + 4 * r, 2 * r, 0);
    ttn32_3stage_6_up(x, r, r);
    for (int i = 0; i < 6; i++) ttn32_V_pow2(x + i * r, r, 0);
}

TTSORT_NOINLINE static void ttn32_sort_pad(int32_t *x, long long n, long long cap) {
    TTSORT_ALIGN64 int32_t buf[1024];
    ttn32_pad_in(buf, x, n, cap);
    ttn32_sort_pow2(buf, cap, 0);
    ttn32_pad_out(x, buf, n);
    ttsort_secure_zero(buf, (size_t)cap * sizeof *buf);
}

void ttsort_neon_int32(int32_t *x, long long n) {
    if (n <= 1) return;
    if (!(n & (n - 1))) {
        switch (n) {
            case 2: ttsort_sort_small32(x, 2); return;
            case 4: STORE32(x, ttn32_sort_4_reg(LOAD32(x))); return;
            case 8: ttn32_sort_8(x, 0); return;
            case 16: ttn32_sort_16(x, 0); return;
            case 32: ttn32_sort_32(x, 0); return;
            case 64: ttn32_sort_64(x, 0); return;
            default: ttn32_sort_pow2(x, n, 0); return;
        }
    }
    if (n <= 7)   { ttsort_sort_small32(x, n); return; }
    if (n < 16)   { ttn32_sort_8to16(x, n); return; }
    if (n < 32)   { ttn32_sort_16to32(x, n); return; }
    if (n >= 48 && n < 64)   { ttn32_sort_32to64(x, n); return; }
    if (n >= 193 && n < 256) { ttn32_sort_pad(x, n, 256); return; }
    if (n >= 385 && n < 512) { ttn32_sort_pad(x, n, 512); return; }
    if (n >= 769 && n < 1024){ ttn32_sort_pad(x, n, 1024); return; }

    long long q = 32;
    while (q < n - q) q <<= 1;
    if (n == q + (q >> 1)) {
        ttn32_sort_3q2(x, q);
        return;
    }
    if (n >= 512 && n <= q + (q >> 1) + (q >> 2)) {
        long long m = (q >> 1) + (q >> 2);
        long long r = q >> 3;
        ttn32_sort_pow2(x, 4 * r, 0);
        ttn32_sort_pow2(x + 4 * r, 2 * r, 1);
        ttn32_3stage_6_down(x, r);
        for (int i = 0; i < 6; i++) ttn32_V_pow2(x + i * r, r, 1);
        ttsort_neon_int32(x + m, n - m);
    } else {
        ttn32_sort_pow2(x, q, 1);
        ttsort_neon_int32(x + q, n - q);
    }
    ttn32_V_sort(x, q, n);
}

void ttsort_neon_int32_down(int32_t *x, long long n) {
    if (n <= 1) return;
    if (!(n & (n - 1)) && n >= 4) { ttn32_sort_pow2(x, n, 1); return; }
    ttsort_neon_int32(x, n); ttn32_reverse(x, n);
}
void ttsort_neon_uint32(uint32_t *x, long long n) {
    if (n <= 1) return;
    uint32x4_t sign = vdupq_n_u32(0x80000000u);
    long long i = 0;
    for (; i + 4 <= n; i += 4) vst1q_u32(x+i, veorq_u32(vld1q_u32(x+i), sign));
    for (; i < n; i++) x[i] ^= 0x80000000u;
    ttsort_neon_int32((int32_t *)x, n);
    for (i = 0; i + 4 <= n; i += 4) vst1q_u32(x+i, veorq_u32(vld1q_u32(x+i), sign));
    for (; i < n; i++) x[i] ^= 0x80000000u;
}
void ttsort_neon_uint32_down(uint32_t *x, long long n) {
    if (n <= 1) return;
    ttsort_neon_uint32(x, n); ttn32_reverse((int32_t *)x, n);
}
static inline void ttn32_float_flip(float *x, long long n) {
    long long i = 0;
    for (; i + 4 <= n; i += 4) {
        int32x4_t v = LOAD32(x+i);
        uint32x4_t m = vshrq_n_u32(vreinterpretq_u32_s32(vshrq_n_s32(v, 31)), 1);
        STORE32(x+i, vreinterpretq_s32_u32(veorq_u32(vreinterpretq_u32_s32(v), m)));
    }
    ttsort_flip_f32_scalar(x, i, n);
}
void ttsort_neon_float32(float *x, long long n) {
    if (n <= 1) return;
    ttn32_float_flip(x, n); ttsort_neon_int32((int32_t *)x, n); ttn32_float_flip(x, n);
}
void ttsort_neon_float32_down(float *x, long long n) {
    if (n <= 1) return;
    ttsort_neon_float32(x, n); ttn32_reverse((int32_t *)x, n);
}

#define LM_PFX        ttn64
#define LM_TY         int64_t
#define LM_VEC        int64x2_t
#define LM_LOAD       LOAD64
#define LM_STORE      STORE64
#define LM_MM         MINMAX64_N
#define LM_SCALAR_MM  ttsort_ct_minmax64
#define LM_TAIL_LOAD  ttn64_tail_load
#define LM_TAIL_STORE ttn64_tail_store
#define LM_LANES      2
#define LM_MIN_Q      16
#define LM_EMIT_1STAGE_2 1
#include "ttsort_merge.inc"

/* int64x2 horizontal round, in-register leaves, and VPM-Sort */

static inline int64x2_t ttn64_V_2_reg(int64x2_t v) {
    int64x2_t p = rev2_i64(v);
    uint64x2_t m = vcgtq_s64(v, p);
    int64x2_t lo = vbslq_s64(m, p, v), hi = vbslq_s64(m, v, p);
    return vtrn1q_s64(lo, rev2_i64(hi));
}

static inline void ttn64_r1(int64x2_t *vk, int64x2_t *vm) {
    int64x2_t a = *vk, vp = rev2_i64(*vm);
    uint64x2_t m = vcgtq_s64(a, vp);
    int64x2_t lo = vbslq_s64(m, vp, a), hi = vbslq_s64(m, a, vp);
    *vk = vtrn1q_s64(lo, rev2_i64(hi));
    *vm = rev2_i64(vtrn1q_s64(hi, rev2_i64(lo)));
}

TTSORT_NOINLINE static void ttn64_sort_4(int64_t *x, int down) {
    int64x2_t v0 = LOAD64(x), v1 = LOAD64(x + 2);
    MINMAX64_N(v0, v1);
    ttn64_r1(&v0, &v1); MINMAX64_N(v0, v1);
    int64x2_t o0 = vtrn1q_s64(v0, v1), o1 = vtrn2q_s64(v0, v1);
    if (!down) { STORE64(x, o0); STORE64(x + 2, o1); }
    else       { STORE64(x, rev2_i64(o1)); STORE64(x + 2, rev2_i64(o0)); }
}

TTSORT_NOINLINE static void ttn64_sort_8(int64_t *x, int down) {
    int64x2_t v0 = LOAD64(x), v1 = LOAD64(x + 2), v2 = LOAD64(x + 4), v3 = LOAD64(x + 6);
    MINMAX64_N(v0, v1); MINMAX64_N(v2, v3); MINMAX64_N(v0, v2); MINMAX64_N(v1, v3); MINMAX64_N(v1, v2);
    ttn64_r1(&v0, &v3); ttn64_r1(&v1, &v2);
    MINMAX64_N(v0, v2); MINMAX64_N(v1, v3); MINMAX64_N(v0, v1); MINMAX64_N(v2, v3);
    int64x2_t a0 = vtrn1q_s64(v0, v1), a1 = vtrn2q_s64(v0, v1);
    int64x2_t b0 = vtrn1q_s64(v2, v3), b1 = vtrn2q_s64(v2, v3);
    if (!down) {
        STORE64(x, a0); STORE64(x + 2, b0); STORE64(x + 4, a1); STORE64(x + 6, b1);
    } else {
        STORE64(x, rev2_i64(b1)); STORE64(x + 2, rev2_i64(a1));
        STORE64(x + 4, rev2_i64(b0)); STORE64(x + 6, rev2_i64(a0));
    }
}

TTSORT_NOINLINE static void ttn64_sort_16(int64_t *x, int down) {
    int64x2_t v0=LOAD64(x+0), v1=LOAD64(x+2), v2=LOAD64(x+4), v3=LOAD64(x+6);
    int64x2_t v4=LOAD64(x+8), v5=LOAD64(x+10), v6=LOAD64(x+12), v7=LOAD64(x+14);
    MINMAX64_N(v0,v2); MINMAX64_N(v1,v3); MINMAX64_N(v4,v6); MINMAX64_N(v5,v7);
    MINMAX64_N(v0,v4); MINMAX64_N(v1,v5); MINMAX64_N(v2,v6); MINMAX64_N(v3,v7);
    MINMAX64_N(v0,v1); MINMAX64_N(v2,v3); MINMAX64_N(v4,v5); MINMAX64_N(v6,v7);
    MINMAX64_N(v2,v4); MINMAX64_N(v3,v5); MINMAX64_N(v1,v4); MINMAX64_N(v3,v6);
    MINMAX64_N(v1,v2); MINMAX64_N(v3,v4); MINMAX64_N(v5,v6);
    ttn64_r1(&v0,&v7); ttn64_r1(&v1,&v6); ttn64_r1(&v2,&v5); ttn64_r1(&v3,&v4);
    MINMAX64_N(v0,v4); MINMAX64_N(v1,v5); MINMAX64_N(v2,v6); MINMAX64_N(v3,v7);
    MINMAX64_N(v0,v2); MINMAX64_N(v1,v3); MINMAX64_N(v4,v6); MINMAX64_N(v5,v7);
    MINMAX64_N(v0,v1); MINMAX64_N(v2,v3); MINMAX64_N(v4,v5); MINMAX64_N(v6,v7);
    int64x2_t a0=vtrn1q_s64(v0,v1), a1=vtrn2q_s64(v0,v1);
    int64x2_t b0=vtrn1q_s64(v2,v3), b1=vtrn2q_s64(v2,v3);
    int64x2_t c0=vtrn1q_s64(v4,v5), c1=vtrn2q_s64(v4,v5);
    int64x2_t d0=vtrn1q_s64(v6,v7), d1=vtrn2q_s64(v6,v7);
    if (!down) {
        STORE64(x+0,a0); STORE64(x+2,b0); STORE64(x+4,c0); STORE64(x+6,d0);
        STORE64(x+8,a1); STORE64(x+10,b1); STORE64(x+12,c1); STORE64(x+14,d1);
    } else {
        STORE64(x+14,rev2_i64(a0)); STORE64(x+12,rev2_i64(b0));
        STORE64(x+10,rev2_i64(c0)); STORE64(x+8,rev2_i64(d0));
        STORE64(x+6,rev2_i64(a1));  STORE64(x+4,rev2_i64(b1));
        STORE64(x+2,rev2_i64(c1));  STORE64(x+0,rev2_i64(d1));
    }
}

TTSORT_NOINLINE static void ttn64_sort_32(int64_t *x, int down) {
    int64x2_t v0=LOAD64(x+0), v1=LOAD64(x+2), v2=LOAD64(x+4), v3=LOAD64(x+6);
    int64x2_t v4=LOAD64(x+8), v5=LOAD64(x+10), v6=LOAD64(x+12), v7=LOAD64(x+14);
    int64x2_t v8=LOAD64(x+16), v9=LOAD64(x+18), v10=LOAD64(x+20), v11=LOAD64(x+22);
    int64x2_t v12=LOAD64(x+24), v13=LOAD64(x+26), v14=LOAD64(x+28), v15=LOAD64(x+30);
    MINMAX64_N(v0,v13); MINMAX64_N(v1,v12); MINMAX64_N(v2,v15); MINMAX64_N(v3,v14);
    MINMAX64_N(v4,v8); MINMAX64_N(v5,v6); MINMAX64_N(v7,v11); MINMAX64_N(v9,v10);
    MINMAX64_N(v0,v5); MINMAX64_N(v1,v7); MINMAX64_N(v2,v9); MINMAX64_N(v3,v4);
    MINMAX64_N(v6,v13); MINMAX64_N(v8,v14); MINMAX64_N(v10,v15); MINMAX64_N(v11,v12);
    MINMAX64_N(v0,v1); MINMAX64_N(v2,v3); MINMAX64_N(v4,v5); MINMAX64_N(v6,v8);
    MINMAX64_N(v7,v9); MINMAX64_N(v10,v11); MINMAX64_N(v12,v13); MINMAX64_N(v14,v15);
    MINMAX64_N(v0,v2); MINMAX64_N(v1,v3); MINMAX64_N(v4,v10); MINMAX64_N(v5,v11);
    MINMAX64_N(v6,v7); MINMAX64_N(v8,v9); MINMAX64_N(v12,v14); MINMAX64_N(v13,v15);
    MINMAX64_N(v1,v2); MINMAX64_N(v3,v12); MINMAX64_N(v4,v6); MINMAX64_N(v5,v7);
    MINMAX64_N(v8,v10); MINMAX64_N(v9,v11); MINMAX64_N(v13,v14); MINMAX64_N(v1,v4);
    MINMAX64_N(v2,v6); MINMAX64_N(v5,v8); MINMAX64_N(v7,v10); MINMAX64_N(v9,v13);
    MINMAX64_N(v11,v14); MINMAX64_N(v2,v4); MINMAX64_N(v3,v6); MINMAX64_N(v9,v12);
    MINMAX64_N(v11,v13); MINMAX64_N(v3,v5); MINMAX64_N(v6,v8); MINMAX64_N(v7,v9);
    MINMAX64_N(v10,v12); MINMAX64_N(v3,v4); MINMAX64_N(v5,v6); MINMAX64_N(v7,v8);
    MINMAX64_N(v9,v10); MINMAX64_N(v11,v12); MINMAX64_N(v6,v7); MINMAX64_N(v8,v9);
    ttn64_r1(&v0,&v15); ttn64_r1(&v1,&v14); ttn64_r1(&v2,&v13); ttn64_r1(&v3,&v12);
    ttn64_r1(&v4,&v11); ttn64_r1(&v5,&v10); ttn64_r1(&v6,&v9); ttn64_r1(&v7,&v8);
    MINMAX64_N(v0,v8); MINMAX64_N(v1,v9); MINMAX64_N(v2,v10); MINMAX64_N(v3,v11);
    MINMAX64_N(v4,v12); MINMAX64_N(v5,v13); MINMAX64_N(v6,v14); MINMAX64_N(v7,v15);
    MINMAX64_N(v0,v4); MINMAX64_N(v1,v5); MINMAX64_N(v2,v6); MINMAX64_N(v3,v7);
    MINMAX64_N(v8,v12); MINMAX64_N(v9,v13); MINMAX64_N(v10,v14); MINMAX64_N(v11,v15);
    MINMAX64_N(v0,v2); MINMAX64_N(v1,v3); MINMAX64_N(v4,v6); MINMAX64_N(v5,v7);
    MINMAX64_N(v8,v10); MINMAX64_N(v9,v11); MINMAX64_N(v12,v14); MINMAX64_N(v13,v15);
    MINMAX64_N(v0,v1); MINMAX64_N(v2,v3); MINMAX64_N(v4,v5); MINMAX64_N(v6,v7);
    MINMAX64_N(v8,v9); MINMAX64_N(v10,v11); MINMAX64_N(v12,v13); MINMAX64_N(v14,v15);
    if (!down) {
        STORE64(x+0, vtrn1q_s64(v0,v1)); STORE64(x+16, vtrn2q_s64(v0,v1));
        STORE64(x+2, vtrn1q_s64(v2,v3)); STORE64(x+18, vtrn2q_s64(v2,v3));
        STORE64(x+4, vtrn1q_s64(v4,v5)); STORE64(x+20, vtrn2q_s64(v4,v5));
        STORE64(x+6, vtrn1q_s64(v6,v7)); STORE64(x+22, vtrn2q_s64(v6,v7));
        STORE64(x+8, vtrn1q_s64(v8,v9)); STORE64(x+24, vtrn2q_s64(v8,v9));
        STORE64(x+10, vtrn1q_s64(v10,v11)); STORE64(x+26, vtrn2q_s64(v10,v11));
        STORE64(x+12, vtrn1q_s64(v12,v13)); STORE64(x+28, vtrn2q_s64(v12,v13));
        STORE64(x+14, vtrn1q_s64(v14,v15)); STORE64(x+30, vtrn2q_s64(v14,v15));
    } else {
        STORE64(x+30, rev2_i64(vtrn1q_s64(v0,v1))); STORE64(x+14, rev2_i64(vtrn2q_s64(v0,v1)));
        STORE64(x+28, rev2_i64(vtrn1q_s64(v2,v3))); STORE64(x+12, rev2_i64(vtrn2q_s64(v2,v3)));
        STORE64(x+26, rev2_i64(vtrn1q_s64(v4,v5))); STORE64(x+10, rev2_i64(vtrn2q_s64(v4,v5)));
        STORE64(x+24, rev2_i64(vtrn1q_s64(v6,v7))); STORE64(x+8, rev2_i64(vtrn2q_s64(v6,v7)));
        STORE64(x+22, rev2_i64(vtrn1q_s64(v8,v9))); STORE64(x+6, rev2_i64(vtrn2q_s64(v8,v9)));
        STORE64(x+20, rev2_i64(vtrn1q_s64(v10,v11))); STORE64(x+4, rev2_i64(vtrn2q_s64(v10,v11)));
        STORE64(x+18, rev2_i64(vtrn1q_s64(v12,v13))); STORE64(x+2, rev2_i64(vtrn2q_s64(v12,v13)));
        STORE64(x+16, rev2_i64(vtrn1q_s64(v14,v15))); STORE64(x+0, rev2_i64(vtrn2q_s64(v14,v15)));
    }
}

static void ttn64_vpm_finish_buf(int64_t *x, int64_t *tmp, long long M, int down) {
    ttn64_vpm_vsort(x, M);
    for (long long k = 0; k < (M >> 1); k++) {
        int64x2_t vk = LOAD64(x + 2*k), vm = LOAD64(x + 2*(M-1-k));
        ttn64_r1(&vk, &vm);
        STORE64(tmp + 2*k, vk); STORE64(tmp + 2*(M-1-k), vm);
    }
    ttn64_vmerge_up(tmp, M);
    for (long long r = 0; r < M; r += 2) {
        int64x2_t r0 = LOAD64(tmp + 2*r), r1 = LOAD64(tmp + 2*(r+1));
        int64x2_t o0 = vtrn1q_s64(r0, r1), o1 = vtrn2q_s64(r0, r1);
        if (!down) {
            STORE64(x + 0*M + r, o0); STORE64(x + 1*M + r, o1);
        } else {
            long long dr = M - 2 - r;
            STORE64(x + 1*M + dr, rev2_i64(o0)); STORE64(x + 0*M + dr, rev2_i64(o1));
        }
    }
}

#if TTSORT_MAX_STACK_BYTES >= 2048
TTSORT_NOINLINE static void ttn64_vpm_leaf_small(int64_t *x, long long n, int down) {
    TTSORT_ALIGN64 int64_t tmp[256];
    ttn64_vpm_finish_buf(x, tmp, n >> 1, down);
    ttsort_secure_zero(tmp, (size_t)n * sizeof *tmp);
}
#endif
#if TTSORT_MAX_STACK_BYTES >= 16384
TTSORT_NOINLINE static void ttn64_vpm_leaf_l1(int64_t *x, long long n, int down) {
    TTSORT_ALIGN64 int64_t tmp[2048];
    ttn64_vpm_finish_buf(x, tmp, n >> 1, down);
    ttsort_secure_zero(tmp, (size_t)n * sizeof *tmp);
}
#endif

TTSORT_NOINLINE static void ttn64_V_4(int64_t *x, int down) {
    int64x2_t v0 = LOAD64(x), v1 = LOAD64(x + 2);
    if (!down) { MINMAX64_N(v0, v1); STORE64(x, ttn64_V_2_reg(v0)); STORE64(x + 2, ttn64_V_2_reg(v1)); }
    else       { MINMAX64_N(v1, v0); STORE64(x, rev2_i64(ttn64_V_2_reg(v0))); STORE64(x + 2, rev2_i64(ttn64_V_2_reg(v1))); }
}

TTSORT_NOINLINE static void ttn64_V_8(int64_t *x, int down) {
    int64x2_t v0 = LOAD64(x), v1 = LOAD64(x + 2), v2 = LOAD64(x + 4), v3 = LOAD64(x + 6);
    if (!down) {
        MINMAX64_N(v0, v2); MINMAX64_N(v1, v3); MINMAX64_N(v0, v1); MINMAX64_N(v2, v3);
        STORE64(x, ttn64_V_2_reg(v0)); STORE64(x + 2, ttn64_V_2_reg(v1));
        STORE64(x + 4, ttn64_V_2_reg(v2)); STORE64(x + 6, ttn64_V_2_reg(v3));
    } else {
        MINMAX64_N(v2, v0); MINMAX64_N(v3, v1); MINMAX64_N(v1, v0); MINMAX64_N(v3, v2);
        STORE64(x, rev2_i64(ttn64_V_2_reg(v0))); STORE64(x + 2, rev2_i64(ttn64_V_2_reg(v1)));
        STORE64(x + 4, rev2_i64(ttn64_V_2_reg(v2))); STORE64(x + 6, rev2_i64(ttn64_V_2_reg(v3)));
    }
}

TTSORT_NOINLINE static void ttn64_V_16(int64_t *x, int down) {
    int64x2_t v0=LOAD64(x+0), v1=LOAD64(x+2), v2=LOAD64(x+4), v3=LOAD64(x+6);
    int64x2_t v4=LOAD64(x+8), v5=LOAD64(x+10), v6=LOAD64(x+12), v7=LOAD64(x+14);
    if (!down) {
        MINMAX64_N(v0,v4); MINMAX64_N(v1,v5); MINMAX64_N(v2,v6); MINMAX64_N(v3,v7);
        MINMAX64_N(v0,v2); MINMAX64_N(v1,v3); MINMAX64_N(v4,v6); MINMAX64_N(v5,v7);
        MINMAX64_N(v0,v1); MINMAX64_N(v2,v3); MINMAX64_N(v4,v5); MINMAX64_N(v6,v7);
        STORE64(x+0, ttn64_V_2_reg(v0)); STORE64(x+2, ttn64_V_2_reg(v1));
        STORE64(x+4, ttn64_V_2_reg(v2)); STORE64(x+6, ttn64_V_2_reg(v3));
        STORE64(x+8, ttn64_V_2_reg(v4)); STORE64(x+10, ttn64_V_2_reg(v5));
        STORE64(x+12, ttn64_V_2_reg(v6)); STORE64(x+14, ttn64_V_2_reg(v7));
    } else {
        MINMAX64_N(v4,v0); MINMAX64_N(v5,v1); MINMAX64_N(v6,v2); MINMAX64_N(v7,v3);
        MINMAX64_N(v2,v0); MINMAX64_N(v3,v1); MINMAX64_N(v6,v4); MINMAX64_N(v7,v5);
        MINMAX64_N(v1,v0); MINMAX64_N(v3,v2); MINMAX64_N(v5,v4); MINMAX64_N(v7,v6);
        STORE64(x+0, rev2_i64(ttn64_V_2_reg(v0))); STORE64(x+2, rev2_i64(ttn64_V_2_reg(v1)));
        STORE64(x+4, rev2_i64(ttn64_V_2_reg(v2))); STORE64(x+6, rev2_i64(ttn64_V_2_reg(v3)));
        STORE64(x+8, rev2_i64(ttn64_V_2_reg(v4))); STORE64(x+10, rev2_i64(ttn64_V_2_reg(v5)));
        STORE64(x+12, rev2_i64(ttn64_V_2_reg(v6))); STORE64(x+14, rev2_i64(ttn64_V_2_reg(v7)));
    }
}

static void ttn64_V_pow2(int64_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n == 2)  { if (!down) SCALAR_MINMAX64(x[0], x[1]); else SCALAR_MINMAX64(x[1], x[0]); return; }
    if (n == 4)  { ttn64_V_4(x, down); return; }
    if (n == 8)  { ttn64_V_8(x, down); return; }
    if (n == 16) { ttn64_V_16(x, down); return; }
    if (n == 32) { ttn64_1stage_2(x, 16, down); ttn64_V_16(x, down); ttn64_V_16(x + 16, down); return; }
    if (n == 64) { ttn64_2stage_4(x, 16, down); for (int i = 0; i < 4; i++) ttn64_V_16(x + 16*i, down); return; }
    if (n >= 16384) {
        long long p = n >> 2;
        ttn64_2stage_4(x, p, down);
        for (int i = 0; i < 4; i++) ttn64_V_pow2(x + p*i, p, down);
        return;
    }
    long long p = n >> 3;
    if (!down) ttn64_3stage_8_up(x, p, p); else ttn64_3stage_8_down(x, p);
    for (int i = 0; i < 8; i++) ttn64_V_pow2(x + p*i, p, down);
}

static void ttn64_sort_pow2(int64_t *x, long long n, int down) {
    if (n <= 1) return;
    if (n == 2)   { if (!down) SCALAR_MINMAX64(x[0], x[1]); else SCALAR_MINMAX64(x[1], x[0]); return; }
    if (n == 4)   { ttn64_sort_4(x, down); return; }
    if (n == 8)   { ttn64_sort_8(x, down); return; }
    if (n == 16)  { ttn64_sort_16(x, down); return; }
    if (n == 32)  { ttn64_sort_32(x, down); return; }
#if TTSORT_MAX_STACK_BYTES >= 2048
    if (n <= 256) { ttn64_vpm_leaf_small(x, n, down); return; }
#endif
#if TTSORT_MAX_STACK_BYTES >= 16384
    if (n <= 2048){ ttn64_vpm_leaf_l1(x, n, down); return; }
#endif
    long long h = n >> 1;
    ttn64_sort_pow2(x, h, !down);
    ttn64_sort_pow2(x + h, h, down);
    ttn64_V_pow2(x, n, down);
}

static inline void ttn64_pad_in(int64_t *buf, const int64_t *x, long long n, long long cap) {
    int64x2_t inf = vdupq_n_s64(INT64_MAX);
    long long k = n & ~1LL;
    for (long long i = 0; i < k; i += 2) STORE64(buf + i, LOAD64(x + i));
    STORE64(buf + k, (n & 1) ? vextq_s64(LOAD64(x + n - 2), inf, 1) : inf);
    for (long long i = k + 2; i < cap; i += 2) STORE64(buf + i, inf);
}

static inline void ttn64_pad_out(int64_t *x, const int64_t *buf, long long n) {
    for (long long i = 0; i + 2 < n; i += 2) STORE64(x + i, LOAD64(buf + i));
    STORE64(x + n - 2, LOAD64(buf + n - 2));
}

static void ttn64_sort_3q2(int64_t *x, long long q) {
    long long r = q >> 2;
    ttn64_sort_pow2(x, 4 * r, 1);
    ttn64_sort_pow2(x + 4 * r, 2 * r, 0);
    ttn64_3stage_6_up(x, r, r);
    for (int i = 0; i < 6; i++) ttn64_V_pow2(x + i * r, r, 0);
}

TTSORT_NOINLINE static void ttn64_sort_pad(int64_t *x, long long n, long long cap) {
    TTSORT_ALIGN64 int64_t buf[512];
    ttn64_pad_in(buf, x, n, cap);
    ttn64_sort_pow2(buf, cap, 0);
    ttn64_pad_out(x, buf, n);
    ttsort_secure_zero(buf, (size_t)cap * sizeof *buf);
}

void ttsort_neon_int64(int64_t *x, long long n) {
    if (n <= 1) return;
    if (!(n & (n - 1))) {
        switch (n) {
            case 2: ttsort_sort_small64(x, 2); return;
            case 4: ttn64_sort_4(x, 0); return;
            case 8: ttn64_sort_8(x, 0); return;
            case 16: ttn64_sort_16(x, 0); return;
            case 32: ttn64_sort_32(x, 0); return;
            default: ttn64_sort_pow2(x, n, 0); return;
        }
    }
    if (n <= 7)   { ttsort_sort_small64(x, n); return; }
    if (n < 16)   { ttn64_sort_pad(x, n, 16); return; }
    if (n < 32)   { ttn64_sort_pad(x, n, 32); return; }
    if (n >= 49 && n < 64)   { ttn64_sort_pad(x, n, 64); return; }
    if (n >= 97 && n < 128)  { ttn64_sort_pad(x, n, 128); return; }
    if (n >= 193 && n < 256) { ttn64_sort_pad(x, n, 256); return; }
    if (n >= 385 && n < 512) { ttn64_sort_pad(x, n, 512); return; }

    long long q = 16;
    while (q < n - q) q <<= 1;
    if (n == q + (q >> 1)) {
        ttn64_sort_3q2(x, q);
        return;
    }
    if (n >= 256 && n <= q + (q >> 1) + (q >> 2)) {
        long long m = (q >> 1) + (q >> 2);
        long long r = q >> 3;
        ttn64_sort_pow2(x, 4 * r, 0);
        ttn64_sort_pow2(x + 4 * r, 2 * r, 1);
        ttn64_3stage_6_down(x, r);
        for (int i = 0; i < 6; i++) ttn64_V_pow2(x + i * r, r, 1);
        ttsort_neon_int64(x + m, n - m);
    } else {
        ttn64_sort_pow2(x, q, 1);
        ttsort_neon_int64(x + q, n - q);
    }
    ttn64_V_sort(x, q, n);
}

void ttsort_neon_int64_down(int64_t *x, long long n) {
    if (n <= 1) return;
    if (!(n & (n - 1)) && n >= 2) { ttn64_sort_pow2(x, n, 1); return; }
    ttsort_neon_int64(x, n); ttn64_reverse(x, n);
}
void ttsort_neon_uint64(uint64_t *x, long long n) {
    if (n <= 1) return;
    uint64x2_t sign = vdupq_n_u64(0x8000000000000000ULL);
    long long i = 0;
    for (; i + 2 <= n; i += 2) vst1q_u64(x+i, veorq_u64(vld1q_u64(x+i), sign));
    for (; i < n; i++) x[i] ^= 0x8000000000000000ULL;
    ttsort_neon_int64((int64_t *)x, n);
    for (i = 0; i + 2 <= n; i += 2) vst1q_u64(x+i, veorq_u64(vld1q_u64(x+i), sign));
    for (; i < n; i++) x[i] ^= 0x8000000000000000ULL;
}
void ttsort_neon_uint64_down(uint64_t *x, long long n) {
    if (n <= 1) return;
    ttsort_neon_uint64(x, n); ttn64_reverse((int64_t *)x, n);
}
static inline void ttn64_float_flip(double *x, long long n) {
    long long i = 0;
    for (; i + 2 <= n; i += 2) {
        int64x2_t v = LOAD64(x+i);
        uint64x2_t m = vshrq_n_u64(vreinterpretq_u64_s64(vshrq_n_s64(v, 63)), 1);
        STORE64(x+i, vreinterpretq_s64_u64(veorq_u64(vreinterpretq_u64_s64(v), m)));
    }
    ttsort_flip_f64_scalar(x, i, n);
}
void ttsort_neon_float64(double *x, long long n) {
    if (n <= 1) return;
    ttn64_float_flip(x, n); ttsort_neon_int64((int64_t *)x, n); ttn64_float_flip(x, n);
}
void ttsort_neon_float64_down(double *x, long long n) {
    if (n <= 1) return;
    ttsort_neon_float64(x, n); ttn64_reverse((int64_t *)x, n);
}

#ifndef TTSORT_SUPERCOP_ONLY
/* Vertical streaming top-k selection (32-register ARM64 NEON) */

#define MIN32_N(a, b) do { (a) = vminq_s32((a), (b)); } while (0)
#define MIN64_N(a, b) do { (a) = vbslq_s64(vcgtq_s64((a), (b)), (b), (a)); } while (0)

static inline void ttn32_sort_pow2_asc_tk(int32_t *p, long long n)  { ttn32_sort_pow2(p, n, 0); }
static inline void ttn32_sort_pow2_desc_tk(int32_t *p, long long n) { ttn32_sort_pow2(p, n, 1); }
static inline void ttn32_merge_pow2_asc_tk(int32_t *p, long long n) { ttn32_V_pow2(p, n, 0); }

#define TOPK_PFX            ttn32
#define TOPK_TY             int32_t
#define TOPK_UTY            uint32_t
#define TOPK_VEC            int32x4_t
#define TOPK_LANES          4
#define TOPK_MAX            INT32_MAX
#define TOPK_LOAD           LOAD32
#define TOPK_STORE          STORE32
#define TOPK_SET1           vdupq_n_s32
#define TOPK_XOR            veorq_s32
#define TOPK_MM             MINMAX32_N
#define TOPK_VMIN           MIN32_N
#define TOPK_SCALAR_MM      ttsort_ct_minmax32
#define TOPK_SORT_FULL      ttsort_neon_int32
#define TOPK_SORT_POW2_ASC  ttn32_sort_pow2_asc_tk
#define TOPK_SORT_POW2_DESC ttn32_sort_pow2_desc_tk
#define TOPK_MERGE_POW2_ASC ttn32_merge_pow2_asc_tk
#define TOPK_MERGE_MIN(acc, blk, B) \
    for (long long tt_i = 0; tt_i < (B); tt_i += 4) \
        STORE32((acc) + tt_i, vminq_s32(LOAD32((acc) + tt_i), LOAD32((blk) + tt_i)))
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    512
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    256
#else
#define TOPK_STACK_MAX_B    64
#endif
#define TOPK_PUB_SMALL      ttsort_neon_int32_topk
#define TOPK_PUB_LARGE      ttsort_neon_int32_topk_largest
#define TOPK_PUB_U_SMALL    ttsort_neon_uint32_topk
#define TOPK_PUB_U_LARGE    ttsort_neon_uint32_topk_largest
#define TOPK_MASK_ZERO      0u
#define TOPK_MASK_ONES      0xFFFFFFFFu
#define TOPK_MASK_SIGN      0x80000000u
#define TOPK_MASK_SIGN_INV  0x7FFFFFFFu
#define TOPK_REGS_32
#include "ttsort_topk_vec.inc"

static inline int32x4_t ttn32_f32_flip_v(int32x4_t v) {
    uint32x4_t m = vshrq_n_u32(vreinterpretq_u32_s32(vshrq_n_s32(v, 31)), 1);
    return vreinterpretq_s32_u32(veorq_u32(vreinterpretq_u32_s32(v), m));
}
#define TOPK_PFX            ttn32f
#define TOPK_TY             int32_t
#define TOPK_UTY            uint32_t
#define TOPK_FLOAT_TY       float
#define TOPK_FLOAT_FLIP     ttn32_f32_flip_v
#define TOPK_SCALAR_FLIP    ttsort_flip_f32_u32
#define TOPK_VEC            int32x4_t
#define TOPK_LANES          4
#define TOPK_MAX            INT32_MAX
#define TOPK_LOAD           LOAD32
#define TOPK_STORE          STORE32
#define TOPK_SET1           vdupq_n_s32
#define TOPK_XOR            veorq_s32
#define TOPK_MM             MINMAX32_N
#define TOPK_VMIN           MIN32_N
#define TOPK_SCALAR_MM      ttsort_ct_minmax32
#define TOPK_SORT_FULL      ttsort_neon_int32
#define TOPK_SORT_POW2_ASC  ttn32_sort_pow2_asc_tk
#define TOPK_SORT_POW2_DESC ttn32_sort_pow2_desc_tk
#define TOPK_MERGE_POW2_ASC ttn32_merge_pow2_asc_tk
#define TOPK_MERGE_MIN(acc, blk, B) \
    for (long long tt_i = 0; tt_i < (B); tt_i += 4) \
        STORE32((acc) + tt_i, vminq_s32(LOAD32((acc) + tt_i), LOAD32((blk) + tt_i)))
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    512
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    256
#else
#define TOPK_STACK_MAX_B    64
#endif
#define TOPK_PUB_SMALL      ttsort_neon_float32_topk
#define TOPK_PUB_LARGE      ttsort_neon_float32_topk_largest
#define TOPK_MASK_ZERO      0u
#define TOPK_MASK_ONES      0xFFFFFFFFu
#define TOPK_REGS_32
#include "ttsort_topk_vec.inc"

static inline void ttn64_sort_pow2_asc_tk(int64_t *p, long long n)  { ttn64_sort_pow2(p, n, 0); }
static inline void ttn64_sort_pow2_desc_tk(int64_t *p, long long n) { ttn64_sort_pow2(p, n, 1); }
static inline void ttn64_merge_pow2_asc_tk(int64_t *p, long long n) { ttn64_V_pow2(p, n, 0); }

#define TOPK_PFX            ttn64
#define TOPK_TY             int64_t
#define TOPK_UTY            uint64_t
#define TOPK_VEC            int64x2_t
#define TOPK_LANES          2
#define TOPK_MAX            INT64_MAX
#define TOPK_LOAD           LOAD64
#define TOPK_STORE          STORE64
#define TOPK_SET1           vdupq_n_s64
#define TOPK_XOR            veorq_s64
#define TOPK_MM             MINMAX64_N
#define TOPK_VMIN           MIN64_N
#define TOPK_SCALAR_MM      ttsort_ct_minmax64
#define TOPK_SORT_FULL      ttsort_neon_int64
#define TOPK_SORT_POW2_ASC  ttn64_sort_pow2_asc_tk
#define TOPK_SORT_POW2_DESC ttn64_sort_pow2_desc_tk
#define TOPK_MERGE_POW2_ASC ttn64_merge_pow2_asc_tk
#define TOPK_MERGE_MIN(acc, blk, B) \
    for (long long tt_i = 0; tt_i < (B); tt_i += 2) { \
        int64x2_t tt_a = LOAD64((acc) + tt_i), tt_b = LOAD64((blk) + tt_i); \
        STORE64((acc) + tt_i, vbslq_s64(vcgtq_s64(tt_a, tt_b), tt_b, tt_a)); \
    }
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    256
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    128
#else
#define TOPK_STACK_MAX_B    32
#endif
#define TOPK_PUB_SMALL      ttsort_neon_int64_topk
#define TOPK_PUB_LARGE      ttsort_neon_int64_topk_largest
#define TOPK_PUB_U_SMALL    ttsort_neon_uint64_topk
#define TOPK_PUB_U_LARGE    ttsort_neon_uint64_topk_largest
#define TOPK_MASK_ZERO      0ULL
#define TOPK_MASK_ONES      0xFFFFFFFFFFFFFFFFULL
#define TOPK_MASK_SIGN      0x8000000000000000ULL
#define TOPK_MASK_SIGN_INV  0x7FFFFFFFFFFFFFFFULL
#define TOPK_REGS_32
#include "ttsort_topk_vec.inc"

static inline int64x2_t ttn64_f64_flip_v(int64x2_t v) {
    uint64x2_t m = vshrq_n_u64(vreinterpretq_u64_s64(vshrq_n_s64(v, 63)), 1);
    return vreinterpretq_s64_u64(veorq_u64(vreinterpretq_u64_s64(v), m));
}
#define TOPK_PFX            ttn64f
#define TOPK_TY             int64_t
#define TOPK_UTY            uint64_t
#define TOPK_FLOAT_TY       double
#define TOPK_FLOAT_FLIP     ttn64_f64_flip_v
#define TOPK_SCALAR_FLIP    ttsort_flip_f64_u64
#define TOPK_VEC            int64x2_t
#define TOPK_LANES          2
#define TOPK_MAX            INT64_MAX
#define TOPK_LOAD           LOAD64
#define TOPK_STORE          STORE64
#define TOPK_SET1           vdupq_n_s64
#define TOPK_XOR            veorq_s64
#define TOPK_MM             MINMAX64_N
#define TOPK_VMIN           MIN64_N
#define TOPK_SCALAR_MM      ttsort_ct_minmax64
#define TOPK_SORT_FULL      ttsort_neon_int64
#define TOPK_SORT_POW2_ASC  ttn64_sort_pow2_asc_tk
#define TOPK_SORT_POW2_DESC ttn64_sort_pow2_desc_tk
#define TOPK_MERGE_POW2_ASC ttn64_merge_pow2_asc_tk
#define TOPK_MERGE_MIN(acc, blk, B) \
    for (long long tt_i = 0; tt_i < (B); tt_i += 2) { \
        int64x2_t tt_a = LOAD64((acc) + tt_i), tt_b = LOAD64((blk) + tt_i); \
        STORE64((acc) + tt_i, vbslq_s64(vcgtq_s64(tt_a, tt_b), tt_b, tt_a)); \
    }
#if TTSORT_MAX_STACK_BYTES >= 8192
#define TOPK_STACK_MAX_B    256
#elif TTSORT_MAX_STACK_BYTES >= 4096
#define TOPK_STACK_MAX_B    128
#else
#define TOPK_STACK_MAX_B    32
#endif
#define TOPK_PUB_SMALL      ttsort_neon_float64_topk
#define TOPK_PUB_LARGE      ttsort_neon_float64_topk_largest
#define TOPK_MASK_ZERO      0ULL
#define TOPK_MASK_ONES      0xFFFFFFFFFFFFFFFFULL
#define TOPK_REGS_32
#include "ttsort_topk_vec.inc"

/* Oblivious tight compaction, O(N) bit-sliced select, native SIMD kv, argtopk, argsort, 16b & 128b. */
#define CMP_PFX     neon
#define CMP_BACKEND 4
#include "ttsort_compact.inc"

#define SEL_PFX     neon
#define SEL_BACKEND 4
#include "ttsort_select.inc"

#define KV_PFX        neon
#define KV_BACKEND    4
#define KV_SORT_INT64 ttsort_neon_int64
#include "ttsort_kv.inc"

#define S16_PFX     neon
#define S16_BACKEND 4
#include "ttsort_16.inc"

#define S128_PFX     neon
#define S128_BACKEND 4
#include "ttsort_128.inc"
#endif /* TTSORT_SUPERCOP_ONLY */

#endif /* __aarch64__ || _M_ARM64 */
