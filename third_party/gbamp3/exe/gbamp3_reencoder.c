/*
 * GBAmp3 Re-encoder — single-file Windows GUI (native C / Win32).
 *
 * Self-contained: a static FFmpeg build is embedded (zlib-compressed
 * resource) and extracted to "<output folder>\.gbamp3-ffmpeg.exe" for
 * each batch, so no Python, FFmpeg install, or any other file is
 * needed on the target machine. All temp locations (staged encoder,
 * .tmp.mp3 staging files, TEMP/TMP/TMPDIR for FFmpeg) stay inside the
 * output folder. Every child process runs windowless
 * (CREATE_NO_WINDOW + SW_HIDE).
 *
 * Modes:
 *   GBAmp3 Re-encoder.exe                     GUI
 *   GBAmp3 Re-encoder.exe folder|file ...     GUI with paths queued
 *   GBAmp3 Re-encoder.exe --mp3-encode <folder> <outfolder> <rate>
 *        <bitrate_kbps> <overwrite:0|1> [normalize:0|1] [thumb:0|1]
 *        headless batch (thumb defaults to 1)
 *        (legacy 4-arg form without <outfolder> defaults to
 *         <folder>/GBAmp3; log lines match the former Python app)
 *   GBAmp3 Re-encoder.exe --selftest <resultfile> <folder> [cancel] [shot.bmp]
 *        GUI automation used by the Wine test harness.
 *
 * What it does: finds every .mp3 under the chosen folder (recursively,
 * skipping the output folder itself), re-encodes each to mono at the
 * selected sample rate/bitrate with FFmpeg (libmp3lame, ID3v2.3,
 * metadata copied by FFmpeg defaults), and writes the copies into
 * the output folder (default <folder>/GBAmp3, user-definable)
 * preserving relative paths and the source ID3 tags byte-for-byte
 * (the original ID3v2 chunk incl. album art, and ID3v1 trailer if
 * present, are spliced onto the re-encoded audio). Partial files
 * are staged as .tmp next to the destination and renamed on
 * success.
 */

#define UNICODE 1
#define _UNICODE 1
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define WINVER 0x0601
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <zlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APP_TITLE_W L"GBAmp3 Re-encoder \u2014 mono MP3 copies for GBAmp3"
#define APP_VERSION_W L"2.0.0"
#define IDR_FFMPEG 101
#define IDI_APPICON 201

#define ID_EDIT_FOLDER   1001
#define ID_BROWSE_FOLDER 1002
#define ID_EDIT_OUTPUT   1003
#define ID_BROWSE_OUTPUT 1004
#define ID_COMBO_RATE    1005
#define ID_COMBO_BITRATE 1006
#define ID_FILE_LIST     1007
#define ID_ENCODE        1008
#define ID_CANCEL        1009
#define ID_CHECK_NORM    1010
#define ID_CHECK_OVER    1011
#define ID_PROGRESS      1012
#define ID_STATUS        1013
#define ID_LOG           1014
#define ID_CHECK_THUMB   1015

#define WM_APP_LOG       (WM_APP + 1)
#define WM_APP_PROGRESS  (WM_APP + 2)
#define WM_APP_DONE      (WM_APP + 3)

#define SKIP_BOUND 4

static const wchar_t *RATE_LABELS[] = {
    L"16000 Hz (default - smoothest playback)",
    L"22050 Hz (standard GBAmp3 rate)",
    L"32000 Hz",
    L"44100 Hz (original rate class)",
};
static const int RATE_VALUES[] = {16000, 22050, 32000, 44100};
static const wchar_t *BITRATE_LABELS[] = {
    L"64 kbps (recommended)",
    L"48 kbps (smaller)",
    L"96 kbps",
    L"128 kbps (best quality)",
};
static const wchar_t *BITRATE_VALUES[] = {L"64k", L"48k", L"96k", L"128k"};
#define RATE_COUNT 4
#define BITRATE_COUNT 4

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    return p;
}
static void *xrealloc(void *p, size_t n) {
    return realloc(p, n ? n : 1);
}
static wchar_t *xstrdup(const wchar_t *s) {
    size_t n = wcslen(s) + 1;
    wchar_t *p = xmalloc(n * sizeof(wchar_t));
    if (p) memcpy(p, s, n * sizeof(wchar_t));
    return p;
}

/* Growable wide-string buffer for command lines / messages. */
typedef struct { wchar_t *buf; size_t len, cap; } WStr;
static void wstr_init(WStr *w) { w->buf = NULL; w->len = w->cap = 0; }
static void wstr_free(WStr *w) { free(w->buf); w->buf = NULL; w->len = w->cap = 0; }
static int wstr_reserve(WStr *w, size_t extra) {
    if (w->len + extra + 1 > w->cap) {
        size_t nc = (w->len + extra + 1) * 2 + 64;
        wchar_t *nb = xrealloc(w->buf, nc * sizeof(wchar_t));
        if (!nb) return 0;
        w->buf = nb; w->cap = nc;
    }
    return 1;
}
static void wstr_cat(WStr *w, const wchar_t *s) {
    size_t n = wcslen(s);
    if (!wstr_reserve(w, n)) return;
    memcpy(w->buf + w->len, s, n * sizeof(wchar_t));
    w->len += n;
    w->buf[w->len] = 0;
}
static void wstr_catn(WStr *w, const wchar_t *s, size_t n) {
    if (!wstr_reserve(w, n)) return;
    memcpy(w->buf + w->len, s, n * sizeof(wchar_t));
    w->len += n;
    w->buf[w->len] = 0;
}
/* Append one argument, quoted per Windows rules if needed. */
static void wstr_arg(WStr *w, const wchar_t *s) {
    size_t n = wcslen(s), i, bs = 0;
    int need = (n == 0);
    for (i = 0; i < n; i++) {
        if (s[i] == L' ' || s[i] == L'\t' || s[i] == L'"') need = 1;
    }
    if (w->len) wstr_cat(w, L" ");
    if (!need) { wstr_cat(w, s); return; }
    wstr_cat(w, L"\"");
    for (i = 0; i < n; i++) {
        if (s[i] == L'\\') { bs++; continue; }
        if (s[i] == L'"') {
            while (bs) { wstr_cat(w, L"\\\\"); bs--; }
            wstr_cat(w, L"\\\"");
            continue;
        }
        while (bs) { wstr_cat(w, L"\\"); bs--; }
        wstr_catn(w, &s[i], 1);
    }
    while (bs) { wstr_cat(w, L"\\\\"); bs--; }
    wstr_cat(w, L"\"");
}

static int path_is_dir(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

/* Absolute path without trailing slash (except drive root "C:\"). */
static wchar_t *abs_path(const wchar_t *p) {
    wchar_t buf[32768];
    DWORD n = GetFullPathNameW(p, 32768, buf, NULL);
    if (n == 0 || n >= 32768) return xstrdup(p);
    size_t len = wcslen(buf);
    while (len > 3 && buf[len - 1] == L'\\') buf[--len] = 0;
    return xstrdup(buf);
}

static int path_equal_ci(const wchar_t *a, const wchar_t *b) {
    return _wcsicmp(a, b) == 0;
}

static wchar_t *path_join(const wchar_t *a, const wchar_t *b) {
    WStr w; wstr_init(&w);
    wstr_cat(&w, a);
    size_t la = wcslen(a);
    if (la && a[la - 1] != L'\\' && a[la - 1] != L'/') wstr_cat(&w, L"\\");
    wstr_cat(&w, b);
    return w.buf;
}

static int ends_with_ci(const wchar_t *s, const wchar_t *suffix) {
    size_t ls = wcslen(s), lf = wcslen(suffix);
    if (ls < lf) return 0;
    return _wcsicmp(s + ls - lf, suffix) == 0;
}

static int mkdirs(const wchar_t *path) {
    wchar_t *copy = xstrdup(path);
    if (!copy) return 0;
    size_t len = wcslen(copy);
    size_t start = 1;
    if (len >= 2 && copy[0] == L'\\' && copy[1] == L'\\') {
        /* UNC: never create the \\server\share part itself. */
        const wchar_t *p1 = wcschr(copy + 2, L'\\');
        const wchar_t *p2 = p1 ? wcschr(p1 + 1, L'\\') : NULL;
        start = p2 ? (size_t)(p2 - copy) : len;
    }
    for (size_t i = start; i <= len; i++) {
        if (copy[i] == L'\\' || copy[i] == L'/' || copy[i] == 0) {
            wchar_t save = copy[i];
            copy[i] = 0;
            if (copy[0] && !path_is_dir(copy)) {
                if (!CreateDirectoryW(copy, NULL)) {
                    DWORD e = GetLastError();
                    if (e != ERROR_ALREADY_EXISTS) { free(copy); return 0; }
                }
            }
            copy[i] = save;
        }
    }
    free(copy);
    return path_is_dir(path);
}

/* ------------------------------------------------------------------ */
/* file enumeration                                                    */
/* ------------------------------------------------------------------ */

typedef struct { wchar_t **v; size_t n, cap; } StrList;
static void sl_push(StrList *l, wchar_t *s) {
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 64;
        l->v = xrealloc(l->v, l->cap * sizeof(wchar_t *));
    }
    l->v[l->n++] = s;
}
static void sl_free(StrList *l) {
    for (size_t i = 0; i < l->n; i++) free(l->v[i]);
    free(l->v);
    l->v = NULL; l->n = l->cap = 0;
}

typedef void (*LogFn)(void *ctx, const wchar_t *msg);
typedef void (*ProgressFn)(void *ctx, int overall_permille, int file_permille,
                           const wchar_t *rel);

typedef struct {
    const wchar_t *root_abs;   /* absolute source root */
    const wchar_t *out_abs;    /* absolute output root (may be empty) */
    LogFn log; void *log_ctx;
} FindCtx;

static volatile LONG g_cancel = 0;

static void scan_dir(FindCtx *ctx, const wchar_t *dir_abs, StrList *out) {
    WStr pat; wstr_init(&pat);
    wstr_cat(&pat, dir_abs);
    if (pat.len && pat.buf[pat.len - 1] != L'\\') wstr_cat(&pat, L"\\");
    wstr_cat(&pat, L"*");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.buf, &fd);
    wstr_free(&pat);
    if (h == INVALID_HANDLE_VALUE) {
        if (ctx->log) {
            wchar_t msg[1024];
            _snwprintf(msg, 1024, L"WARN cannot read folder: %s", dir_abs);
            ctx->log(ctx->log_ctx, msg);
        }
        return;
    }
    do {
        if (g_cancel) break;
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        wchar_t *full = path_join(dir_abs, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            int skip = 0;
            if (ctx->out_abs && path_equal_ci(full, ctx->out_abs)) skip = 1;
            if (!skip) {
                wchar_t *def = path_join(ctx->root_abs, L"GBAmp3");
                if (path_equal_ci(full, def)) skip = 1;
                free(def);
            }
            if (!skip) scan_dir(ctx, full, out);
        } else if (ends_with_ci(fd.cFileName, L".mp3")) {
            sl_push(out, full);
            full = NULL;
        }
        free(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static int rel_cmp_ci(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) {
        wchar_t ca = towlower(*a), cb = towlower(*b);
        if (ca != cb) return ca < cb ? -1 : 1;
        a++; b++;
    }
    if (*a) return 1;
    if (*b) return -1;
    return 0;
}

/* Relpath for a full path inside root_abs (root_abs has no trailing
 * slash unless it is a drive root). Caller frees. */
static wchar_t *rel_of(const wchar_t *root_abs, const wchar_t *full) {
    size_t rl = wcslen(root_abs);
    const wchar_t *p = full + rl;
    if (*p == L'\\' || *p == L'/') p++;
    return xstrdup(p);
}

typedef struct { wchar_t *full; wchar_t *rel; } FullRel;

static int cmp_fullrel(const void *a, const void *b) {
    const FullRel *pa = (const FullRel *)a;
    const FullRel *pb = (const FullRel *)b;
    int c = rel_cmp_ci(pa->rel, pb->rel);
    if (c) return c;
    return _wcsicmp(pa->full, pb->full);
}

/* Returns sorted list of absolute .mp3 paths (caller sl_free). */
static StrList find_mp3s(const wchar_t *root_abs, const wchar_t *out_abs,
                         LogFn log, void *log_ctx) {
    StrList out = {0};
    FindCtx ctx = {root_abs, out_abs, log, log_ctx};
    scan_dir(&ctx, root_abs, &out);
    if (out.n > 1) {
        FullRel *pairs = xmalloc(out.n * sizeof(FullRel));
        if (pairs) {
            for (size_t i = 0; i < out.n; i++) {
                pairs[i].full = out.v[i];
                pairs[i].rel = rel_of(root_abs, out.v[i]);
            }
            qsort(pairs, out.n, sizeof(FullRel), cmp_fullrel);
            for (size_t i = 0; i < out.n; i++) {
                out.v[i] = pairs[i].full;
                free(pairs[i].rel);
            }
            free(pairs);
        }
    }
    return out;
}

/* ------------------------------------------------------------------ */
/* bundled ffmpeg extraction                                           */
/* ------------------------------------------------------------------ */

/* Resource layout: uint64 raw size (LE), then zlib stream. */
static int extract_ffmpeg(const wchar_t *dst, uint64_t *raw_size_out) {
    HRSRC hrs = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_FFMPEG), MAKEINTRESOURCEW(10));
    if (!hrs) return 0;
    HGLOBAL hg = LoadResource(NULL, hrs);
    if (!hg) return 0;
    const unsigned char *data = (const unsigned char *)LockResource(hg);
    DWORD rsize = SizeofResource(NULL, hrs);
    if (!data || rsize < 8) return 0;
    uint64_t raw = 0;
    for (int i = 0; i < 8; i++) raw |= (uint64_t)data[i] << (8 * i);
    unsigned char *plain = xmalloc((size_t)raw);
    if (!plain) return 0;
    uLongf destlen = (uLongf)raw;
    int zr = uncompress(plain, &destlen, data + 8, rsize - 8);
    if (zr != Z_OK || destlen != raw) { free(plain); return 0; }
    HANDLE f = CreateFileW(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { free(plain); return 0; }
    uint64_t off = 0;
    int ok = 1;
    while (off < raw) {
        DWORD want = (DWORD)((raw - off) > 0x400000 ? 0x400000 : (raw - off));
        DWORD wrote = 0;
        if (!WriteFile(f, plain + off, want, &wrote, NULL) || wrote != want) {
            ok = 0; break;
        }
        off += wrote;
    }
    CloseHandle(f);
    free(plain);
    if (!ok) { DeleteFileW(dst); return 0; }
    if (raw_size_out) *raw_size_out = raw;
    return 1;
}

static uint64_t file_size_of(const wchar_t *p) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fad)) return UINT64_MAX;
    return ((uint64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
}

/* Stage ffmpeg into out_root; returns path (caller frees) or NULL. */
static wchar_t *stage_ffmpeg(const wchar_t *out_root, LogFn log, void *ctx) {
    wchar_t *staged = path_join(out_root, L".gbamp3-ffmpeg.exe");
    HRSRC hrs = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_FFMPEG), MAKEINTRESOURCEW(10));
    if (!hrs) {
        if (log) log(ctx, L"ERROR: bundled ffmpeg resource missing");
        free(staged);
        return NULL;
    }
    DWORD rsize = SizeofResource(NULL, hrs);
    if (rsize < 8) { free(staged); return NULL; }
    HGLOBAL hg = LoadResource(NULL, hrs);
    const unsigned char *hdr = hg ? (const unsigned char *)LockResource(hg) : NULL;
    if (!hdr) { free(staged); return NULL; }
    uint64_t raw = 0;
    for (int i = 0; i < 8; i++) raw |= (uint64_t)hdr[i] << (8 * i);
    if (file_size_of(staged) == raw) return staged;  /* already staged */
    uint64_t got = 0;
    if (!extract_ffmpeg(staged, &got) || got != raw) {
        wchar_t msg[512];
        _snwprintf(msg, 512, L"ERROR: cannot stage bundled ffmpeg in %s", out_root);
        if (log) log(ctx, msg);
        free(staged);
        return NULL;
    }
    return staged;
}

/* ------------------------------------------------------------------ */
/* child process helpers                                               */
/* ------------------------------------------------------------------ */

/* Quote/build a command line from an argv array (incl. exe at [0]). */
static wchar_t *build_cmdline(wchar_t **argv, int argc) {
    WStr w; wstr_init(&w);
    for (int i = 0; i < argc; i++) wstr_arg(&w, argv[i]);
    return w.buf;
}

typedef struct {
    HANDLE hproc;
    int exit_code;
    int cancelled;
} ChildResult;

/* Run a command with merged stdout+stderr pipe. Bytes are fed to
 * on_bytes (may be NULL). Polls g_cancel every 100 ms. */
typedef void (*BytesFn)(void *ctx, const unsigned char *data, DWORD len);
static int run_merged(wchar_t **argv, int argc, BytesFn on_bytes, void *bctx,
                      ChildResult *res) {
    memset(res, 0, sizeof(*res));
    res->exit_code = -1;
    wchar_t *cmd = build_cmdline(argv, argc);
    if (!cmd) return 0;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { free(cmd); return 0; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    wchar_t nul_name[] = L"NUL";
    HANDLE hin = CreateFileW(nul_name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    STARTUPINFOW si = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hin;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi = {0};
    BOOL ok = FALSE;
    if (hin != INVALID_HANDLE_VALUE) {
        ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE,
                            CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    }
    free(cmd);
    CloseHandle(wr);
    if (hin != INVALID_HANDLE_VALUE) CloseHandle(hin);
    if (!ok) { CloseHandle(rd); return 0; }
    res->hproc = pi.hProcess;
    unsigned char buf[8192];
    for (;;) {
        DWORD avail = 0;
        if (!PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL)) break;
        if (avail == 0) {
            DWORD wc = WaitForSingleObject(pi.hProcess, 20);
            if (wc == WAIT_OBJECT_0) {
                /* drain whatever remains */
                DWORD got;
                while (ReadFile(rd, buf, sizeof(buf), &got, NULL) && got) {
                    if (on_bytes) on_bytes(bctx, buf, got);
                }
                break;
            }
            if (g_cancel) {
                TerminateProcess(pi.hProcess, 1);
                res->cancelled = 1;
                DWORD got;
                while (ReadFile(rd, buf, sizeof(buf), &got, NULL) && got) {
                    if (on_bytes) on_bytes(bctx, buf, got);
                }
                break;
            }
            continue;
        }
        DWORD got = 0;
        if (!ReadFile(rd, buf, sizeof(buf), &got, NULL) || got == 0) break;
        if (on_bytes) on_bytes(bctx, buf, got);
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD ec = 1;
    GetExitCodeProcess(pi.hProcess, &ec);
    res->exit_code = (int)ec;
    CloseHandle(pi.hThread);
    /* hproc left open for caller to close via res */
    return 1;
}

/* byte line accumulator for merged ffmpeg output */
typedef struct {
    char *buf; size_t len, cap;
    char last_err[512];
    uint64_t duration_us;
    uint64_t last_out_us;
    int saw_progress_end;
    ProgressFn prog; void *prog_ctx;
    int overall_base_permille, overall_span_permille;
    const wchar_t *rel;
} PipeSink;

static void sink_append(PipeSink *s, const unsigned char *data, DWORD len) {
    if (s->len + len + 1 > s->cap) {
        size_t nc = (s->len + len + 1) * 2 + 4096;
        s->buf = xrealloc(s->buf, nc);
        s->cap = nc;
    }
    memcpy(s->buf + s->len, data, len);
    s->len += len;
    s->buf[s->len] = 0;
}

static uint64_t parse_duration_us(const char *text) {
    const char *p = strstr(text, "Duration: ");
    if (!p) return 0;
    p += 10;
    int hh = 0, mm = 0, ss = 0, cc = 0;
    if (sscanf(p, "%d:%d:%d.%d", &hh, &mm, &ss, &cc) < 3) return 0;
    return (((uint64_t)hh * 3600 + (uint64_t)mm * 60 + (uint64_t)ss) * 1000000ULL)
         + (uint64_t)cc * 10000ULL;
}

static void sink_line(PipeSink *s, const char *line) {
    /* progress keys */
    if (!strncmp(line, "out_time_ms=", 12)) {
        uint64_t us = strtoull(line + 12, NULL, 10);
        s->last_out_us = us;
        if (s->prog && s->duration_us) {
            int fp = (int)(us * 1000ULL / s->duration_us);
            if (fp > 1000) fp = 1000;
            int overall = s->overall_base_permille + fp * s->overall_span_permille / 1000;
            s->prog(s->prog_ctx, overall, fp, s->rel);
        }
        return;
    }
    if (!strncmp(line, "progress=", 9) || !strncmp(line, "frame=", 6) ||
        !strncmp(line, "fps=", 4) || !strncmp(line, "stream_0_0_q=", 13) ||
        !strncmp(line, "bitrate=", 8) || !strncmp(line, "total_size=", 11) ||
        !strncmp(line, "out_time_us=", 12) || !strncmp(line, "dup_frames=", 11) ||
        !strncmp(line, "drop_frames=", 12) || !strncmp(line, "speed=", 6)) {
        if (!strncmp(line, "progress=end", 12)) s->saw_progress_end = 1;
        return;
    }
    /* trim trailing spaces/CR */
    size_t n = strlen(line);
    while (n && (line[n - 1] == ' ' || line[n - 1] == '\t' || line[n - 1] == '\r')) n--;
    if (n == 0) return;
    if (n >= sizeof(s->last_err)) n = sizeof(s->last_err) - 1;
    memcpy(s->last_err, line, n);
    s->last_err[n] = 0;
}

static void sink_bytes(void *ctx, const unsigned char *data, DWORD len) {
    PipeSink *s = (PipeSink *)ctx;
    sink_append(s, data, len);
    /* consume complete lines */
    size_t start = 0;
    for (size_t i = 0; i < s->len; i++) {
        if (s->buf[i] == '\n') {
            size_t ln = i - start;
            char *line = xmalloc(ln + 1);
            memcpy(line, s->buf + start, ln);
            line[ln] = 0;
            sink_line(s, line);
            free(line);
            start = i + 1;
        }
    }
    if (start) {
        memmove(s->buf, s->buf + start, s->len - start);
        s->len -= start;
        s->buf[s->len] = 0;
    }
}

static wchar_t *utf8_to_wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w;
    if (n <= 0) {
        n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
        if (n <= 0) return xstrdup(L"");
        w = xmalloc(n * sizeof(wchar_t));
        MultiByteToWideChar(CP_ACP, 0, s, -1, w, n);
        return w;
    }
    w = xmalloc(n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

/* Probe duration (microseconds, 0 = unknown) via ffmpeg -i stderr. */
static uint64_t probe_duration_us(const wchar_t *exe, const wchar_t *src) {
    wchar_t *args[] = {(wchar_t *)exe, L"-hide_banner", L"-nostdin", L"-i", (wchar_t *)src};
    PipeSink sink = {0};
    ChildResult res;
    if (run_merged(args, 5, sink_bytes, &sink, &res)) CloseHandle(res.hproc);
    uint64_t d = parse_duration_us(sink.buf ? sink.buf : "");
    free(sink.buf);
    return d;
}

/* ------------------------------------------------------------------ */
/* encode core                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    LogFn log; void *log_ctx;
    ProgressFn prog; void *prog_ctx;
} EncodeHooks;

static void log_fmt(EncodeHooks *hk, const wchar_t *fmt, ...) {
    if (!hk->log) return;
    wchar_t buf[8192];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 8192, fmt, ap);
    va_end(ap);
    buf[8191] = 0;
    hk->log(hk->log_ctx, buf);
}

/* --- ID3 tag splice -------------------------------------------------
 * FFmpeg rewrites tags (values preserved, bytes not: frame order and
 * custom frames differ, APIC dropped with -vn). To retain all source
 * metadata byte-for-byte (incl. album art and ID3v1 trailer), the
 * source file's original ID3v2 tag chunk (and ID3v1 trailer, if any)
 * is copied verbatim around the re-encoded audio frames. */
static int read_at(HANDLE h, uint64_t off, void *buf, DWORD len) {
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(h, li, NULL, FILE_BEGIN)) return 0;
    DWORD done = 0;
    while (done < len) {
        DWORD got = 0;
        if (!ReadFile(h, (unsigned char *)buf + done, len - done, &got, NULL) || !got)
            return 0;
        done += got;
    }
    return 1;
}
static int handle_size(HANDLE h, uint64_t *out) {
    LARGE_INTEGER li;
    if (!GetFileSizeEx(h, &li)) return 0;
    *out = (uint64_t)li.QuadPart;
    return 1;
}
static int id3v2_total(HANDLE h, uint64_t fsize, uint64_t *total) {
    *total = 0;
    if (fsize < 10) return 0;
    unsigned char hdr[10];
    if (!read_at(h, 0, hdr, 10)) return 0;
    if (hdr[0] != 'I' || hdr[1] != 'D' || hdr[2] != '3') return 0;
    if (hdr[3] < 2 || hdr[3] > 4) return 0;
    if ((hdr[6] & 0x80) || (hdr[7] & 0x80) || (hdr[8] & 0x80) || (hdr[9] & 0x80))
        return 0; /* size must be synchsafe */
    uint64_t sz = ((uint64_t)hdr[6] << 21) | ((uint64_t)hdr[7] << 14) |
                  ((uint64_t)hdr[8] << 7) | hdr[9];
    uint64_t tot = 10 + sz + ((hdr[5] & 0x10) ? 10 : 0); /* optional footer */
    if (tot > fsize) return 0;
    *total = tot;
    return 1;
}
static int has_id3v1(HANDLE h, uint64_t fsize) {
    if (fsize < 128) return 0;
    char tag[3];
    return read_at(h, fsize - 128, tag, 3) && !memcmp(tag, "TAG", 3);
}
static int copy_range(HANDLE in, uint64_t off, uint64_t len, HANDLE out) {
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(in, li, NULL, FILE_BEGIN)) return 0;
    unsigned char buf[65536];
    while (len) {
        DWORD want = len > sizeof(buf) ? (DWORD)sizeof(buf) : (DWORD)len;
        DWORD got = 0;
        if (!ReadFile(in, buf, want, &got, NULL) || !got) return 0;
        DWORD put = 0;
        if (!WriteFile(out, buf, got, &put, NULL) || put != got) return 0;
        len -= got;
    }
    return 1;
}
/* Returns 1 = spliced (*out_path set), 0 = nothing to preserve,
 * -1 = splice failed (caller falls back to the unspliced temp file). */
static int splice_file_tags(const wchar_t *src, const wchar_t *tmp,
                            const wchar_t *dst, EncodeHooks *hk,
                            wchar_t **out_path) {
    *out_path = NULL;
    HANDLE hs = CreateFileW(src, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hs == INVALID_HANDLE_VALUE) return -1;
    HANDLE ht = CreateFileW(tmp, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (ht == INVALID_HANDLE_VALUE) { CloseHandle(hs); return -1; }
    uint64_t ssz = 0, tsz = 0, stag = 0, ttag = 0;
    int ok = handle_size(hs, &ssz) && handle_size(ht, &tsz);
    int sHas2 = ok && id3v2_total(hs, ssz, &stag);
    int tHas2 = ok && id3v2_total(ht, tsz, &ttag);
    int sHas1 = ok && has_id3v1(hs, ssz);
    int tHas1 = ok && has_id3v1(ht, tsz);
    int result = 0;
    if (ok && (sHas2 || sHas1)) {
        WStr w; wstr_init(&w);
        wstr_cat(&w, dst);
        wstr_cat(&w, L".spl");
        wchar_t *opath = w.buf;
        HANDLE ho = CreateFileW(opath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, NULL);
        if (ho != INVALID_HANDLE_VALUE) {
            uint64_t audio_end = tsz - (tHas1 ? 128 : 0);
            uint64_t audio_start = tHas2 ? ttag : 0;
            int good = 1;
            if (sHas2) good = copy_range(hs, 0, stag, ho);
            else if (tHas2) good = copy_range(ht, 0, ttag, ho);
            if (good && audio_end > audio_start)
                good = copy_range(ht, audio_start, audio_end - audio_start, ho);
            if (good && sHas1) good = copy_range(hs, ssz - 128, 128, ho);
            CloseHandle(ho);
            if (good) {
                *out_path = opath;
                result = 1;
            } else {
                DeleteFileW(opath);
                free(opath);
                result = -1;
                if (hk && hk->log)
                    log_fmt(hk, L"WARN tag splice failed for %s (kept ffmpeg tags)", dst);
            }
        } else {
            free(opath);
            result = -1;
            if (hk && hk->log)
                log_fmt(hk, L"WARN tag splice failed for %s (kept ffmpeg tags)", dst);
        }
    }
    CloseHandle(ht);
    CloseHandle(hs);
    return result;
}

/* --- GBAmp3 fast thumbnail (small BMP APIC) ---------------------------
 * The GBAmp3 plugin displays album art only from this thumbnail: a BMP
 * of at most 64x60, produced by FFmpeg from the source cover and
 * embedded as an extra APIC frame after the preserved source frames
 * (original cover kept for desktop players). BMP needs no entropy
 * decoding on the GBA, so the thumbnail appears instantly. */

static int write_all(HANDLE h, const uint8_t *buf, uint32_t len)
{
    DWORD put = 0;
    while (put < len) {
        DWORD n = 0;
        if (!WriteFile(h, buf + put, len - put, &n, NULL) || n == 0) return 0;
        put += n;
    }
    return 1;
}

static uint32_t synchsafe_decode(const uint8_t *p)
{
    return ((uint32_t)(p[0] & 0x7F) << 21) | ((uint32_t)(p[1] & 0x7F) << 14) |
           ((uint32_t)(p[2] & 0x7F) << 7) | (uint32_t)(p[3] & 0x7F);
}

static void synchsafe_encode(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 21) & 0x7F);
    p[1] = (uint8_t)((v >> 14) & 0x7F);
    p[2] = (uint8_t)((v >> 7) & 0x7F);
    p[3] = (uint8_t)(v & 0x7F);
}

/* Extract a <=64x60 BMP thumbnail of src's cover via FFmpeg.
 * Returns malloc'd BMP bytes, or NULL (no cover / FFmpeg failed). */
static uint8_t *extract_thumb_bmp(const wchar_t *exe, const wchar_t *src,
                                  const wchar_t *thumb_path, uint32_t *out_len)
{
    wchar_t *args[] = {(wchar_t *)exe, L"-y", L"-v", L"error", L"-nostdin",
                       L"-i", (wchar_t *)src, L"-map", L"0:v:0",
                       L"-frames:v", L"1", L"-vf",
                       L"scale=64:60:force_original_aspect_ratio=decrease",
                       (wchar_t *)thumb_path};   /* .bmp extension selects the encoder */
    PipeSink sink = {0};
    ChildResult res;
    uint8_t *buf = NULL;
    *out_len = 0;
    if (run_merged(args, 14, sink_bytes, &sink, &res)) CloseHandle(res.hproc);
    free(sink.buf);
    if (res.exit_code != 0 || res.cancelled || g_cancel) return NULL;
    {
        HANDLE hf = CreateFileW(thumb_path, GENERIC_READ, FILE_SHARE_READ,
                                NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        uint64_t sz = 0;
        if (hf != INVALID_HANDLE_VALUE && handle_size(hf, &sz) &&
            sz > 54 && sz < (1u << 20)) {
            buf = (uint8_t *)xmalloc((size_t)sz);
            if (buf && read_at(hf, 0, buf, (uint32_t)sz)) *out_len = (uint32_t)sz;
            else { free(buf); buf = NULL; }
        }
        if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
    }
    return buf;
}

static int thumb_frame_id_ok(const uint8_t *p, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (!((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= '0' && p[i] <= '9')))
            return 0;
    return 1;
}

/* Insert a BMP picture frame at the end of the ID3v2 frames in the
 * file at path, rewriting via a sibling temp file. Original frames
 * (incl. the real cover) are preserved byte-for-byte; tag padding
 * and any footer are dropped. Handles ID3v2.2 (PIC frame, 6-byte
 * headers) and extended headers on v2.3/v2.4. Returns 1 on success. */
static int insert_bmp_apic(const wchar_t *path, const uint8_t *bmp, uint32_t bmp_len)
{
    HANDLE hf;
    uint64_t fsz = 0;
    uint8_t hdr[10];
    int major, flags, ok = 0;
    uint32_t tag_size, pos;
    uint64_t tag_total;
    uint8_t *tag = NULL;

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    if (!handle_size(hf, &fsz) || fsz < 10 || !read_at(hf, 0, hdr, 10) ||
        memcmp(hdr, "ID3", 3) != 0) goto done;
    major = hdr[3];
    flags = hdr[5];
    if (major < 2 || major > 4) goto done;
    if (major == 2 && (flags & 0x40)) goto done;   /* v2.2 compression flag */
    tag_size = synchsafe_decode(hdr + 6);
    tag_total = 10ull + tag_size + ((flags & 0x10) ? 10 : 0);
    if (tag_size == 0 || tag_total > fsz || tag_size > (32u << 20)) goto done;
    tag = (uint8_t *)xmalloc(tag_size);
    if (!tag || !read_at(hf, 10, tag, tag_size)) goto done;
    {
        const int hdrlen = (major == 2) ? 6 : 10;
        const int idlen = (major == 2) ? 3 : 4;
        uint32_t frames_end;
        /* skip extended header (v2.3 size excludes the size field,
         * v2.4 synchsafe size includes it; accept either for v2.3) */
        pos = 0;
        if (major >= 3 && (flags & 0x40) && tag_size >= 4) {
            if (major >= 4) {
                uint32_t v = synchsafe_decode(tag);
                if (v >= 10 && v <= tag_size) pos = v;
            } else {
                uint32_t v = ((uint32_t)tag[0] << 24) | ((uint32_t)tag[1] << 16) |
                             ((uint32_t)tag[2] << 8) | tag[3];
                uint32_t c1 = 4 + v, c2 = v;
                if (c1 + 4 <= tag_size && (tag[c1] == 0 || thumb_frame_id_ok(tag + c1, 4)))
                    pos = c1;
                else if (c2 + 4 <= tag_size && (tag[c2] == 0 || thumb_frame_id_ok(tag + c2, 4)))
                    pos = c2;
            }
        }
        while (pos + (uint32_t)hdrlen <= tag_size) {
            const uint8_t *fh = tag + pos;
            uint32_t fs;
            if (!thumb_frame_id_ok(fh, idlen)) break;
            if (major == 2)
                fs = ((uint32_t)fh[3] << 16) | ((uint32_t)fh[4] << 8) | fh[5];
            else if (major == 4)
                fs = synchsafe_decode(fh + 4);
            else
                fs = (((uint32_t)fh[4] << 24) | ((uint32_t)fh[5] << 16) |
                      ((uint32_t)fh[6] << 8) | fh[7]);
            if (fs == 0 || pos + (uint32_t)hdrlen + fs > tag_size) break;
            pos += (uint32_t)hdrlen + fs;
        }
        frames_end = pos;
        {
            static const uint8_t apic_pre[] = {
                0, 'i', 'm', 'a', 'g', 'e', '/', 'b', 'm', 'p', 0, 3, 0
            };
            static const uint8_t pic_pre[] = {0, 'B', 'M', 'P', 3, 0};
            const uint8_t *pre = (major == 2) ? pic_pre : apic_pre;
            uint32_t pre_len = (major == 2) ? (uint32_t)sizeof(pic_pre)
                                            : (uint32_t)sizeof(apic_pre);
            uint32_t body_len = pre_len + bmp_len;
            uint32_t frame_len = (uint32_t)hdrlen + body_len;
            uint32_t new_tag_size = frames_end + frame_len;
            uint8_t fh2[10];
            uint8_t nhdr[10];
            WStr tw;
            wchar_t *tpath;
            HANDLE ho;
            memset(fh2, 0, sizeof(fh2));
            if (major == 2) {
                memcpy(fh2, "PIC", 3);
                fh2[3] = (uint8_t)(body_len >> 16);
                fh2[4] = (uint8_t)(body_len >> 8);
                fh2[5] = (uint8_t)body_len;
            } else {
                memcpy(fh2, "APIC", 4);
                if (major == 4) synchsafe_encode(fh2 + 4, body_len);
                else {
                    fh2[4] = (uint8_t)(body_len >> 24);
                    fh2[5] = (uint8_t)(body_len >> 16);
                    fh2[6] = (uint8_t)(body_len >> 8);
                    fh2[7] = (uint8_t)body_len;
                }
            }
            memcpy(nhdr, hdr, 10);
            nhdr[5] = (uint8_t)(flags & ~0x10);   /* footer dropped */
            synchsafe_encode(nhdr + 6, new_tag_size);

            wstr_init(&tw); wstr_cat(&tw, path); wstr_cat(&tw, L".thb2");
            tpath = tw.buf;
            ho = CreateFileW(tpath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, NULL);
            if (ho == INVALID_HANDLE_VALUE) { free(tw.buf); goto done; }
            ok = write_all(ho, nhdr, 10) && write_all(ho, tag, frames_end) &&
                 write_all(ho, fh2, (uint32_t)hdrlen) &&
                 write_all(ho, pre, pre_len) &&
                 write_all(ho, bmp, bmp_len) &&
                 copy_range(hf, tag_total, fsz - tag_total, ho);
            CloseHandle(ho);
            CloseHandle(hf);
            hf = INVALID_HANDLE_VALUE;
            if (ok && MoveFileExW(tpath, path, MOVEFILE_REPLACE_EXISTING)) ok = 1;
            else { ok = 0; DeleteFileW(tpath); }
            free(tw.buf);
        }
    }
done:
    free(tag);
    if (hf != INVALID_HANDLE_VALUE) CloseHandle(hf);
    return ok;
}

/* Encode one file. Returns 1 ok, 0 fail, -1 cancelled. msg_out (wide,
 * caller frees) receives "12 KiB" or the error tail. */
static int encode_one(const wchar_t *exe, const wchar_t *src, const wchar_t *dst,
                      int rate, const wchar_t *bitrate_kbps, int norm, int thumb,
                      uint64_t duration_us, int idx, int total,
                      EncodeHooks *hk, const wchar_t *rel, wchar_t **msg_out) {
    *msg_out = NULL;
    WStr tmpw; wstr_init(&tmpw);
    wstr_cat(&tmpw, dst);
    wstr_cat(&tmpw, L".tmp");
    wchar_t *tmp = tmpw.buf;
    /* parent dir */
    wchar_t *parent = xstrdup(tmp);
    wchar_t *slash = wcsrchr(parent, L'\\');
    if (slash) {
        *slash = 0;
        if (!mkdirs(parent)) {
            log_fmt(hk, L"cannot create folder: %s", parent);
            free(parent);
            *msg_out = xstrdup(L"cannot create output folder");
            free(tmp);
            return 0;
        }
    }
    free(parent);
    wchar_t ratebuf[32];
    _snwprintf(ratebuf, 32, L"%d", rate);
    wchar_t *args[32];
    int argc = 0;
    args[argc++] = (wchar_t *)exe;
    args[argc++] = L"-y";
    args[argc++] = L"-v";
    args[argc++] = L"error";
    args[argc++] = L"-nostdin";
    args[argc++] = L"-progress";
    args[argc++] = L"pipe:1";
    args[argc++] = L"-i";
    args[argc++] = (wchar_t *)src;
    args[argc++] = L"-vn";
    args[argc++] = L"-ac";
    args[argc++] = L"1";
    args[argc++] = L"-ar";
    args[argc++] = ratebuf;
    args[argc++] = L"-codec:a";
    args[argc++] = L"libmp3lame";
    args[argc++] = L"-b:a";
    args[argc++] = (wchar_t *)bitrate_kbps;
    args[argc++] = L"-id3v2_version";
    args[argc++] = L"3";
    if (norm) {
        args[argc++] = L"-af";
        args[argc++] = L"loudnorm=I=-16:TP=-2:LRA=11";
    }
    args[argc++] = L"-f";
    args[argc++] = L"mp3";
    args[argc++] = tmp;
    PipeSink sink = {0};
    sink.duration_us = duration_us;
    sink.prog = hk->prog;
    sink.prog_ctx = hk->prog_ctx;
    sink.rel = rel;
    sink.overall_base_permille = total ? (idx - 1) * 1000 / total : 0;
    sink.overall_span_permille = total ? 1000 / total : 1000;
    ChildResult res;
    int spawned = run_merged(args, argc, sink_bytes, &sink, &res);
    if (!spawned) {
        *msg_out = xstrdup(L"cannot run ffmpeg");
        if (res.hproc) CloseHandle(res.hproc);
        free(sink.buf);
        free(tmp);
        return g_cancel ? -1 : 0;
    }
    CloseHandle(res.hproc);
    if (res.cancelled || g_cancel) {
        DeleteFileW(tmp);
        free(sink.buf);
        free(tmp);
        return -1;
    }
    uint64_t tsz = file_size_of(tmp);
    if (res.exit_code != 0 || tsz == UINT64_MAX || tsz == 0) {
        DeleteFileW(tmp);
        if (sink.last_err[0]) {
            *msg_out = utf8_to_wide(sink.last_err);
        } else {
            wchar_t b[64];
            _snwprintf(b, 64, L"ffmpeg exit %d", res.exit_code);
            *msg_out = xstrdup(b);
        }
        free(sink.buf);
        free(tmp);
        return 0;
    }
    {
        wchar_t *spliced = NULL;
        int sr = splice_file_tags(src, tmp, dst, hk, &spliced);
        if (sr > 0) {
            DeleteFileW(tmp);
            free(tmp);
            tmp = spliced;
        } else {
            free(spliced);
        }
    }
    if (thumb && !g_cancel) {
        WStr tw;
        uint32_t blen = 0;
        uint8_t *bmp;
        wstr_init(&tw); wstr_cat(&tw, dst); wstr_cat(&tw, L".thb.bmp");
        bmp = extract_thumb_bmp(exe, src, tw.buf, &blen);
        if (!bmp) {
            /* No embedded cover: fall back to a cover image file in
             * the source folder (folder.jpg, WMP AlbumArtLarge.jpg,
             * cover/front images) — where Windows gets the art for
             * files that carry none themselves. */
            static const wchar_t *cand[] = {
                L"folder.jpg", L"folder.jpeg", L"folder.png",
                L"cover.jpg", L"cover.jpeg", L"cover.png",
                L"front.jpg", L"front.png",
                L"AlbumArtLarge.jpg", L"AlbumArtSmall.jpg"
            };
            wchar_t *dir = xstrdup(src);
            wchar_t *slash = wcsrchr(dir, L'\\');
            if (slash) {
                size_t ci;
                *slash = 0;
                for (ci = 0; ci < sizeof(cand) / sizeof(cand[0]) && !bmp; ci++) {
                    wchar_t *ip = path_join(dir, cand[ci]);
                    if (GetFileAttributesW(ip) != INVALID_FILE_ATTRIBUTES)
                        bmp = extract_thumb_bmp(exe, ip, tw.buf, &blen);
                    free(ip);
                }
            }
            free(dir);
        }
        if (bmp) {
            if (!insert_bmp_apic(tmp, bmp, blen))
                log_fmt(hk, L"WARN thumbnail embed failed for %s", dst);
            free(bmp);
        }
        DeleteFileW(tw.buf);
        free(tw.buf);
    }
    if (!MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING)) {
        wchar_t b[128];
        _snwprintf(b, 128, L"cannot write output (error %lu)", GetLastError());
        *msg_out = xstrdup(b);
        DeleteFileW(tmp);
        free(sink.buf);
        free(tmp);
        return 0;
    }
    {
        wchar_t b[64];
        _snwprintf(b, 64, L"%llu KiB", (unsigned long long)(file_size_of(dst) / 1024));
        *msg_out = xstrdup(b);
    }
    free(sink.buf);
    free(tmp);
    return 1;
}

typedef struct { int ok, failed, skipped, cancelled; } EncodeStats;

static EncodeStats encode_folder(const wchar_t *folder, const wchar_t *out_root_in,
                                 int rate, const wchar_t *bitrate_kbps,
                                 int overwrite, int norm, int thumb, EncodeHooks *hk) {
    EncodeStats st = {0, 0, 0, 0};
    wchar_t *folder_abs = abs_path(folder);
    wchar_t *out_root = abs_path(out_root_in);
    if (path_equal_ci(out_root, folder_abs)) {
        log_fmt(hk, L"Output folder must differ from the music folder (sources would be overwritten).");
        free(folder_abs); free(out_root);
        st.failed = 1;
        return st;
    }
    StrList files = find_mp3s(folder_abs, out_root, hk->log, hk->log_ctx);
    if (files.n == 0) {
        log_fmt(hk, L"No .mp3 files found under %s", folder_abs);
        sl_free(&files);
        free(folder_abs); free(out_root);
        return st;
    }
    if (!mkdirs(out_root)) {
        log_fmt(hk, L"ERROR: cannot create output folder: %s", out_root);
        st.failed = 1;
        sl_free(&files);
        free(folder_abs); free(out_root);
        return st;
    }
    SetEnvironmentVariableW(L"TEMP", out_root);
    SetEnvironmentVariableW(L"TMP", out_root);
    SetEnvironmentVariableW(L"TMPDIR", out_root);
    wchar_t *exe = stage_ffmpeg(out_root, hk->log, hk->log_ctx);
    if (!exe) {
        st.failed = 1;
        sl_free(&files);
        free(folder_abs); free(out_root);
        return st;
    }
    log_fmt(hk, L"%d file(s) -> %s @ %d Hz mono, %s%s%s",
            (int)files.n, out_root, rate, bitrate_kbps, norm ? L" loudnorm" : L"",
            thumb ? L" +GBAmp3-thumb" : L"");
    log_fmt(hk, L"encoder: %s", exe);
    if (hk->prog) hk->prog(hk->prog_ctx, 0, 0, NULL);
    for (size_t i = 0; i < files.n; i++) {
        if (g_cancel) { st.cancelled = 1; break; }
        const wchar_t *src = files.v[i];
        wchar_t *rel = rel_of(folder_abs, src);
        wchar_t *dst = path_join(out_root, rel);
        if (file_size_of(dst) != UINT64_MAX && !overwrite) {
            st.skipped++;
            log_fmt(hk, L"[%d/%d] SKIP (exists) %s", (int)i + 1, (int)files.n, rel);
            if (hk->prog) hk->prog(hk->prog_ctx, (int)((i + 1) * 1000 / files.n), 1000, rel);
            free(rel); free(dst);
            continue;
        }
        uint64_t dur = hk->prog ? probe_duration_us(exe, src) : 0;
        wchar_t *msg = NULL;
        int r = encode_one(exe, src, dst, rate, bitrate_kbps, norm, thumb, dur,
                           (int)i + 1, (int)files.n, hk, rel, &msg);
        if (r > 0) {
            st.ok++;
            log_fmt(hk, L"[%d/%d] OK %s (%s)", (int)i + 1, (int)files.n, rel, msg ? msg : L"");
            if (hk->prog) hk->prog(hk->prog_ctx, (int)((i + 1) * 1000 / files.n), 1000, rel);
        } else if (r < 0) {
            st.cancelled = 1;
            free(msg); free(rel); free(dst);
            break;
        } else {
            st.failed++;
            log_fmt(hk, L"[%d/%d] FAIL %s: %s", (int)i + 1, (int)files.n, rel,
                    msg ? msg : L"ffmpeg failed");
        }
        free(msg); free(rel); free(dst);
    }
    DeleteFileW(exe);
    free(exe);
    if (st.cancelled) {
        log_fmt(hk, L"Encode cancelled: %d encoded, %d failed, %d skipped",
                st.ok, st.failed, st.skipped);
    } else {
        log_fmt(hk, L"Done: %d encoded, %d failed, %d skipped",
                st.ok, st.failed, st.skipped);
    }
    if (hk->prog) hk->prog(hk->prog_ctx, st.cancelled ? -1 : 1000, st.cancelled ? -1 : 1000, NULL);
    sl_free(&files);
    free(folder_abs); free(out_root);
    return st;
}

/* ------------------------------------------------------------------ */
/* headless console mode                                               */
/* ------------------------------------------------------------------ */

static int g_stdout_broken = 0;

static void console_write(const wchar_t *s) {
    /* wide -> utf8 bytes + newline, fail-soft like the Python app */
    int need = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *mb = xmalloc(need + 2);
    if (!mb) return;
    WideCharToMultiByte(CP_UTF8, 0, s, -1, mb, need, NULL, NULL);
    size_t len = strlen(mb);
    mb[len++] = '\r'; mb[len++] = '\n'; mb[len] = 0;
    DWORD wrote = 0;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    int ok = 0;
    if (!g_stdout_broken && out && out != INVALID_HANDLE_VALUE) {
        ok = WriteFile(out, mb, (DWORD)len, &wrote, NULL) && wrote == len;
        if (!ok) g_stdout_broken = 1;
    }
    if (!ok) {
        HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
        if (err && err != INVALID_HANDLE_VALUE) {
            DWORD w2 = 0;
            WriteFile(err, mb, (DWORD)len, &w2, NULL);
        }
    }
    free(mb);
}

static void headless_log(void *ctx, const wchar_t *msg) {
    (void)ctx;
    console_write(msg);
}

static void headless_prog(void *ctx, int overall, int filep, const wchar_t *rel) {
    (void)ctx; (void)rel;
    wchar_t buf[128];
    _snwprintf(buf, 128, L"PROGRESS\t%d\t%d", overall, filep);
    console_write(buf);
}

static BOOL WINAPI ctrl_handler(DWORD type) {
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT ||
        type == CTRL_CLOSE_EVENT || type == CTRL_LOGOFF_EVENT ||
        type == CTRL_SHUTDOWN_EVENT) {
        InterlockedExchange(&g_cancel, 1);
        return TRUE;
    }
    return FALSE;
}

static int headless_main(int argc, wchar_t **argv) {
    /* GUI-subsystem binary: attach to parent console for stdout. */
    AttachConsole(ATTACH_PARENT_PROCESS);
    SetConsoleCtrlHandler(ctrl_handler, TRUE);
    const wchar_t *folder = NULL, *out_root = NULL, *rate_s = NULL;
    const wchar_t *bitrate = NULL, *over_s = NULL;
    int norm = 0, overwrite = 0, thumb = 1;
    /* argv[0] is "--mp3-encode"; tokens follow python-style layout. */
    int ntok = argc - 1;
    if (ntok == 7) {
        folder = argv[1]; out_root = argv[2]; rate_s = argv[3];
        bitrate = argv[4]; over_s = argv[5];
        norm = (wcscmp(argv[6], L"1") == 0);
        thumb = (wcscmp(argv[7], L"1") == 0);
    } else if (ntok == 6) {
        folder = argv[1]; out_root = argv[2]; rate_s = argv[3];
        bitrate = argv[4]; over_s = argv[5];
        norm = (wcscmp(argv[6], L"1") == 0);
    } else if (ntok == 5) {
        folder = argv[1]; out_root = argv[2]; rate_s = argv[3];
        bitrate = argv[4]; over_s = argv[5];
    } else if (ntok == 4) {
        folder = argv[1]; rate_s = argv[2]; bitrate = argv[3]; over_s = argv[4];
    } else {
        console_write(L"usage: --mp3-encode <folder> <outfolder> <rate> <bitrate_kbps> <overwrite:0|1> [normalize:0|1] [thumb:0|1]");
        return 2;
    }
    if (!path_is_dir(folder)) {
        wchar_t buf[1024];
        _snwprintf(buf, 1024, L"not a folder: %s", folder);
        console_write(buf);
        return 2;
    }
    wchar_t *rate_end = NULL;
    long rate = wcstol(rate_s, &rate_end, 10);
    if (!rate_end || *rate_end || rate <= 0 || rate > 192000) {
        wchar_t rbuf[256];
        _snwprintf(rbuf, 256, L"invalid sample rate: %s", rate_s);
        console_write(rbuf);
        return 2;
    }
    overwrite = (wcscmp(over_s, L"1") == 0);
    wchar_t *out_abs;
    if (out_root && out_root[0]) {
        out_abs = abs_path(out_root);
    } else {
        wchar_t *fa = abs_path(folder);
        out_abs = path_join(fa, L"GBAmp3");
        free(fa);
    }
    EncodeHooks hk = {headless_log, NULL, headless_prog, NULL};
    EncodeStats st = encode_folder(folder, out_abs, (int)rate, bitrate,
                                   overwrite, norm, thumb, &hk);
    free(out_abs);
    return st.failed ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* GUI                                                                 */
/* ------------------------------------------------------------------ */

static HWND g_hwnd = NULL;
static HWND g_ed_folder = NULL, g_ed_output = NULL;
static HWND g_cb_rate = NULL, g_cb_bitrate = NULL;
static HWND g_list = NULL, g_btn_encode = NULL, g_btn_cancel = NULL;
static HWND g_chk_norm = NULL, g_chk_over = NULL, g_chk_thumb = NULL;
static HWND g_progress = NULL, g_status = NULL, g_log = NULL;
static HFONT g_font = NULL, g_font_log = NULL;
static HBRUSH g_bg_brush = NULL, g_white_brush = NULL;
static HANDLE g_worker = NULL;
static volatile LONG g_encoding = 0;
static int g_setting_output = 0;
static int g_output_touched = 0;

static void gui_log_post(const wchar_t *msg) {
    wchar_t *copy = xstrdup(msg);
    if (copy && g_hwnd) PostMessageW(g_hwnd, WM_APP_LOG, 0, (LPARAM)copy);
    else free(copy);
}
static void gui_log_cb(void *ctx, const wchar_t *msg) { (void)ctx; gui_log_post(msg); }
static void gui_prog_cb(void *ctx, int overall, int filep, const wchar_t *rel) {
    (void)ctx;
    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_PROGRESS, (WPARAM)overall, (LPARAM)filep);
    (void)rel;
}

typedef struct {
    wchar_t *folder, *out_root;
    int rate;
    wchar_t bitrate[32];
    int overwrite, norm, thumb;
} WorkerParams;

static DWORD WINAPI encode_thread(LPVOID arg) {
    WorkerParams *p = (WorkerParams *)arg;
    EncodeHooks hk = {gui_log_cb, NULL, gui_prog_cb, NULL};
    encode_folder(p->folder, p->out_root, p->rate, p->bitrate,
                  p->overwrite, p->norm, p->thumb, &hk);
    free(p->folder); free(p->out_root); free(p);
    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_DONE, 0, 0);
    return 0;
}

static void append_log(const wchar_t *msg) {
    int len = GetWindowTextLengthW(g_log);
    if (len > 1024 * 1024) { SetWindowTextW(g_log, L""); len = 0; }
    SendMessageW(g_log, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)msg);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
    SendMessageW(g_log, EM_SCROLLCARET, 0, 0);
}

static void refresh_list(void) {
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    wchar_t folder[32768];
    GetWindowTextW(g_ed_folder, folder, 32768);
    /* trim */
    size_t fl = wcslen(folder);
    while (fl && (folder[fl - 1] == L' ' || folder[fl - 1] == L'\t')) folder[--fl] = 0;
    if (!folder[0] || !path_is_dir(folder)) return;
    wchar_t outb[32768];
    GetWindowTextW(g_ed_output, outb, 32768);
    wchar_t *fa = abs_path(folder);
    wchar_t *oa = outb[0] ? abs_path(outb) : NULL;
    StrList files = find_mp3s(fa, oa, NULL, NULL);
    for (size_t i = 0; i < files.n; i++) {
        wchar_t *rel = rel_of(fa, files.v[i]);
        SendMessageW(g_list, LB_ADDSTRING, 0, (LPARAM)rel);
        free(rel);
    }
    sl_free(&files);
    free(fa); free(oa);
}

static void set_folder_ui(const wchar_t *folder) {
    SetWindowTextW(g_ed_folder, folder);
    if (folder[0] && !g_output_touched) {
        wchar_t *fa = abs_path(folder);
        wchar_t *out = path_join(fa, L"GBAmp3");
        g_setting_output = 1;
        SetWindowTextW(g_ed_output, out);
        g_setting_output = 0;
        free(fa); free(out);
    }
    refresh_list();
}

static wchar_t *browse_folder(const wchar_t *title) {
    BROWSEINFOW bi = {0};
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return NULL;
    wchar_t path[32768];
    wchar_t *ret = NULL;
    if (SHGetPathFromIDListW(pidl, path)) ret = xstrdup(path);
    CoTaskMemFree(pidl);
    return ret;
}


static void start_encode_ui(void) {
    if (g_encoding) return;
    wchar_t folder[32768], outb[32768];
    GetWindowTextW(g_ed_folder, folder, 32768);
    size_t fl = wcslen(folder);
    while (fl && (folder[fl - 1] == L' ' || folder[fl - 1] == L'\t')) folder[--fl] = 0;
    if (!folder[0] || !path_is_dir(folder)) {
        MessageBoxW(g_hwnd, L"Choose a music folder first.", APP_TITLE_W, MB_OK | MB_ICONWARNING);
        return;
    }
    wchar_t *fa = abs_path(folder);
    GetWindowTextW(g_ed_output, outb, 32768);
    wchar_t *oa;
    if (outb[0]) oa = abs_path(outb);
    else oa = path_join(fa, L"GBAmp3");
    if (path_equal_ci(oa, fa)) {
        MessageBoxW(g_hwnd, L"Output folder must differ from the music folder.", APP_TITLE_W, MB_OK | MB_ICONWARNING);
        free(fa); free(oa);
        return;
    }
    if (!mkdirs(oa)) {
        MessageBoxW(g_hwnd, L"Cannot create output folder.", APP_TITLE_W, MB_OK | MB_ICONERROR);
        free(fa); free(oa);
        return;
    }
    int rate_sel = (int)SendMessageW(g_cb_rate, CB_GETCURSEL, 0, 0);
    if (rate_sel < 0 || rate_sel >= RATE_COUNT) rate_sel = 0;
    int rate = RATE_VALUES[rate_sel];
    int bits_sel = (int)SendMessageW(g_cb_bitrate, CB_GETCURSEL, 0, 0);
    if (bits_sel < 0 || bits_sel >= BITRATE_COUNT) bits_sel = 0;
    const wchar_t *bits = BITRATE_VALUES[bits_sel];
    WorkerParams *p = xmalloc(sizeof(*p));
    p->folder = fa;
    p->out_root = oa;
    p->rate = rate;
    wcscpy(p->bitrate, bits ? bits : L"64k");
    p->overwrite = (int)SendMessageW(g_chk_over, BM_GETCHECK, 0, 0) == BST_CHECKED;
    p->norm = (int)SendMessageW(g_chk_norm, BM_GETCHECK, 0, 0) == BST_CHECKED;
    p->thumb = (int)SendMessageW(g_chk_thumb, BM_GETCHECK, 0, 0) == BST_CHECKED;
    InterlockedExchange(&g_cancel, 0);
    g_encoding = 1;
    EnableWindow(g_btn_encode, FALSE);
    EnableWindow(g_btn_cancel, TRUE);
    SendMessageW(g_progress, PBM_SETPOS, 0, 0);
    SetWindowTextW(g_status, L"Encoding...");
    g_worker = CreateThread(NULL, 0, encode_thread, p, 0, NULL);
    if (!g_worker) {
        free(p->folder); free(p->out_root); free(p);
        g_encoding = 0;
        EnableWindow(g_btn_encode, TRUE);
        EnableWindow(g_btn_cancel, FALSE);
        MessageBoxW(g_hwnd, L"Cannot start the encoder thread.", APP_TITLE_W, MB_OK | MB_ICONERROR);
    }
}

static void cancel_encode_ui(void) {
    if (!g_encoding) return;
    InterlockedExchange(&g_cancel, 1);
    EnableWindow(g_btn_cancel, FALSE);
    SetWindowTextW(g_status, L"Cancelling...");
}

static HWND make_ctl_ex(DWORD exstyle, const wchar_t *cls, const wchar_t *text,
                        DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(exstyle, cls, text, style, x, y, w, h, g_hwnd,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (c && g_font) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}
static HWND make_ctl(const wchar_t *cls, const wchar_t *text, DWORD style,
                     int x, int y, int w, int h, int id) {
    return make_ctl_ex(0, cls, text, style, x, y, w, h, id);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkColor(dc, RGB(255, 255, 255));
        return (LRESULT)(g_bg_brush ? g_bg_brush : (HBRUSH)(COLOR_BTNFACE + 1));
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkColor(dc, RGB(255, 255, 255));
        return (LRESULT)(g_white_brush ? g_white_brush : (HBRUSH)(COLOR_WINDOW + 1));
    }
    case WM_CREATE: {
        g_hwnd = hwnd;
        if (!g_bg_brush) g_bg_brush = CreateSolidBrush(RGB(255, 255, 255));
        if (!g_white_brush) g_white_brush = CreateSolidBrush(RGB(255, 255, 255));
        g_font = CreateFontW(-20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_font_log = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
        int x = 12;
        /* music folder row (CLIENTEDGE: themed WS_BORDER top edge can
         * vanish on real Windows; the classic sunken edge always draws) */
        HWND l1 = make_ctl(L"STATIC", L"Music folder:", WS_CHILD | WS_VISIBLE, x, 18, 126, 28, 0);
        g_ed_folder = make_ctl_ex(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, x + 130, 12, 602, 34, ID_EDIT_FOLDER);
        make_ctl(L"BUTTON", L"Browse...", WS_CHILD | WS_VISIBLE, x + 752, 13, 110, 32, ID_BROWSE_FOLDER);
        (void)l1;
        make_ctl(L"STATIC", L"Output folder:", WS_CHILD | WS_VISIBLE, x, 56, 126, 28, 0);
        g_ed_output = make_ctl_ex(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, x + 130, 50, 602, 34, ID_EDIT_OUTPUT);
        make_ctl(L"BUTTON", L"Browse...", WS_CHILD | WS_VISIBLE, x + 752, 51, 110, 32, ID_BROWSE_OUTPUT);
        /* options row */
        make_ctl(L"STATIC", L"Sample rate:", WS_CHILD | WS_VISIBLE, x, 92, 126, 28, 0);
        g_cb_rate = make_ctl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, x + 130, 88, 388, 200, ID_COMBO_RATE);
        for (int i = 0; i < RATE_COUNT; i++)
            SendMessageW(g_cb_rate, CB_ADDSTRING, 0, (LPARAM)RATE_LABELS[i]);
        SendMessageW(g_cb_rate, CB_SETCURSEL, 0, 0);
        SendMessageW(g_cb_rate, CB_SETDROPPEDWIDTH, 440, 0);
        make_ctl(L"STATIC", L"Bitrate:", WS_CHILD | WS_VISIBLE, x + 538, 92, 64, 28, 0);
        g_cb_bitrate = make_ctl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, x + 612, 88, 250, 160, ID_COMBO_BITRATE);
        for (int i = 0; i < BITRATE_COUNT; i++)
            SendMessageW(g_cb_bitrate, CB_ADDSTRING, 0, (LPARAM)BITRATE_LABELS[i]);
        SendMessageW(g_cb_bitrate, CB_SETCURSEL, 0, 0);
        SendMessageW(g_cb_bitrate, CB_SETDROPPEDWIDTH, 270, 0);
        /* file list */
        g_list = make_ctl(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL, x, 124, 936, 168, ID_FILE_LIST);
        /* buttons + checks */
        g_btn_encode = make_ctl(L"BUTTON", L"Encode", WS_CHILD | WS_VISIBLE, x, 304, 170, 34, ID_ENCODE);
        g_btn_cancel = make_ctl(L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_DISABLED, x + 182, 304, 130, 34, ID_CANCEL);
        g_chk_norm = make_ctl(L"BUTTON", L"Normalize loudness", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x + 336, 308, 210, 28, ID_CHECK_NORM);
        g_chk_over = make_ctl(L"BUTTON", L"Overwrite existing", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x + 566, 308, 220, 28, ID_CHECK_OVER);
        g_chk_thumb = make_ctl(L"BUTTON", L"GBAmp3 thumbnail (small BMP cover)", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, x, 338, 560, 28, ID_CHECK_THUMB);
        SendMessageW(g_chk_thumb, BM_SETCHECK, BST_CHECKED, 0);
        /* status + progress (generous gaps: the 20px font's line height
         * exceeds a 22px static on real Windows, spilling onto the
         * progress bar below if given no room) */
        g_status = make_ctl(L"STATIC", L"Ready", WS_CHILD | WS_VISIBLE, x, 380, 936, 28, ID_STATUS);
        g_progress = CreateWindowExW(WS_EX_CLIENTEDGE, PROGRESS_CLASSW, NULL,
            WS_CHILD | WS_VISIBLE, x, 416, 936, 18, hwnd, (HMENU)(INT_PTR)ID_PROGRESS, GetModuleHandleW(NULL), NULL);
        SendMessageW(g_progress, PBM_SETRANGE, 0, MAKELPARAM(0, 1000));
        SendMessageW(g_progress, PBM_SETPOS, 0, 0);
        /* log */
        g_log = make_ctl(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
                         ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY, x, 442, 936, 240, ID_LOG);
        if (g_font_log)
            SendMessageW(g_log, WM_SETFONT, (WPARAM)g_font_log, TRUE);
        /* The EDIT default text limit (~32K chars) silently truncates
         * appends mid-line on long batches (owner report: log froze at
         * "[401/1617] OK Green Day\In" while encoding completed).
         * Raise it well above the clear threshold in append_log. */
        SendMessageW(g_log, EM_SETLIMITTEXT, 16 * 1024 * 1024, 0);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id == ID_BROWSE_FOLDER && code == BN_CLICKED) {
            wchar_t *f = browse_folder(L"Choose music folder");
            if (f) { set_folder_ui(f); free(f); }
        } else if (id == ID_BROWSE_OUTPUT && code == BN_CLICKED) {
            wchar_t *f = browse_folder(L"Choose output folder (created if needed)");
            if (f) {
                g_output_touched = 1;
                SetWindowTextW(g_ed_output, f);
                free(f);
                refresh_list();
            }
        } else if (id == ID_ENCODE && code == BN_CLICKED) {
            start_encode_ui();
        } else if (id == ID_CANCEL && code == BN_CLICKED) {
            cancel_encode_ui();
        } else if (id == ID_EDIT_OUTPUT && code == EN_CHANGE) {
            if (!g_setting_output) g_output_touched = 1;
        } else if (id == ID_EDIT_FOLDER && code == EN_KILLFOCUS) {
            wchar_t buf[32768];
            GetWindowTextW(g_ed_folder, buf, 32768);
            if (buf[0] && path_is_dir(buf)) set_folder_ui(buf);
        } else if (id == ID_EDIT_OUTPUT && code == EN_KILLFOCUS) {
            refresh_list();
        }
        return 0;
    }
    case WM_APP_LOG: {
        append_log((const wchar_t *)lp);
        free((void *)lp);
        return 0;
    }
    case WM_APP_PROGRESS: {
        int overall = (int)wp;
        if (overall >= 0) {
            SendMessageW(g_progress, PBM_SETPOS, (WPARAM)overall, 0);
            wchar_t buf[128];
            _snwprintf(buf, 128, L"Encoding... %d%%", overall / 10);
            SetWindowTextW(g_status, buf);
        }
        return 0;
    }
    case WM_APP_DONE: {
        g_encoding = 0;
        if (g_worker) { CloseHandle(g_worker); g_worker = NULL; }
        EnableWindow(g_btn_encode, TRUE);
        EnableWindow(g_btn_cancel, FALSE);
        if (g_cancel) {
            SetWindowTextW(g_status, L"Cancelled");
        } else {
            SendMessageW(g_progress, PBM_SETPOS, 1000, 0);
            SetWindowTextW(g_status, L"Done");
        }
        refresh_list();
        return 0;
    }
    case WM_CLOSE: {
        if (g_encoding) {
            cancel_encode_ui();
            if (g_worker) WaitForSingleObject(g_worker, INFINITE);
        }
        DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

#define CLIENT_W 960
#define CLIENT_H 694

static HWND create_main_window(void) {
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"GBAmp3ReencoderWnd";
    wc.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APPICON));
    wc.hIconSm = wc.hIcon;
    if (!g_bg_brush) g_bg_brush = CreateSolidBrush(RGB(255, 255, 255));
    wc.hbrBackground = g_bg_brush;
    RegisterClassExW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, CLIENT_W, CLIENT_H};
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int x = (sw - ww) / 2, y = (sh - wh) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE_W, style,
                                x, y, ww, wh, NULL, NULL, wc.hInstance, NULL);
    return hwnd;
}

static int gui_main(wchar_t **argv, int argc) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    HWND hwnd = create_main_window();
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    for (int i = 1; i < argc; i++) {
        DWORD a = GetFileAttributesW(argv[i]);
        if (a == INVALID_FILE_ATTRIBUTES) continue;
        if (a & FILE_ATTRIBUTE_DIRECTORY) {
            set_folder_ui(argv[i]);
        } else {
            wchar_t *copy = xstrdup(argv[i]);
            wchar_t *slash = wcsrchr(copy, L'\\');
            if (slash) { *slash = 0; set_folder_ui(copy); }
            free(copy);
        }
    }
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return 0;
}

/* ------------------------------------------------------------------ */
/* self-test mode (Wine harness)                                       */
/* ------------------------------------------------------------------ */

static void pump_messages(DWORD ms) {
    DWORD end = GetTickCount() + ms;
    for (;;) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) return;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (GetTickCount() >= end) return;
        Sleep(10);
    }
}

static int save_window_bmp(HWND hwnd, const wchar_t *path) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP bmp = CreateCompatibleBitmap(mem, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    Sleep(250);
    POINT org = {0, 0};
    ClientToScreen(hwnd, &org);
    HDC scr2 = GetDC(NULL);
    BOOL printed = scr2 && BitBlt(mem, 0, 0, w, h, scr2, org.x, org.y, SRCCOPY);
    if (scr2) ReleaseDC(NULL, scr2);
    int ok = 0;
    if (printed) {
        BITMAPINFOHEADER bih = {0};
        bih.biSize = sizeof(bih);
        bih.biWidth = w;
        bih.biHeight = -h;
        bih.biPlanes = 1;
        bih.biBitCount = 32;
        bih.biCompression = BI_RGB;
        DWORD imgbytes = (DWORD)w * h * 4;
        unsigned char *bits = xmalloc(imgbytes);
        HDC scr = GetDC(hwnd);
        if (bits && GetDIBits(scr, bmp, 0, h, bits, (BITMAPINFO *)&bih, DIB_RGB_COLORS)) {
            BITMAPFILEHEADER bfh = {0};
            bfh.bfType = 0x4D42;
            bfh.bfSize = sizeof(bfh) + sizeof(bih) + imgbytes;
            bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
            HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
            if (f != INVALID_HANDLE_VALUE) {
                DWORD wr;
                WriteFile(f, &bfh, sizeof(bfh), &wr, NULL);
                WriteFile(f, &bih, sizeof(bih), &wr, NULL);
                WriteFile(f, bits, imgbytes, &wr, NULL);
                CloseHandle(f);
                ok = 1;
            }
        }
        if (scr) ReleaseDC(hwnd, scr);
        free(bits);
    }
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    return ok;
}

static int count_tmp_residue(const wchar_t *dir) {
    /* count *.tmp.mp3 anywhere under dir (recursive, simple) */
    int count = 0;
    WStr pat; wstr_init(&pat);
    wstr_cat(&pat, dir);
    size_t dl = wcslen(dir);
    if (dl && dir[dl - 1] != L'\\') wstr_cat(&pat, L"\\");
    wstr_cat(&pat, L"*");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.buf, &fd);
    wstr_free(&pat);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        wchar_t *full = path_join(dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            count += count_tmp_residue(full);
        } else if (ends_with_ci(fd.cFileName, L".tmp")) {
            count++;
        }
        free(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return count;
}

static int text_extent(HDC dc, HFONT font, const wchar_t *s) {
    HFONT of = (HFONT)SelectObject(dc, font);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(dc, s, (int)wcslen(s), &sz);
    SelectObject(dc, of);
    return sz.cx;
}

typedef struct { volatile LONG clicked; } DismissCtx;
static DWORD WINAPI dismiss_thread(LPVOID arg) {
    DismissCtx *d = (DismissCtx *)arg;
    for (int i = 0; i < 80 && !d->clicked; i++) {
        HWND dlg = FindWindowW(L"#32770", APP_TITLE_W);
        if (dlg && IsWindowVisible(dlg)) {
            HWND btn = GetDlgItem(dlg, IDOK);
            if (btn && IsWindowEnabled(btn)) {
                PostMessageW(dlg, WM_COMMAND, IDOK, (LPARAM)btn);
                InterlockedExchange(&d->clicked, 1);
                return 0;
            }
        }
        Sleep(100);
    }
    return 0;
}

static int selftest_main(const wchar_t *result_path, const wchar_t *folder,
                         int mode, const wchar_t *shot_path) {
    FILE *rf = _wfopen(result_path, L"w");
    int fails = 0;
    #define CHECK(cond, ...) do { \
        if (cond) { if (rf) { fwprintf(rf, L"PASS " __VA_ARGS__); fwprintf(rf, L"\n"); fflush(rf); } } \
        else { fails++; if (rf) { fwprintf(rf, L"FAIL " __VA_ARGS__); fwprintf(rf, L"\n"); fflush(rf); } } \
    } while (0)
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    { COLORREF face = RGB(255, 255, 255); SetSysColors(1, (int[]){COLOR_BTNFACE}, &face); }
    HWND hwnd = create_main_window();
    if (!hwnd) {
        CHECK(0, L"window-created");
        if (rf) fclose(rf);
        return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    pump_messages(700);
    /* layout checks */
    RECT wr, cr;
    GetWindowRect(hwnd, &wr);
    GetClientRect(hwnd, &cr);
    int scr_w = GetSystemMetrics(SM_CXSCREEN), scr_h = GetSystemMetrics(SM_CYSCREEN);
    CHECK((wr.right - wr.left) <= scr_w && (wr.bottom - wr.top) <= scr_h,
          L"window-fits-screen %dx%d in %dx%d", wr.right - wr.left, wr.bottom - wr.top, scr_w, scr_h);
    int inside = 1;
    for (HWND c = GetWindow(hwnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        RECT r;
        GetWindowRect(c, &r);
        /* convert to client coords */
        POINT pt = {r.left, r.top};
        ScreenToClient(hwnd, &pt);
        int cw = r.right - r.left, ch = r.bottom - r.top;
        if (pt.x < -2 || pt.y < -2 || pt.x + cw > cr.right + 2 || pt.y + ch > cr.bottom + 2)
            inside = 0;
    }
    CHECK(inside, L"all-controls-inside-client");
    HDC dc = GetDC(hwnd);
    int rate_dw = (int)SendMessageW(g_cb_rate, CB_GETDROPPEDWIDTH, 0, 0);
    int need = text_extent(dc, g_font, RATE_LABELS[0]);
    CHECK(rate_dw >= need + 8, L"rate-dropdown-width %d >= text %d", rate_dw, need);
    int bit_dw = (int)SendMessageW(g_cb_bitrate, CB_GETDROPPEDWIDTH, 0, 0);
    need = text_extent(dc, g_font, BITRATE_LABELS[3]);
    CHECK(bit_dw >= need + 8, L"bitrate-dropdown-width %d >= text %d", bit_dw, need);
    RECT br;
    GetWindowRect(g_btn_encode, &br);
    need = text_extent(dc, g_font, L"Encode");
    CHECK((br.right - br.left) >= need + 16, L"encode-button-width %d >= text %d", br.right - br.left, need);
    GetWindowRect(g_btn_cancel, &br);
    need = text_extent(dc, g_font, L"Cancel");
    CHECK((br.right - br.left) >= need + 16, L"cancel-button-width %d >= text %d", br.right - br.left, need);
    /* checkboxes text fit */
    need = text_extent(dc, g_font, L"Normalize loudness");
    GetWindowRect(g_chk_norm, &br);
    CHECK((br.right - br.left) >= need + 24, L"norm-checkbox-width %d >= text %d", br.right - br.left, need);
    need = text_extent(dc, g_font, L"Overwrite existing");
    GetWindowRect(g_chk_over, &br);
    CHECK((br.right - br.left) >= need + 24, L"overwrite-checkbox-width %d >= text %d", br.right - br.left, need);
    need = text_extent(dc, g_font, L"GBAmp3 thumbnail (small BMP cover)");
    GetWindowRect(g_chk_thumb, &br);
    CHECK((br.right - br.left) >= need + 24, L"thumb-checkbox-width %d >= text %d", br.right - br.left, need);
    {
        LRESULT lim = SendMessageW(g_log, EM_GETLIMITTEXT, 0, 0);
        CHECK(lim >= 4 * 1024 * 1024, L"log-text-limit %d >= 4M chars", (int)lim);
    }
    /* closed combo must show the full selected label (width minus arrow) */
    GetWindowRect(g_cb_rate, &br);
    need = text_extent(dc, g_font, RATE_LABELS[0]);
    CHECK((br.right - br.left) - 24 >= need, L"rate-closed-text-fits avail=%d text=%d", (br.right - br.left) - 24, need);
    GetWindowRect(g_cb_bitrate, &br);
    need = text_extent(dc, g_font, BITRATE_LABELS[0]);
    CHECK((br.right - br.left) - 24 >= need, L"bitrate-closed-text-fits avail=%d text=%d", (br.right - br.left) - 24, need);
    ReleaseDC(hwnd, dc);
    if (shot_path) {
        pump_messages(300);
        int sok = save_window_bmp(hwnd, shot_path);
        CHECK(sok, L"screenshot-saved");
    }
    /* --- minimize / restore rendering --- */
    ShowWindow(hwnd, SW_MINIMIZE);
    pump_messages(400);
    ShowWindow(hwnd, SW_RESTORE);
    pump_messages(400);
    CHECK(!IsIconic(hwnd), L"window-restores-from-minimize");

    /* --- invalid folder: modal warning, no encode --- */
    {
        SetWindowTextW(g_ed_folder, L"Z:\\definitely\\not\\a\\folder");
        DismissCtx dc = {0};
        HANDLE th = CreateThread(NULL, 0, dismiss_thread, &dc, 0, NULL);
        SendMessageW(g_btn_encode, BM_CLICK, 0, 0);
        pump_messages(400);
        if (th) { WaitForSingleObject(th, 3000); CloseHandle(th); }
        CHECK(dc.clicked, L"invalid-folder-warned");
        CHECK(!g_encoding, L"invalid-folder-no-encode");
    }

    /* --- output == music folder: modal warning, no encode --- */
    set_folder_ui(folder);
    {
        wchar_t *fa = abs_path(folder);
        SetWindowTextW(g_ed_output, fa);
        free(fa);
        DismissCtx dc = {0};
        HANDLE th = CreateThread(NULL, 0, dismiss_thread, &dc, 0, NULL);
        SendMessageW(g_btn_encode, BM_CLICK, 0, 0);
        pump_messages(400);
        if (th) { WaitForSingleObject(th, 3000); CloseHandle(th); }
        CHECK(dc.clicked, L"output-eq-folder-warned");
        CHECK(!g_encoding, L"output-eq-folder-no-encode");
        g_output_touched = 0;
        set_folder_ui(folder);
    }

    /* --- hand-edited output folder survives folder changes --- */
    {
        wchar_t *fa = abs_path(folder);
        wchar_t *custom = path_join(fa, L"customOut");
        g_output_touched = 1;
        SetWindowTextW(g_ed_output, custom);
        set_folder_ui(folder);
        wchar_t now[32768];
        GetWindowTextW(g_ed_output, now, 32768);
        CHECK(path_equal_ci(now, custom), L"output-handedit-preserved");
        free(fa); free(custom);
        g_output_touched = 0;
        set_folder_ui(folder);
    }

    /* --- selections: 22050 Hz / 96k / loudnorm for the encode below --- */
    SendMessageW(g_cb_rate, CB_SETCURSEL, 1, 0);
    SendMessageW(g_cb_bitrate, CB_SETCURSEL, 2, 0);
    SendMessageW(g_chk_norm, BM_SETCHECK, BST_CHECKED, 0);

    /* set folder + refresh */
    set_folder_ui(folder);
    pump_messages(300);
    int nlist = (int)SendMessageW(g_list, LB_GETCOUNT, 0, 0);
    CHECK(nlist > 0, L"file-list-populated count=%d", nlist);
    /* start encode via real button click */
    SendMessageW(g_btn_encode, BM_CLICK, 0, 0);
    pump_messages(200);
    CHECK(g_encoding, L"encoding-started");
    if (mode == 2) {
        /* close window mid-encode: WM_CLOSE must cancel + wait + destroy */
        wchar_t outb[32768];
        GetWindowTextW(g_ed_output, outb, 32768);
        wchar_t *oa = abs_path(outb);
        pump_messages(2500);
        SendMessageW(hwnd, WM_CLOSE, 0, 0); /* real close path: handler cancels + waits + destroys */
        pump_messages(500);
        int residue = count_tmp_residue(oa);
        CHECK(residue == 0, L"close-no-tmp-residue count=%d", residue);
        wchar_t *staged = path_join(oa, L".gbamp3-ffmpeg.exe");
        CHECK(GetFileAttributesW(staged) == INVALID_FILE_ATTRIBUTES,
              L"close-staged-ffmpeg-removed");
        free(staged); free(oa);
    } else if (mode == 1) {
        pump_messages(2500);
        SendMessageW(g_btn_cancel, BM_CLICK, 0, 0);
        DWORD end = GetTickCount() + 30000;
        while (g_encoding && GetTickCount() < end) pump_messages(100);
        pump_messages(300);
        CHECK(!g_encoding, L"cancel-finished");
        wchar_t outb[32768];
        GetWindowTextW(g_ed_output, outb, 32768);
        wchar_t *oa = abs_path(outb);
        int residue = count_tmp_residue(oa);
        CHECK(residue == 0, L"cancel-no-tmp-residue count=%d", residue);
        wchar_t *staged = path_join(oa, L".gbamp3-ffmpeg.exe");
        CHECK(GetFileAttributesW(staged) == INVALID_FILE_ATTRIBUTES,
              L"cancel-staged-ffmpeg-removed");
        free(staged); free(oa);
    } else {
        DWORD end = GetTickCount() + 240000;
        while (g_encoding && GetTickCount() < end) pump_messages(100);
        pump_messages(300);
        CHECK(!g_encoding, L"encode-finished");
        wchar_t outb[32768];
        GetWindowTextW(g_ed_output, outb, 32768);
        wchar_t *oa = abs_path(outb);
        StrList outs = find_mp3s(oa, NULL, NULL, NULL);
        /* outputs exclude nothing; count total mp3s created (incl. preexisting none) */
        CHECK(outs.n > 0, L"outputs-created count=%d", (int)outs.n);
        sl_free(&outs);
        int residue = count_tmp_residue(oa);
        CHECK(residue == 0, L"no-tmp-residue count=%d", residue);
        wchar_t *staged = path_join(oa, L".gbamp3-ffmpeg.exe");
        CHECK(GetFileAttributesW(staged) == INVALID_FILE_ATTRIBUTES,
              L"staged-ffmpeg-removed");
        free(staged); free(oa);
    }
    if (mode != 2) {
        int llen = GetWindowTextLengthW(g_log);
        wchar_t *lbuf = xmalloc(((size_t)llen + 1) * sizeof(wchar_t));
        if (lbuf) {
            GetWindowTextW(g_log, lbuf, llen + 1);
            CHECK(wcsstr(lbuf, L"22050 Hz") != NULL, L"log-shows-rate-selection");
            CHECK(wcsstr(lbuf, L"loudnorm") != NULL, L"log-shows-loudnorm-selection");
            free(lbuf);
        }
        DestroyWindow(hwnd);
    }
    pump_messages(300);
    if (g_worker) { CloseHandle(g_worker); g_worker = NULL; }
    /* drain any leaked log allocations best-effort (queue empties via WM_APP_LOG) */
    pump_messages(200);
    if (rf) fclose(rf);
    CoUninitialize();
    return fails ? 1 : 0;
    #undef CHECK
}

/* ------------------------------------------------------------------ */

/* Per-monitor DPI awareness without an application manifest (avoids
 * SxS manifest-validation failures on real Windows; Wine accepts
 * anything, so a bad manifest previously shipped silently). */
static void set_dpi_awareness(void) {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        typedef BOOL (WINAPI *PFN)(HANDLE);
        PFN f = (PFN)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (f && f((HANDLE)(INT_PTR)-4)) return; /* PER_MONITOR_AWARE_V2 */
        typedef BOOL (WINAPI *PFN2)(void);
        PFN2 f2 = (PFN2)GetProcAddress(u32, "SetProcessDPIAware");
        if (f2) f2();
    }
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE hprev, LPWSTR cmdline, int show) {
    (void)hinst; (void)hprev; (void)show;
    set_dpi_awareness();
    int argc = 0;
    (void)cmdline;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) { wchar_t *empty[] = {(wchar_t *)L""}; argv = empty; argc = 1; }
    /* argv[0] is the exe path as typed by the shell; normalize by
       prepending a dummy so indices below match python-style argv. */
    if (argv && argc >= 1 && !wcscmp(argv[0], L"--mp3-encode")) {
        /* invoked as: exe --mp3-encode ... (argv0 is exe, argv1 flag) */
    }
    if (argv && argc >= 2 && wcscmp(argv[1], L"--mp3-encode") == 0) {
        /* build python-style argv: [0]=--mp3-encode, then tokens */
        int hargc = argc - 1;
        wchar_t **hargv = xmalloc(hargc * sizeof(wchar_t *));
        hargv[0] = argv[1];
        for (int i = 2; i < argc; i++) hargv[i - 1] = argv[i];
        int rc = headless_main(hargc, hargv);
        free(hargv);
        return rc;
    }
    if (argv && argc >= 4 && wcscmp(argv[1], L"--selftest") == 0) {
        const wchar_t *result = argv[2];
        const wchar_t *folder = argv[3];
        int mode = 0;
        const wchar_t *shot = NULL;
        for (int i = 4; i < argc; i++) {
            if (!wcscmp(argv[i], L"cancel")) mode = 1;
            else if (!wcscmp(argv[i], L"close")) mode = 2;
            else shot = argv[i];
        }
        return selftest_main(result, folder, mode, shot);
    }
    /* GUI mode: shift argv so gui_main sees [exe, paths...] */
    {
        wchar_t **gargv = xmalloc((argc + 1) * sizeof(wchar_t *));
        wchar_t dummy[] = L"GBAmp3 Re-encoder.exe";
        gargv[0] = dummy;
        for (int i = 1; i < argc; i++) gargv[i] = argv[i];
        /* argv[0] from CommandLineToArgvW is the program name; when
           argc>=1 it is the exe path and real args start at 1. */
        int rc = gui_main(gargv, argc);
        free(gargv);
        return rc;
    }
}
