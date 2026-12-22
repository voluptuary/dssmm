/* agvcore.h: AGV encoder pipeline (port of gbavid/converter/
 * agv_batch_encode.py v4.9f, upstream argie CC0 + local --vertical).
 *
 * Drives an external FFmpeg binary (staged by the caller) for probe,
 * subtitle burn-in and raw frame/audio extraction, and the numeric
 * kernels in agvkern/agvtext for DSP, frame compression and subtitle
 * normalization. All paths are wide (UTF-16); log/progress go through
 * hooks so the same core serves the GUI worker thread and headless.
 */
#ifndef AGVCORE_H
#define AGVCORE_H

#include <stddef.h>
#include <stdint.h>
#include <windows.h>

typedef struct {
    const wchar_t *ffmpeg;              /* staged ffmpeg.exe path */
    const uint8_t *stub;                /* GBA player stub (for .gba out) */
    size_t stub_len;
    void *log_ctx;
    void (*log_fn)(void *ctx, const wchar_t *msg);
    void *prog_ctx;
    /* permille 0..1000 overall across the batch; status carries the
     * current "
    Frame ..." progress text (may be NULL). */
    void (*prog_fn)(void *ctx, int overall_permille, const wchar_t *status);
    /* per-file completion: result 1=ok (incl. skip), 0=failed, -1=cancelled */
    void (*item_done_fn)(void *ctx, int index, int result);
    int batch_index, batch_count;   /* set by agv_encode_files per file */
    volatile LONG *cancel_flag;         /* checked in long loops */
} AgvHooks;

typedef struct {
    int format;             /* 0=.agv 1=.gba 2=both */
    double fps;             /* <=0 = auto */
    double kbps;            /* <=0 = auto */
    int audio_rate;         /* Hz, default 21024 */
    int voice;
    double volume;
    double bass_boost;
    double contrast, saturation;
    int letterbox, vertical;
    wchar_t ar[32];         /* "auto", "16:9", "4:3", "3:2", "square", ... */
    wchar_t *subs;          /* explicit subtitle file or NULL */
    int no_subs;
    double sub_height, sub_outline;
    char sub_font[64];
    wchar_t sub_lang[64];
    int keep_sub_colors;
    double max_rom_mb;
    int overwrite;
    int no_recursive;
    wchar_t *out_dir;       /* NULL = same folder as each video */
} AgvOptions;

typedef struct { int ok, failed, skipped, cancelled; } AgvStats;

/* Encode a list of absolute video paths (wide). out_count entries in
 * videos[]. Prints mirror the Python encoder's stdout lines through
 * the log hook. Returns batch stats. */
AgvStats agv_encode_files(const wchar_t *const *videos,
                          const wchar_t *const *subs_or_null, int n,
                          const AgvOptions *opt, AgvHooks *hk);

/* Collect video files from inputs (files/dirs/globs), mirroring
 * collect_video_files. Returns malloc'd array of malloc'd wide paths
 * (free with agv_free_paths). recursive!=0 walks subfolders. */
wchar_t **agv_collect_videos(wchar_t **inputs, int ninputs, int recursive,
                             int *out_count, AgvHooks *hk);
void agv_free_paths(wchar_t **paths, int n);

/* Defaults matching the Python encoder globals. */
void agv_options_init(AgvOptions *opt);

#endif /* AGVCORE_H */
