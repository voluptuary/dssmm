/* agvkern.c: numeric kernels for the AGV encoder (see agvkern.h).
 *
 * Bit-exact ports of the numpy kernels in gbavid/converter/
 * agv_batch_encode.py v4.9f (upstream argie, CC0): float32 pairwise
 * mean, direct 'same' convolution, percentile, the 30-second audio
 * DSP chunk (sub-bass exciter + de-esser), and the 240x160 AGV1
 * frame encoder. numpy float32 semantics are preserved by using
 * float (not double) accumulators in the same operation order;
 * np.round is round-half-to-even (rint).
 */
#include "agvkern.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ================= PCG64 (numpy-compatible) ================= */

typedef unsigned __int128 agv_u128;
#define AGV_PCG_MULT (((agv_u128)2549297995355413924ULL << 64) | 4865540595714422341ULL)

static uint64_t agv_rotr64(uint64_t x, unsigned r)
{
    return (x >> r) | (x << ((-r) & 63));
}

static uint64_t agv_pcg_next64(AgvPcg64 *g)
{
    agv_u128 s;
    uint64_t hi, lo;
    g->state = g->state * AGV_PCG_MULT + g->inc;   /* numpy PCG steps first */
    s = g->state;
    hi = (uint64_t)(s >> 64);
    lo = (uint64_t)s;
    return agv_rotr64(hi ^ lo, (unsigned)(hi >> 58));
}

uint32_t agv_pcg64_next32(AgvPcg64 *g)
{
    uint64_t n;
    if (g->has_u32) { g->has_u32 = 0; return g->u32; }
    n = agv_pcg_next64(g);
    g->has_u32 = 1;
    g->u32 = (uint32_t)(n >> 32);
    return (uint32_t)n;
}

float agv_pcg64_random_f32(AgvPcg64 *g)
{
    return (float)(agv_pcg64_next32(g) >> 8) * (1.0f / 16777216.0f);
}

/* numpy SeedSequence.generate_state(4, uint64) for entropy=[seed32] */
static uint32_t agv_hashmix(uint32_t value, uint32_t *hash_const)
{
    value ^= *hash_const;
    *hash_const *= 0x931e8875u;
    value *= *hash_const;
    value ^= value >> 16;
    return value;
}
static uint32_t agv_mix32(uint32_t x, uint32_t y)
{
    uint32_t result = 0xca01f9ddu * x - 0x4973f715u * y;
    result ^= result >> 16;
    return result;
}

void agv_pcg64_seed(AgvPcg64 *g)
{
    /* Fixed encoder seed 0x13579BDF (decode_and_normalize_audio). */
    uint32_t pool[4] = {0, 0, 0, 0};
    uint32_t hc = 0x43b0d7e5u; /* INIT_A */
    uint32_t w8[8];
    uint64_t v[4];
    agv_u128 initstate, initseq;
    int i, j;
    pool[0] = agv_hashmix(0x13579BDFu, &hc);
    for (i = 1; i < 4; i++) pool[i] = agv_hashmix(0, &hc);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            if (i != j) pool[j] = agv_mix32(pool[j], agv_hashmix(pool[i], &hc));
    hc = 0x8b51f9ddu; /* INIT_B */
    for (i = 0; i < 8; i++) {
        uint32_t d = pool[i & 3];
        d ^= hc;
        hc *= 0x58f38dedu;
        d *= hc;
        d ^= d >> 16;
        w8[i] = d;
    }
    for (i = 0; i < 4; i++)
        v[i] = (uint64_t)w8[2 * i] | ((uint64_t)w8[2 * i + 1] << 32);
    initstate = ((agv_u128)v[0] << 64) | v[1];
    initseq = ((agv_u128)v[2] << 64) | v[3];
    g->state = 0;
    g->inc = (initseq << 1) | 1;
    g->state = g->state * AGV_PCG_MULT + g->inc;
    g->state += initstate;
    g->state = g->state * AGV_PCG_MULT + g->inc;
    g->has_u32 = 0;
    g->u32 = 0;
}

/* ================= numpy helpers ================= */

static float pairwise_rec(const float *a, size_t n)
{
    float r[8];
    float res;
    size_t i;
    int j;
    if (n < 8) {
        res = 0.0f;
        for (i = 0; i < n; i++) res += a[i];
        return res;
    }
    if (n <= 128) {
        for (j = 0; j < 8; j++) r[j] = a[j];
        for (i = 8; i + 8 <= n; i += 8)
            for (j = 0; j < 8; j++) r[j] += a[i + j];
        res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; i++) res += a[i];
        return res;
    }
    {
        size_t n2 = n / 2;
        n2 -= n2 & 7;
        return pairwise_rec(a, n2) + pairwise_rec(a + n2, n - n2);
    }
}

float agv_pairwise_sum_f32(const float *a, size_t n)
{
    return pairwise_rec(a, n);
}

static int cmp_f32_as_double(const void *pa, const void *pb)
{
    float a = *(const float *)pa, b = *(const float *)pb;
    return (a > b) - (a < b);
}

double agv_percentile_f32(const float *a, size_t n, double qpercent)
{
    float *tmp;
    double rank, frac, r;
    size_t lo;
    if (n == 0) return 0.0;
    tmp = (float *)malloc(n * sizeof(float));
    if (!tmp) return 0.0;
    memcpy(tmp, a, n * sizeof(float));
    qsort(tmp, n, sizeof(float), cmp_f32_as_double);
    if (n == 1) { r = tmp[0]; free(tmp); return r; }
    rank = (qpercent / 100.0) * (double)(n - 1);
    lo = (size_t)floor(rank);
    if (lo + 1 >= n) { r = tmp[n - 1]; free(tmp); return r; }
    frac = rank - (double)lo;
    r = (double)tmp[lo] + frac * ((double)tmp[lo + 1] - (double)tmp[lo]);
    free(tmp);
    return r;
}

/* numpy convolve(a, v, 'same') for n >= m: out[i] =
 * sum_k a[i + start - k] * v[k], zero padded, start = (m-1)/2.
 * Accumulation order matches numpy's correlate loop. */
void agv_convolve_same_f32(const float *in, const float *kern, int m,
                           float *out, size_t n)
{
    size_t i;
    int start = (m - 1) / 2;
    int k;
    for (i = 0; i < n; i++) {
        float acc = 0.0f;
        for (k = 0; k < m; k++) {
            long j = (long)i + start - k;
            if (j >= 0 && (size_t)j < n) acc += in[j] * kern[k];
        }
        out[i] = acc;
    }
}

/* Boxcar ('same' with constant kernel 1/w). in/out/tmp all distinct. */
static void boxcar_same(const float *in, float *out, float *tmp,
                        size_t n, int w, float kw)
{
    size_t i;
    int start = (w - 1) / 2;
    int k;
    for (i = 0; i < n; i++) {
        float acc = 0.0f;
        for (k = 0; k < w; k++) {
            long j = (long)i + start - k;
            if (j >= 0 && (size_t)j < n) acc += in[j] * kw;
        }
        tmp[i] = acc;
    }
    memcpy(out, tmp, n * sizeof(float));
}

static int iround_bankers(double x) { return (int)rint(x); }

/* ================= audio chunk DSP ================= */
/* Port of _process_audio_chunk_dsp. Buffers: s = samples (in/out),
 * A/B/C/D/E scratch of the same length. All float32 ops in numpy
 * order; Python float literals are cast to float32 as numpy does. */
void agv_audio_chunk_dsp(float *samples, size_t n, float bass_boost,
                         int audio_rate)
{
    float *A, *B, *C, *D, *E;
    size_t i;
    float mean;

    if (n == 0) return;
    A = (float *)malloc(n * sizeof(float));
    B = (float *)malloc(n * sizeof(float));
    C = (float *)malloc(n * sizeof(float));
    D = (float *)malloc(n * sizeof(float));
    E = (float *)malloc(n * sizeof(float));
    if (!A || !B || !C || !D || !E) {
        free(A); free(B); free(C); free(D); free(E);
        return;
    }

    mean = agv_pairwise_sum_f32(samples, n) / (float)n;
    for (i = 0; i < n; i++) samples[i] = samples[i] - mean;

    if (bass_boost > 0.01f && n > 512) {
        int w125 = iround_bankers((double)audio_rate / 155.0);
        int w38, w330, w90;
        float kw, kw38, kw330, kw90, p95d_f, sub_p95;
        if (w125 < 5) w125 = 5;
        kw = 1.0f / (float)w125;
        boxcar_same(samples, A, E, n, w125, kw);   /* sub_lp pass 1 -> A */
        boxcar_same(A, B, E, n, w125, kw);         /* sub_lp -> B */
        w38 = iround_bankers((double)audio_rate / 42.0);
        if (w38 < 15) w38 = 15;
        kw38 = 1.0f / (float)w38;
        boxcar_same(B, C, E, n, w38, kw38);        /* lp38 -> C */
        for (i = 0; i < n; i++) B[i] = B[i] - C[i]; /* sub_band -> B */
        for (i = 0; i < n; i++) C[i] = fabsf(B[i]); /* |sub_band| -> C */
        p95d_f = (float)agv_percentile_f32(C, n, 96.0);
        sub_p95 = p95d_f < 0.015f ? 0.015f : p95d_f;
        for (i = 0; i < n; i++) {                   /* sub_norm -> B */
            float v = B[i] / sub_p95;
            if (v > 2.5f) v = 2.5f;
            if (v < -2.5f) v = -2.5f;
            B[i] = v;
        }
        for (i = 0; i < n; i++) C[i] = fabsf(B[i]); /* |sub_norm| -> C */
        boxcar_same(C, D, E, n, w125, kw);          /* -> D */
        for (i = 0; i < n; i++) C[i] = C[i] - D[i]; /* even_h -> C */
        for (i = 0; i < n; i++)                     /* odd_h -> D */
            D[i] = tanhf(2.4f * B[i]) - B[i];
        for (i = 0; i < n; i++)                     /* harm_raw -> B */
            B[i] = (0.65f * C[i] + 0.55f * D[i]) * sub_p95;
        w330 = iround_bankers((double)audio_rate / 350.0);
        if (w330 < 3) w330 = 3;
        kw330 = 1.0f / (float)w330;
        boxcar_same(B, C, E, n, w330, kw330);       /* bp1 -> C */
        boxcar_same(B, D, E, n, w125, kw);          /* bp2 -> D */
        for (i = 0; i < n; i++) C[i] = C[i] - D[i]; /* harm_bp -> C */
        w90 = iround_bankers((double)audio_rate / 95.0);
        if (w90 < 7) w90 = 7;
        kw90 = 1.0f / (float)w90;
        boxcar_same(samples, D, E, n, w90, kw90);   /* sub_90 pass1 -> D */
        boxcar_same(D, B, E, n, w90, kw90);         /* sub_90 -> B */
        for (i = 0; i < n; i++)
            samples[i] = (samples[i] - 0.72f * B[i]) +
                         (bass_boost * 1.35f) * C[i];
    }

    {
        int win_k = iround_bankers((double)audio_rate / 3300.0);
        int env_win;
        float kw, ekw;
        if (win_k < 3) win_k = 3;
        kw = 1.0f / (float)win_k;
        boxcar_same(samples, A, E, n, win_k, kw);
        boxcar_same(A, B, E, n, win_k, kw);         /* lo -> B */
        for (i = 0; i < n; i++) A[i] = samples[i] - B[i]; /* hi -> A */
        env_win = iround_bankers((double)audio_rate * 0.004);
        if (env_win < 16) env_win = 16;
        ekw = 1.0f / (float)env_win;
        for (i = 0; i < n; i++) C[i] = fabsf(B[i]); /* |lo| -> C */
        boxcar_same(C, D, E, n, env_win, ekw);      /* env_lo -> D */
        for (i = 0; i < n; i++) C[i] = fabsf(A[i]); /* |hi| -> C */
        boxcar_same(C, E, A, n, env_win, ekw);      /* env_hi -> E (A scratch) */
        /* NOTE: boxcar_same(..., A as tmp) overwrites A (hi) after its
         * last read? tmp is written fully before memcpy to out; in=C is
         * read during the loop, tmp=A writes don't affect C reads. But
         * A held hi — destroyed. Hi is needed for the final mix, so
         * recompute it into A from samples - lo. */
        for (i = 0; i < n; i++) A[i] = samples[i] - B[i];
        for (i = 0; i < n; i++) {
            float env_lo = D[i], env_hi = E[i];
            float ratio = env_hi / (env_lo + 0.0035f);
            float sib, abs_cap;
            if (ratio > 0.32f) {
                float denom = ratio < 0.32f ? 0.32f : ratio;
                sib = 0.82f * powf(0.32f / denom, 0.75f);
                if (sib < 0.32f) sib = 0.32f;
            } else {
                sib = 0.82f;
            }
            if (env_hi > 0.045f) {
                float denom = env_hi < 0.045f ? 0.045f : env_hi;
                abs_cap = 0.045f / denom;
                if (abs_cap < 0.28f) abs_cap = 0.28f;
            } else {
                abs_cap = 1.0f;
            }
            if (sib > abs_cap) sib = abs_cap;
            samples[i] = B[i] + A[i] * sib;
        }
    }
    free(A); free(B); free(C); free(D); free(E);
}

/* ================= frame encoder (encode_frame_numpy) ================= */

static const int agv_word_weights[4] = {0, 1, 3, 6};

#define NCELL 2400
#define NPIX 16

static int32_t *fe_R, *fe_G, *fe_B, *fe_L;
static int32_t *fe_span, *fe_maxdiff, *fe_meandiff, *fe_diffscore;
static int32_t *fe_sums;          /* [cell][3] via strides */
static uint16_t *fe_msolid;       /* c_solid */
static uint8_t *fe_mode;          /* cell_mode */
static uint16_t *fe_m2w;          /* [cell][3] */
static uint16_t *fe_m3w;          /* [cell][6] */
static int32_t *fe_mode2err;
static uint8_t *fe_issub, *fe_skip;
static int32_t *fe_d0save, *fe_d1save;   /* per rem-cell mode2 distances [2400][16] kept for m3 */
static int fe_ready;

static void fe_init(void)
{
    if (fe_ready) return;
    fe_R = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_G = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_B = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_L = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_span = (int32_t *)malloc(NCELL * sizeof(int32_t));
    fe_maxdiff = (int32_t *)malloc(NCELL * sizeof(int32_t));
    fe_meandiff = (int32_t *)malloc(NCELL * sizeof(int32_t));
    fe_diffscore = (int32_t *)malloc(NCELL * sizeof(int32_t));
    fe_sums = (int32_t *)malloc(NCELL * 3 * sizeof(int32_t));
    fe_msolid = (uint16_t *)malloc(NCELL * sizeof(uint16_t));
    fe_mode = (uint8_t *)malloc(NCELL);
    fe_m2w = (uint16_t *)malloc(NCELL * 3 * sizeof(uint16_t));
    fe_m3w = (uint16_t *)malloc(NCELL * 6 * sizeof(uint16_t));
    fe_mode2err = (int32_t *)malloc(NCELL * sizeof(int32_t));
    fe_issub = (uint8_t *)malloc(NCELL);
    fe_skip = (uint8_t *)malloc(NCELL);
    fe_d0save = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_d1save = (int32_t *)malloc(NCELL * NPIX * sizeof(int32_t));
    fe_ready = 1;
}

static int fe_calc_words(int is_kf)
{
    int raw_w = 0, saved = 0, c;
    for (c = 0; c < NCELL; c++) raw_w += agv_word_weights[fe_mode[c]];
    if (!is_kf) return raw_w;
    {
        uint16_t prev_exit = 0;
        for (c = 0; c < NCELL; c++) {
            uint16_t exit_c;
            if (fe_mode[c] == 1) exit_c = fe_msolid[c];
            else if (fe_mode[c] == 2) exit_c = fe_m2w[c * 3];
            else if (fe_mode[c] == 3) exit_c = fe_m3w[c * 6 + 3];
            else exit_c = 0;
            if (fe_mode[c] == 1 && fe_msolid[c] == prev_exit) saved++;
            prev_exit = exit_c;
        }
    }
    raw_w -= saved;
    return raw_w < 0 ? 0 : raw_w;
}

/* per-cell mode2 cluster centers saved for the mode3 refinement */
static uint8_t *fe_c0f;   /* [2400][3] */
static uint8_t *fe_c1;    /* [2400][3] */

static int32_t fe_dist2(const int32_t *pix_r, const int32_t *pix_g, const int32_t *pix_b,
                        int p, int32_t cr, int32_t cg, int32_t cb)
{
    int32_t dr = pix_r[p] - cr, dg = pix_g[p] - cg, db = pix_b[p] - cb;
    return dr * dr + dg * dg + db * db;
}

static int fe_argmax16(const int32_t *d)
{
    int p, bp = 0;
    int32_t best = d[0];
    for (p = 1; p < 16; p++)
        if (d[p] > best) { best = d[p]; bp = p; }
    return bp;
}

int agv_encode_frame(const uint8_t *rgb, uint8_t *prev_cells, int is_kf,
                     int skip_thr, int solid_thr, int mode2_thr,
                     int max_frame_bytes, uint8_t *out)
{
    int c, p, i;
    int32_t *R, *G, *B, *L;
    int32_t *d0s, *d1s;
    uint8_t *dem_a, *dem_c, *eff;
    int cur_words, max_words;
    uint16_t *payload_words;
    int nwords = 0;
    int total_len;

    fe_init();
    if (!fe_c0f) {
        fe_c0f = (uint8_t *)malloc(NCELL * 3);
        fe_c1 = (uint8_t *)malloc(NCELL * 3);
    }
    R = fe_R; G = fe_G; B = fe_B; L = fe_L;
    d0s = fe_d0save; d1s = fe_d1save;
    dem_a = (uint8_t *)calloc(NCELL, 1);
    dem_c = (uint8_t *)calloc(NCELL, 1);
    eff = (uint8_t *)malloc(NCELL);

    for (c = 0; c < NCELL; c++) {
        int cx = c % 60, cy = c / 60;
        int32_t rmin = 255, rmax = 0, gmin = 255, gmax = 0, bmin = 255, bmax = 0;
        int32_t lmin = 255, lmax = 0;
        int32_t rs = 0, gs = 0, bs = 0;
        for (p = 0; p < 16; p++) {
            int x = cx * 4 + (p & 3), y = cy * 4 + (p >> 2);
            const uint8_t *px = rgb + ((size_t)y * 240 + x) * 3;
            int32_t r = px[0], g = px[1], b = px[2];
            int32_t lu;
            R[c * 16 + p] = r; G[c * 16 + p] = g; B[c * 16 + p] = b;
            lu = (r * 77 + g * 150 + b * 29) >> 8;
            L[c * 16 + p] = lu;
            if (r < rmin) rmin = r; if (r > rmax) rmax = r;
            if (g < gmin) gmin = g; if (g > gmax) gmax = g;
            if (b < bmin) bmin = b; if (b > bmax) bmax = b;
            if (lu < lmin) lmin = lu; if (lu > lmax) lmax = lu;
            rs += r; gs += g; bs += b;
        }
        {
            int32_t sr = rmax - rmin, sg = gmax - gmin, sb = bmax - bmin, sl = lmax - lmin;
            int32_t m = sr > sg ? sr : sg;
            if (sb > m) m = sb;
            if (sl > m) m = sl;
            fe_span[c] = m;
        }
        fe_sums[c * 3] = rs; fe_sums[c * 3 + 1] = gs; fe_sums[c * 3 + 2] = bs;
        fe_msolid[c] = (uint16_t)(((rs >> 7) & 31) | (((gs >> 7) & 31) << 5) |
                                  (((bs >> 7) & 31) << 10));
        fe_mode[c] = 0;
        fe_mode2err[c] = 0;
        fe_issub[c] = 0;
        fe_skip[c] = 0;
        fe_m2w[c * 3] = fe_m2w[c * 3 + 1] = fe_m2w[c * 3 + 2] = 0;
        for (i = 0; i < 6; i++) fe_m3w[c * 6 + i] = 0;
    }

    if (!is_kf) {
        for (c = 0; c < NCELL; c++) {
            const uint8_t *pc = prev_cells + (size_t)c * 48;
            int32_t mdmax = 0, sumd = 0;
            for (p = 0; p < 16; p++) {
                int32_t r = R[c * 16 + p], g = G[c * 16 + p], b = B[c * 16 + p];
                int32_t pr = pc[p * 3], pg = pc[p * 3 + 1], pb = pc[p * 3 + 2];
                int32_t dr, dg, db, md;
                if (((r >> 3) == (pr >> 3)) && ((g >> 3) == (pg >> 3)) && ((b >> 3) == (pb >> 3))) {
                    dr = dg = db = 0;
                } else {
                    dr = r > pr ? r - pr : pr - r;
                    dg = g > pg ? g - pg : pg - g;
                    db = b > pb ? b - pb : pb - b;
                }
                md = dr > dg ? dr : dg;
                if (db > md) md = db;
                if (md > mdmax) mdmax = md;
                sumd += dr + dg + db;
            }
            fe_maxdiff[c] = mdmax;
            fe_meandiff[c] = sumd >> 4;
            fe_diffscore[c] = sumd + (mdmax << 3);
            fe_skip[c] = (mdmax <= skip_thr && (sumd >> 4) <= skip_thr) ? 1 : 0;
        }
    } else {
        for (c = 0; c < NCELL; c++) {
            fe_maxdiff[c] = 255;
            fe_meandiff[c] = 255;
            fe_diffscore[c] = 1000000;
            fe_skip[c] = 0;
        }
    }

    for (c = 0; c < NCELL; c++)
        if (!fe_skip[c] && fe_span[c] <= solid_thr) fe_mode[c] = 1;

    /* mode2 analysis for remaining cells */
    for (c = 0; c < NCELL; c++) {
        int32_t *rcR, *rcG, *rcB, *d0, *d1;
        int32_t mr_c, mg_c, mb_c;
        int p0, p1, i2;
        int32_t c0r, c0g, c0b, c1r, c1g, c1b;
        int32_t sum_hi[3] = {0, 0, 0}, sum_lo[3];
        int32_t m_hi[3], m_lo[3];
        int32_t cnt_hi = 0, err_sum = 0, m2_e;
        int cellmin = 255, cellmax = 0, is_sub, eff_thr;
        uint16_t bits = 0, c2_0, c2_1;
        if (fe_skip[c] || fe_mode[c] == 1) continue;
        rcR = R + c * 16; rcG = G + c * 16; rcB = B + c * 16;
        d0 = d0s + c * 16; d1 = d1s + c * 16;
        mr_c = fe_sums[c * 3] >> 4;
        mg_c = fe_sums[c * 3 + 1] >> 4;
        mb_c = fe_sums[c * 3 + 2] >> 4;
        for (p = 0; p < 16; p++) d0[p] = fe_dist2(rcR, rcG, rcB, p, mr_c, mg_c, mb_c);
        p0 = fe_argmax16(d0);
        c0r = rcR[p0]; c0g = rcG[p0]; c0b = rcB[p0];
        for (p = 0; p < 16; p++) d0[p] = fe_dist2(rcR, rcG, rcB, p, c0r, c0g, c0b);
        p1 = fe_argmax16(d0);
        c1r = rcR[p1]; c1g = rcG[p1]; c1b = rcB[p1];
        for (p = 0; p < 16; p++) d1[p] = fe_dist2(rcR, rcG, rcB, p, c1r, c1g, c1b);
        p0 = fe_argmax16(d1);
        c0r = rcR[p0]; c0g = rcG[p0]; c0b = rcB[p0];
        for (p = 0; p < 16; p++) d0[p] = fe_dist2(rcR, rcG, rcB, p, c0r, c0g, c0b);
        fe_c0f[c * 3] = (uint8_t)c0r; fe_c0f[c * 3 + 1] = (uint8_t)c0g; fe_c0f[c * 3 + 2] = (uint8_t)c0b;
        fe_c1[c * 3] = (uint8_t)c1r; fe_c1[c * 3 + 1] = (uint8_t)c1g; fe_c1[c * 3 + 2] = (uint8_t)c1b;
        for (p = 0; p < 16; p++) {
            if (d1[p] < d0[p]) {
                bits |= (uint16_t)(1u << p);
                cnt_hi++;
                sum_hi[0] += rcR[p]; sum_hi[1] += rcG[p]; sum_hi[2] += rcB[p];
            }
        }
        for (i2 = 0; i2 < 3; i2++) sum_lo[i2] = fe_sums[c * 3 + i2] - sum_hi[i2];
        for (i2 = 0; i2 < 3; i2++) {
            int32_t hc = cnt_hi > 1 ? cnt_hi : 1;
            int32_t lc = (16 - cnt_hi) > 1 ? (16 - cnt_hi) : 1;
            m_hi[i2] = (int32_t)rint((double)sum_hi[i2] / (double)hc);
            m_lo[i2] = (int32_t)rint((double)sum_lo[i2] / (double)lc);
        }
        for (p = 0; p < 16; p++) {
            int is_hi = d1[p] < d0[p];
            int32_t e0 = rcR[p] - (is_hi ? m_hi[0] : m_lo[0]); if (e0 < 0) e0 = -e0;
            int32_t e1 = rcG[p] - (is_hi ? m_hi[1] : m_lo[1]); if (e1 < 0) e1 = -e1;
            int32_t e2 = rcB[p] - (is_hi ? m_hi[2] : m_lo[2]); if (e2 < 0) e2 = -e2;
            int32_t em = e0 > e1 ? e0 : e1;
            if (e2 > em) em = e2;
            err_sum += em;
        }
        m2_e = err_sum >> 4;
        for (p = 0; p < 16; p++) {
            int v[3];
            v[0] = rcR[p]; v[1] = rcG[p]; v[2] = rcB[p];
            for (i2 = 0; i2 < 3; i2++) {
                if (v[i2] < cellmin) cellmin = v[i2];
                if (v[i2] > cellmax) cellmax = v[i2];
            }
        }
        is_sub = (c >= 1500 && cellmin <= 28 && cellmax >= 195) ? 1 : 0;
        fe_issub[c] = (uint8_t)is_sub;
        eff_thr = is_sub ? 1 : mode2_thr;
        fe_mode2err[c] = is_sub ? m2_e + 5000 : m2_e;
        c2_0 = (uint16_t)(((m_lo[0] >> 3) & 31) | (((m_lo[1] >> 3) & 31) << 5) |
                          (((m_lo[2] >> 3) & 31) << 10));
        c2_1 = (uint16_t)(((m_hi[0] >> 3) & 31) | (((m_hi[1] >> 3) & 31) << 5) |
                          (((m_hi[2] >> 3) & 31) << 10));
        fe_m2w[c * 3] = c2_0;
        fe_m2w[c * 3 + 1] = c2_1;
        fe_m2w[c * 3 + 2] = bits;
        if (!is_sub && c2_0 == c2_1 && m2_e <= eff_thr) {
            fe_msolid[c] = c2_0;
            fe_mode[c] = 1;
        } else if (m2_e <= eff_thr) {
            fe_mode[c] = 2;
        } else {
            fe_mode[c] = 3;
        }
    }

    /* mode3 cells: 4-centroid k-means refinement (2 iterations, float32) */
    for (c = 0; c < NCELL; c++) {
        int32_t *rcR, *rcG, *rcB, *d0, *d1;
        int p, k, it;
        int p2 = 0, p3 = 0;
        float cent[4][3], cnts[4], sums[4][3];
        int bidx[16];
        uint16_t fallback_col;
        if (fe_mode[c] != 3) continue;
        rcR = R + c * 16; rcG = G + c * 16; rcB = B + c * 16;
        d0 = d0s + c * 16; d1 = d1s + c * 16;
        {
            int32_t m01[16], d2v[16], m012[16];
            int32_t c2r, c2g, c2b, c3r, c3g, c3b;
            for (p = 0; p < 16; p++) m01[p] = d0[p] < d1[p] ? d0[p] : d1[p];
            p2 = fe_argmax16(m01);
            c2r = rcR[p2]; c2g = rcG[p2]; c2b = rcB[p2];
            for (p = 0; p < 16; p++) {
                d2v[p] = fe_dist2(rcR, rcG, rcB, p, c2r, c2g, c2b);
                m012[p] = m01[p] < d2v[p] ? m01[p] : d2v[p];
            }
            p3 = fe_argmax16(m012);
            c3r = rcR[p3]; c3g = rcG[p3]; c3b = rcB[p3];
            cent[0][0] = (float)fe_c0f[c * 3]; cent[0][1] = (float)fe_c0f[c * 3 + 1]; cent[0][2] = (float)fe_c0f[c * 3 + 2];
            cent[1][0] = (float)c2r; cent[1][1] = (float)c2g; cent[1][2] = (float)c2b;
            cent[2][0] = (float)c3r; cent[2][1] = (float)c3g; cent[2][2] = (float)c3b;
            cent[3][0] = (float)fe_c1[c * 3]; cent[3][1] = (float)fe_c1[c * 3 + 1]; cent[3][2] = (float)fe_c1[c * 3 + 2];
        }
        for (it = 0; it < 2; it++) {
            for (k = 0; k < 4; k++) { cnts[k] = 0.0f; sums[k][0] = sums[k][1] = sums[k][2] = 0.0f; }
            for (p = 0; p < 16; p++) {
                float bd = 0.0f;
                int bk = 0, kk;
                for (kk = 0; kk < 4; kk++) {
                    float dr = (float)rcR[p] - cent[kk][0];
                    float dg = (float)rcG[p] - cent[kk][1];
                    float db = (float)rcB[p] - cent[kk][2];
                    float dist = dr * dr + dg * dg + db * db;
                    if (kk == 0 || dist < bd) { bd = dist; bk = kk; }
                }
                bidx[p] = bk;
                cnts[bk] += 1.0f;
                sums[bk][0] += (float)rcR[p];
                sums[bk][1] += (float)rcG[p];
                sums[bk][2] += (float)rcB[p];
            }
            for (k = 0; k < 4; k++)
                if (cnts[k] > 0.0f) {
                    cent[k][0] = sums[k][0] / cnts[k];
                    cent[k][1] = sums[k][1] / cnts[k];
                    cent[k][2] = sums[k][2] / cnts[k];
                }
        }
        /* final assignment + averages */
        for (k = 0; k < 4; k++) { cnts[k] = 0.0f; sums[k][0] = sums[k][1] = sums[k][2] = 0.0f; }
        for (p = 0; p < 16; p++) {
            float bd = 0.0f;
            int bk = 0, kk;
            for (kk = 0; kk < 4; kk++) {
                float dr = (float)rcR[p] - cent[kk][0];
                float dg = (float)rcG[p] - cent[kk][1];
                float db = (float)rcB[p] - cent[kk][2];
                float dist = dr * dr + dg * dg + db * db;
                if (kk == 0 || dist < bd) { bd = dist; bk = kk; }
            }
            bidx[p] = bk;
            cnts[bk] += 1.0f;
            sums[bk][0] += (float)rcR[p];
            sums[bk][1] += (float)rcG[p];
            sums[bk][2] += (float)rcB[p];
        }
        {
            uint16_t m0w = 0, m1w = 0;
            uint16_t cols_all[4];
            for (p = 0; p < 8; p++) m0w |= (uint16_t)((uint32_t)bidx[p] << (2 * p));
            for (p = 8; p < 16; p++) m1w |= (uint16_t)((uint32_t)bidx[p] << (2 * (p - 8)));
            for (k = 0; k < 4; k++) {
                float denom = cnts[k] < 1.0f ? 1.0f : cnts[k];
                int32_t av0 = (int32_t)rintf(sums[k][0] / denom);
                int32_t av1 = (int32_t)rintf(sums[k][1] / denom);
                int32_t av2 = (int32_t)rintf(sums[k][2] / denom);
                cols_all[k] = (uint16_t)(((av0 >> 3) & 31) | (((av1 >> 3) & 31) << 5) |
                                         (((av2 >> 3) & 31) << 10));
            }
            fallback_col = fe_m2w[c * 3];
            for (k = 0; k < 4; k++) {
                if (cnts[k] > 0.0f) fallback_col = cols_all[k];
                fe_m3w[c * 6 + k] = fallback_col;
            }
            fe_m3w[c * 6 + 4] = m0w;
            fe_m3w[c * 6 + 5] = m1w;
        }
    }

    /* payload accounting + demotions */
    cur_words = fe_calc_words(is_kf);
    max_words = (max_frame_bytes - 600) / 2;
    if (max_words < 0) max_words = 0;

    if (cur_words > max_words) {
        int *list = (int *)malloc(NCELL * sizeof(int));
        int nl = 0, need_drop, t;
        for (c = 0; c < NCELL; c++)
            if (fe_mode[c] == 3 && !fe_issub[c]) list[nl++] = c;
        if (nl > 0) {
            int a, b;
            for (a = 1; a < nl; a++) {
                int v = list[a];
                b = a - 1;
                while (b >= 0 && fe_mode2err[list[b]] > fe_mode2err[v]) { list[b + 1] = list[b]; b--; }
                list[b + 1] = v;
            }
            need_drop = (cur_words - max_words + 2) / 3;
            if (need_drop > nl) need_drop = nl;
            for (t = 0; t < need_drop; t++) {
                fe_mode[list[t]] = 2;
                dem_a[list[t]] = 1;
            }
            cur_words = fe_calc_words(is_kf);
        }
        free(list);
    }

    if (!is_kf && cur_words > max_words) {
        int max_mean_d = max_words < 1400 ? 32 : (max_words < 2100 ? 22 : 14);
        int max_peak_d = max_words < 1400 ? 52 : (max_words < 2100 ? 38 : 26);
        int *list = (int *)malloc(NCELL * sizeof(int));
        int nl = 0, t;
        for (c = 0; c < NCELL; c++)
            if (fe_mode[c] > 0 && !fe_issub[c] && fe_meandiff[c] <= max_mean_d &&
                fe_maxdiff[c] <= max_peak_d)
                list[nl++] = c;
        if (nl > 0) {
            int a, b, cum = 0, need_save = cur_words - max_words, n_take = nl;
            int cum_at_cut = 0;
            for (a = 1; a < nl; a++) {
                int v = list[a];
                b = a - 1;
                while (b >= 0 && fe_diffscore[list[b]] > fe_diffscore[v]) { list[b + 1] = list[b]; b--; }
                list[b + 1] = v;
            }
            for (t = 0; t < nl; t++) {
                cum += agv_word_weights[fe_mode[list[t]]];
                if (cum >= need_save) { n_take = t + 1; cum_at_cut = cum; break; }
            }
            if (cum_at_cut == 0) n_take = nl;
            for (t = 0; t < n_take; t++) {
                cur_words -= agv_word_weights[fe_mode[list[t]]];
                fe_mode[list[t]] = 0;
                dem_a[list[t]] = 0;
            }
        }
        free(list);
    }

    if (cur_words > max_words) {
        int *list = (int *)malloc(NCELL * sizeof(int));
        int nl = 0, need_drop, t;
        for (c = 0; c < NCELL; c++)
            if (fe_mode[c] == 2 && !fe_issub[c]) list[nl++] = c;
        if (nl > 0) {
            int a, b;
            for (a = 1; a < nl; a++) {
                int v = list[a];
                b = a - 1;
                while (b >= 0 && fe_span[list[b]] > fe_span[v]) { list[b + 1] = list[b]; b--; }
                list[b + 1] = v;
            }
            need_drop = (cur_words - max_words + 1) / 2;
            if (need_drop > nl) need_drop = nl;
            for (t = 0; t < need_drop; t++) {
                fe_mode[list[t]] = 1;
                dem_a[list[t]] = 0;
                dem_c[list[t]] = 1;
            }
            cur_words = fe_calc_words(is_kf);
        }
        free(list);
    }

    memcpy(eff, fe_mode, NCELL);
    if (is_kf) {
        uint16_t prev_exit = 0;
        for (c = 0; c < NCELL; c++) {
            uint16_t exit_c;
            if (fe_mode[c] == 1) exit_c = fe_msolid[c];
            else if (fe_mode[c] == 2) exit_c = fe_m2w[c * 3];
            else if (fe_mode[c] == 3) exit_c = fe_m3w[c * 6 + 3];
            else exit_c = 0;
            if (fe_mode[c] == 1 && fe_msolid[c] == prev_exit) eff[c] = 0;
            prev_exit = exit_c;
        }
    }

    /* modes bytes: 600 bytes, 4 cells per byte */
    for (i = 0; i < 600; i++)
        out[i] = (uint8_t)(eff[i * 4] | (eff[i * 4 + 1] << 2) |
                           (eff[i * 4 + 2] << 4) | (eff[i * 4 + 3] << 6));

    /* payload words */
    payload_words = (uint16_t *)malloc((size_t)NCELL * 6 * sizeof(uint16_t));
    nwords = 0;
    for (c = 0; c < NCELL; c++) {
        int nw = agv_word_weights[eff[c]];
        int w;
        if (eff[c] == 1) fe_m3w[c * 6] = fe_msolid[c];
        if (eff[c] == 2) {
            fe_m3w[c * 6] = fe_m2w[c * 3];
            fe_m3w[c * 6 + 1] = fe_m2w[c * 3 + 1];
            fe_m3w[c * 6 + 2] = fe_m2w[c * 3 + 2];
        }
        for (w = 0; w < nw; w++)
            payload_words[nwords++] = fe_m3w[c * 6 + w];
    }
    {
        uint8_t *pp = out + 600;
        for (i = 0; i < nwords; i++) {
            pp[0] = (uint8_t)(payload_words[i] & 0xFF);
            pp[1] = (uint8_t)(payload_words[i] >> 8);
            pp += 2;
        }
    }
    free(payload_words);

    /* prev_cells updates (based on cell_mode, not eff_mode) */
    for (c = 0; c < NCELL; c++) {
        uint8_t *pc = prev_cells + (size_t)c * 48;
        if (fe_mode[c] > 0 && !dem_a[c] && !dem_c[c]) {
            for (p = 0; p < 16; p++) {
                pc[p * 3] = (uint8_t)R[c * 16 + p];
                pc[p * 3 + 1] = (uint8_t)G[c * 16 + p];
                pc[p * 3 + 2] = (uint8_t)B[c * 16 + p];
            }
        } else if (dem_a[c]) {
            uint16_t w0 = fe_m2w[c * 3], w1 = fe_m2w[c * 3 + 1], wb = fe_m2w[c * 3 + 2];
            uint8_t rgb0[3], rgb1[3];
            rgb0[0] = (uint8_t)((w0 & 31) << 3);
            rgb0[1] = (uint8_t)(((w0 >> 5) & 31) << 3);
            rgb0[2] = (uint8_t)(((w0 >> 10) & 31) << 3);
            rgb1[0] = (uint8_t)((w1 & 31) << 3);
            rgb1[1] = (uint8_t)(((w1 >> 5) & 31) << 3);
            rgb1[2] = (uint8_t)(((w1 >> 10) & 31) << 3);
            for (p = 0; p < 16; p++) {
                const uint8_t *src = ((wb >> p) & 1) ? rgb1 : rgb0;
                pc[p * 3] = src[0]; pc[p * 3 + 1] = src[1]; pc[p * 3 + 2] = src[2];
            }
        } else if (dem_c[c]) {
            uint16_t w1v = fe_msolid[c];
            uint8_t rgb1[3];
            rgb1[0] = (uint8_t)((w1v & 31) << 3);
            rgb1[1] = (uint8_t)(((w1v >> 5) & 31) << 3);
            rgb1[2] = (uint8_t)(((w1v >> 10) & 31) << 3);
            for (p = 0; p < 16; p++) {
                pc[p * 3] = rgb1[0]; pc[p * 3 + 1] = rgb1[1]; pc[p * 3 + 2] = rgb1[2];
            }
        }
    }

    total_len = 600 + nwords * 2;
    {
        int pad_len = (4 - (total_len & 3)) & 3;
        memset(out + total_len, 0, (size_t)pad_len);
        total_len += pad_len;
    }
    free(dem_a);
    free(dem_c);
    free(eff);
    return total_len;
}
