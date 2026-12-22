/* agvkern.h: numeric/text kernels for the AGV encoder core.
 *
 * Bit-exact ports of the numpy/Python kernels in
 * gbavid/converter/agv_batch_encode.py (upstream argie v4.9f, CC0,
 * plus the local --vertical addition): PCG64 dither stream
 * (numpy-compatible SeedSequence seeding for the fixed encoder seed),
 * audio chunk DSP, 240x160 frame encoder, and subtitle text
 * normalization. Pure C99, no platform dependencies.
 */
#ifndef AGVKERN_H
#define AGVKERN_H

#include <stddef.h>
#include <stdint.h>

/* ---- numpy-compatible PCG64 (seed 0x13579BDF as used by the encoder) ---- */
typedef struct {
    unsigned __int128 state, inc;   /* 128-bit PCG state/increment */
    int has_u32;
    uint32_t u32;
} AgvPcg64;

void agv_pcg64_seed(AgvPcg64 *g);                    /* fixed encoder seed */
uint32_t agv_pcg64_next32(AgvPcg64 *g);
float agv_pcg64_random_f32(AgvPcg64 *g);             /* numpy random(dtype=float32) */

/* ---- numpy helpers ---- */
float agv_pairwise_sum_f32(const float *a, size_t n);
double agv_percentile_f32(const float *a, size_t n, double qpercent);
void agv_convolve_same_f32(const float *in, const float *kern, int m,
                           float *out, size_t n);

/* ---- audio chunk DSP (port of _process_audio_chunk_dsp) ---- */
void agv_audio_chunk_dsp(float *samples, size_t n, float bass_boost,
                         int audio_rate);

/* ---- frame encoder (port of encode_frame_numpy) ---- */
/* prev_cells: 2400*16*3 uint8, updated in place. rgb: 240*160*3 bytes.
 * Returns encoded blob length (out buffer holds modes+payload+pad). */
int agv_encode_frame(const uint8_t *rgb, uint8_t *prev_cells, int is_kf,
                     int skip_thr, int solid_thr, int mode2_thr,
                     int max_frame_bytes, uint8_t *out);

/* ---- subtitle timestamp helpers ---- */
double agv_parse_ts_sec(const char *s);   /* -1.0 on failure, like Python */
void agv_sec_to_ass_time(double sec, char out[32]);

/* ---- subtitle text transforms (input/output are malloc'd buffers) ---- */
char *agv_convert_srt_to_ass(const char *text, size_t len, size_t *out_len);
char *agv_normalize_ass(const char *text, size_t len, double sub_height_pct,
                        double sub_outline, int plain_white,
                        const char *font_name, size_t *out_len);

#endif /* AGVKERN_H */
