/* agvcore.c: AGV encoder pipeline (see agvcore.h).
 *
 * Port of gbavid/converter/agv_batch_encode.py v4.9f (upstream argie,
 * CC0, plus the local --vertical addition). FFmpeg is driven as a
 * child process with the same arguments as the Python original;
 * DSP/frame/text kernels live in agvkern.c/agvtext.c.
 */
#include "agvcore.h"
#include "agvkern.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wctype.h>
#include <process.h>

/* ---------------- small helpers ---------------- */

typedef struct { wchar_t *buf; size_t len, cap; } WStr;

static void wstr_init(WStr *w) { w->buf = NULL; w->len = 0; w->cap = 0; }
static void wstr_catn(WStr *w, const wchar_t *s, size_t n)
{
    if (w->len + n + 1 > w->cap) {
        size_t nc = w->cap ? w->cap : 128;
        while (nc < w->len + n + 1) nc *= 2;
        w->buf = (wchar_t *)realloc(w->buf, nc * sizeof(wchar_t));
        w->cap = nc;
    }
    memcpy(w->buf + w->len, s, n * sizeof(wchar_t));
    w->len += n;
    w->buf[w->len] = 0;
}
static void wstr_cat(WStr *w, const wchar_t *s) { wstr_catn(w, s, wcslen(s)); }

/* Command-line quoting identical to the GBAmp3 re-encoder. */
static void wstr_arg(WStr *w, const wchar_t *s)
{
    size_t n = wcslen(s), i, bs = 0;
    int need = (n == 0);
    for (i = 0; i < n; i++)
        if (s[i] == L' ' || s[i] == L'\t' || s[i] == L'"') need = 1;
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

/* growable byte buffer (for captured ffmpeg text building) */
typedef struct { char *buf; size_t len, cap; } CB;
static void cb_putn(CB *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap : 256;
        while (nc < b->len + n + 1) nc *= 2;
        b->buf = (char *)realloc(b->buf, nc);
        b->cap = nc;
    }
    memcpy(b->buf + b->len, s, n);
    b->len += n;
    b->buf[b->len] = 0;
}
static void cb_puts(CB *b, const char *s) { cb_putn(b, s, strlen(s)); }
static void cb_putc(CB *b, char c) { cb_putn(b, &c, 1); }
static char *cb_done(CB *b)
{
    if (!b->buf) { b->buf = (char *)malloc(1); b->buf[0] = 0; }
    return b->buf;
}

static wchar_t *xwdup(const wchar_t *s)
{
    size_t n = wcslen(s) + 1;
    wchar_t *r = (wchar_t *)malloc(n * sizeof(wchar_t));
    memcpy(r, s, n * sizeof(wchar_t));
    return r;
}

static wchar_t *xwdup_lower(const wchar_t *s)
{
    wchar_t *r = xwdup(s);
    size_t i;
    for (i = 0; r[i]; i++) r[i] = (wchar_t)towlower(r[i]);
    return r;
}

static int agv_cancelled(const AgvHooks *hk)
{
    return hk && hk->cancel_flag && *hk->cancel_flag;
}

static void agv_logf(const AgvHooks *hk, const wchar_t *fmt, ...)
{
    wchar_t buf[8192];
    va_list ap;
    if (!hk || !hk->log_fn) return;
    va_start(ap, fmt);
    _vsnwprintf(buf, 8192, fmt, ap);
    va_end(ap);
    buf[8191] = 0;
    hk->log_fn(hk->log_ctx, buf);
}

/* "21024" -> "21,024" (Python f"{n:,}", non-negative ints only) */
static void fmt_commas(long long v, wchar_t *out, size_t outsz)
{
    wchar_t digs[32];
    int nd = 0, i;
    unsigned long long u;
    size_t o = 0;
    if (!out || outsz < 2) { if (out && outsz) out[0] = 0; return; }
    if (v < 0) { out[o++] = L'-'; u = (unsigned long long)(-(v + 1)) + 1; }
    else u = (unsigned long long)v;
    if (u == 0) digs[nd++] = L'0';
    while (u) { digs[nd++] = (wchar_t)(L'0' + (u % 10)); u /= 10; }
    for (i = nd - 1; i >= 0; i--) {
        if (i != nd - 1 && ((i + 1) % 3) == 0 && o + 1 < outsz)
            out[o++] = L',';
        if (o + 1 < outsz) out[o++] = digs[i];
    }
    out[o] = 0;
}

static int file_exists_w(const wchar_t *p)
{
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int64_t file_size_w(const wchar_t *p)
{
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER sz;
    int64_t r = -1;
    if (h != INVALID_HANDLE_VALUE) {
        if (GetFileSizeEx(h, &sz)) r = (int64_t)sz.QuadPart;
        CloseHandle(h);
    }
    return r;
}

/* mkdir -p for wide paths (UNC aware, like the GBAmp3 re-encoder). */
static int mkdirs_w(const wchar_t *path)
{
    wchar_t *tmp;
    size_t len, i;
    int has_drive_hint;
    if (!path || !*path) return 0;
    tmp = xwdup(path);
    len = wcslen(tmp);
    while (len > 1 && (tmp[len - 1] == L'\\' || tmp[len - 1] == L'/')) tmp[--len] = 0;
    has_drive_hint = (len >= 2 && tmp[1] == L':');
    for (i = 1; i <= len; i++) {
        if (tmp[i] == L'\\' || tmp[i] == L'/' || tmp[i] == 0) {
            wchar_t save = tmp[i];
            tmp[i] = 0;
            if (!(has_drive_hint && i == 2 && tmp[0] && !tmp[1]))
                CreateDirectoryW(tmp, NULL);
            tmp[i] = save;
        }
    }
    free(tmp);
    return 1;
}

static const wchar_t *base_name_w(const wchar_t *p)
{
    const wchar_t *s = wcsrchr(p, L'\\');
    const wchar_t *s2 = wcsrchr(p, L'/');
    if (s2 && (!s || s2 > s)) s = s2;
    return s ? s + 1 : p;
}

static wchar_t *wcsdup_range(const wchar_t *s, size_t n)
{
    wchar_t *r = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
    memcpy(r, s, n * sizeof(wchar_t));
    r[n] = 0;
    return r;
}

/* ---------------- process spawning ---------------- */

typedef struct {
    HANDLE hproc;
    int exit_code;      /* -1 until finished */
    int spawned;
} ProcRes;

/* Spawn with merged stdout+stderr pipe; reads all output into a
 * malloc'd byte buffer (NUL-terminated). Returns exit code or -1. */
static int spawn_capture(wchar_t **argv, int argc, const wchar_t *cwd,
                         uint8_t **out_data, size_t *out_len)
{
    WStr w;
    wchar_t *cmd;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE rd = NULL, wr = NULL, hin;
    STARTUPINFOW si = {0};
    PROCESS_INFORMATION pi = {0};
    BOOL ok = FALSE;
    uint8_t *buf = NULL;
    size_t len = 0, cap = 0;
    int i;

    wstr_init(&w);
    for (i = 0; i < argc; i++) wstr_arg(&w, argv[i]);
    cmd = w.buf;
    *out_data = NULL;
    *out_len = 0;
    if (!cmd) return -1;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { free(cmd); return -1; }
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    hin = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                      NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hin;
    si.hStdOutput = wr;
    si.hStdError = wr;
    if (hin != INVALID_HANDLE_VALUE)
        ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                            NULL, cwd && *cwd ? cwd : NULL, &si, &pi);
    free(cmd);
    CloseHandle(wr);
    if (hin != INVALID_HANDLE_VALUE) CloseHandle(hin);
    if (!ok) { CloseHandle(rd); return -1; }
    for (;;) {
        uint8_t chunk[8192];
        DWORD got = 0;
        if (!ReadFile(rd, chunk, sizeof(chunk), &got, NULL) || got == 0) break;
        if (len + got + 1 > cap) {
            size_t nc = cap ? cap : 65536;
            while (nc < len + got + 1) nc *= 2;
            buf = (uint8_t *)realloc(buf, nc);
            cap = nc;
        }
        memcpy(buf + len, chunk, got);
        len += got;
    }
    CloseHandle(rd);
    {
        DWORD ec = 1;
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &ec);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        if (!buf) buf = (uint8_t *)malloc(1);
        buf[len] = 0;
        *out_data = buf;
        *out_len = len;
        return (int)ec;
    }
}

/* Spawn with stdout pipe (binary) + stderr drain thread. */
typedef struct {
    HANDLE rd;
    uint8_t *buf;
    size_t len, cap;
} DrainCtx;

static unsigned __stdcall drain_thread(void *arg)
{
    DrainCtx *d = (DrainCtx *)arg;
    uint8_t chunk[8192];
    DWORD got;
    for (;;) {
        if (!ReadFile(d->rd, chunk, sizeof(chunk), &got, NULL) || got == 0) break;
        if (d->len + got + 1 > d->cap) {
            size_t nc = d->cap ? d->cap : 65536;
            while (nc < d->len + got + 1) nc *= 2;
            d->buf = (uint8_t *)realloc(d->buf, nc);
            d->cap = nc;
        }
        memcpy(d->buf + d->len, chunk, got);
        d->len += got;
    }
    return 0;
}

typedef struct {
    PROCESS_INFORMATION pi;
    HANDLE rd_out;
    DrainCtx errd;
    HANDLE err_thread;
} ProcPipe;

static int spawn_pipe(wchar_t **argv, int argc, const wchar_t *cwd, ProcPipe *pp)
{
    WStr w;
    wchar_t *cmd;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE rd_err = NULL, wr_err = NULL, hin;
    STARTUPINFOW si = {0};
    BOOL ok = FALSE;
    int i;

    wstr_init(&w);
    for (i = 0; i < argc; i++) wstr_arg(&w, argv[i]);
    cmd = w.buf;
    memset(pp, 0, sizeof(*pp));
    if (!cmd) return 0;
    (void)wr_err;
    (void)rd_err;
    {
        HANDLE r1 = NULL, w1 = NULL, r2 = NULL, w2 = NULL;
        if (!CreatePipe(&r1, &w1, &sa, 0)) { free(cmd); return 0; }
        if (!CreatePipe(&r2, &w2, &sa, 0)) { CloseHandle(r1); CloseHandle(w1); free(cmd); return 0; }
        SetHandleInformation(r1, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(r2, HANDLE_FLAG_INHERIT, 0);
        hin = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                          NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = hin;
        si.hStdOutput = w1;
        si.hStdError = w2;
        if (hin != INVALID_HANDLE_VALUE)
            ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                                NULL, cwd && *cwd ? cwd : NULL, &si, &pp->pi);
        free(cmd);
        CloseHandle(w1);
        CloseHandle(w2);
        if (hin != INVALID_HANDLE_VALUE) CloseHandle(hin);
        if (!ok) { CloseHandle(r1); CloseHandle(r2); return 0; }
        pp->rd_out = r1;
        pp->errd.rd = r2;
        pp->err_thread = (HANDLE)_beginthreadex(NULL, 0, drain_thread, &pp->errd, 0, NULL);
        return 1;
    }
}

static int procpipe_finish(ProcPipe *pp)
{
    DWORD ec = 1;
    if (pp->rd_out) CloseHandle(pp->rd_out);
    WaitForSingleObject(pp->pi.hProcess, INFINITE);
    GetExitCodeProcess(pp->pi.hProcess, &ec);
    if (pp->err_thread) {
        WaitForSingleObject(pp->err_thread, 2000);
        CloseHandle(pp->err_thread);
    }
    if (pp->errd.rd) CloseHandle(pp->errd.rd);
    CloseHandle(pp->pi.hProcess);
    CloseHandle(pp->pi.hThread);
    return (int)ec;
}

static void procpipe_kill(ProcPipe *pp)
{
    TerminateProcess(pp->pi.hProcess, 1);
}

/* read exactly n bytes (fewer only at EOF); returns bytes read */
static size_t read_exact(HANDLE h, uint8_t *buf, size_t n)
{
    size_t got = 0;
    while (got < n) {
        DWORD r = 0;
        if (!ReadFile(h, buf + got, (DWORD)(n - got), &r, NULL) || r == 0) break;
        got += r;
    }
    return got;
}

/* ---------------- probe_video ---------------- */

typedef struct {
    int sub_idx;
    char lang[32];
    char *title;          /* lowercased stream line + display title */
    char *display_title;
    int is_default, is_forced;
} SubStream;

typedef struct {
    double duration;
    int width, height;
    int disp_w, disp_h;
    wchar_t dar_str[64];
    int is_anamorphic;
    wchar_t ar_note[128];
    double fps;
    int has_audio;
    int is_surround_51;
    SubStream *subs;
    int nsubs;
} VideoInfo;

/* first occurrence of needle (bytes) or -1 */
static long find_bytes(const char *hay, size_t hlen, const char *needle)
{
    size_t nl = strlen(needle), i;
    if (nl > hlen) return -1;
    for (i = 0; i + nl <= hlen; i++)
        if (!memcmp(hay + i, needle, nl)) return (long)i;
    return -1;
}

static int contains_ci(const char *hay, size_t hlen, const char *needle_lower)
{
    size_t nl = strlen(needle_lower), i, j;
    if (nl > hlen) return 0;
    for (i = 0; i + nl <= hlen; i++) {
        int ok = 1;
        for (j = 0; j < nl; j++)
            if (tolower((unsigned char)hay[i + j]) != needle_lower[j]) { ok = 0; break; }
        if (ok) return 1;
    }
    return 0;
}

/* parse \d+ at p; returns count or -1 */
static int parse_uint(const char *p, size_t len, long *out, size_t *used)
{
    size_t i = 0;
    long v = 0;
    if (i >= len || !isdigit((unsigned char)p[i])) return -1;
    while (i < len && isdigit((unsigned char)p[i])) {
        v = v * 10 + (p[i] - '0');
        i++;
    }
    *out = v;
    *used = i;
    return 0;
}

/* regex \b(\d{2,5})x(\d{2,5})\b : leftmost, greedy */
static int find_resolution(const char *line, size_t len, int *w, int *h)
{
    size_t i;
    for (i = 0; i < len; i++) {
        size_t j;
        int n1, n2, k;
        long v1 = 0, v2 = 0;
        if (!isdigit((unsigned char)line[i])) continue;
        if (i > 0 && (isalnum((unsigned char)line[i - 1]) || line[i - 1] == '_')) continue;
        for (n1 = 5; n1 >= 2; n1--) {
            /* digits i..i+n1-1 then 'x' */
            if (i + n1 >= len) continue;
            if (line[i + n1] != 'x') continue;
            v1 = 0;
            for (k = 0; k < n1; k++) v1 = v1 * 10 + (line[i + k] - '0');
            for (n2 = 5; n2 >= 2; n2--) {
                size_t p2 = i + n1 + 1;
                size_t endp = p2 + n2;
                if (endp > len) continue;
                if (endp < len && (isalnum((unsigned char)line[endp]) || line[endp] == '_')) continue;
                {
                    int ok = 1, q;
                    for (q = 0; q < n2; q++)
                        if (!isdigit((unsigned char)line[p2 + q])) ok = 0;
                    if (!ok) continue;
                }
                v2 = 0;
                for (k = 0; k < n2; k++) v2 = v2 * 10 + (line[p2 + k] - '0');
                *w = (int)v1;
                *h = (int)v2;
                (void)j;
                return 1;
            }
        }
    }
    return 0;
}

/* find all DAR/SAR "KEY\s+(\d+):(\d+)" into arrays */
static void find_ratios(const char *line, size_t len, const char *key,
                        int **nums, int **dens, int *count, int *cap)
{
    size_t kl = strlen(key), i;
    for (i = 0; i + kl <= len; i++) {
        size_t j;
        long dn, dd;
        size_t u1, u2;
        if (memcmp(line + i, key, kl) != 0) continue;
        j = i + kl;
        if (j >= len || !isspace((unsigned char)line[j])) continue;
        while (j < len && isspace((unsigned char)line[j])) j++;
        if (parse_uint(line + j, len - j, &dn, &u1) < 0) continue;
        j += u1;
        if (j >= len || line[j] != ':') continue;
        j++;
        if (parse_uint(line + j, len - j, &dd, &u2) < 0) continue;
        if (*count == *cap) {
            *cap = *cap ? *cap * 2 : 8;
            *nums = (int *)realloc(*nums, *cap * sizeof(int));
            *dens = (int *)realloc(*dens, *cap * sizeof(int));
        }
        (*nums)[*count] = (int)dn;
        (*dens)[*count] = (int)dd;
        (*count)++;
        i = j + u2;
    }
}

/* regex (\d+(?:\.\d+)?)\s*fps / tbr ; returns found value */
static int find_fps_value(const char *line, size_t len, const char *suffix, double *out)
{
    size_t sl = strlen(suffix), i;
    for (i = 0; i < len; i++) {
        long iv;
        size_t u;
        double v;
        char *e = NULL;
        char buf[40];
        size_t bl;
        if (!isdigit((unsigned char)line[i])) continue;
        if (parse_uint(line + i, len - i, &iv, &u) < 0) continue;
        bl = u;
        if (i + bl < len && line[i + bl] == '.') {
            size_t j = i + bl + 1, fd = 0;
            while (j < len && isdigit((unsigned char)line[j])) { j++; fd++; }
            if (fd) bl = j - i;
        }
        {
            size_t j = i + bl;
            while (j < len && isspace((unsigned char)line[j])) j++;
            if (j + sl <= len && !memcmp(line + j, suffix, sl)) {
                memcpy(buf, line + i, bl < sizeof(buf) - 1 ? bl : sizeof(buf) - 1);
                buf[bl < sizeof(buf) ? bl : sizeof(buf) - 1] = 0;
                v = strtod(buf, &e);
                if (e && e != buf) { *out = v; return 1; }
            }
        }
    }
    return 0;
}

static int probe_avi_vprp_dar(const wchar_t *path, int *ox, int *oy)
{
    HANDLE h;
    uint8_t head[65536];
    DWORD got = 0;
    long idx;
    if (!((size_t)wcslen(path) > 4 &&
          (_wcsicmp(path + wcslen(path) - 4, L".avi") == 0 ||
           _wcsicmp(path + wcslen(path) - 6, L".divx") == 0)))
        return 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h, head, sizeof(head), &got, NULL);
    CloseHandle(h);
    idx = find_bytes((const char *)head, got, "vprp");
    if (idx >= 0 && idx + 32 <= (long)got) {
        uint32_t word = (uint32_t)head[idx + 28] | ((uint32_t)head[idx + 29] << 8) |
                        ((uint32_t)head[idx + 30] << 16) | ((uint32_t)head[idx + 31] << 24);
        int ax = (int)((word >> 16) & 0xFFFF), ay = (int)(word & 0xFFFF);
        if (ax >= 1 && ax <= 64 && ay >= 1 && ay <= 64) {
            *ox = ax; *oy = ay;
            return 1;
        }
    }
    return 0;
}

static void probe_video(const wchar_t *path, const wchar_t *forced_ar,
                        const wchar_t *ffmpeg_exe, VideoInfo *info)
{
    uint8_t *txt = NULL;
    size_t tlen = 0;
    wchar_t *argv[8];
    int argc = 0;
    double dur = 10.0;
    int width = 240, height = 160;
    double fps = 24.0;
    int has_audio = 0, is_surround = 0;
    int *darn = NULL, *dard = NULL, ndar = 0, darcap = 0;
    int *sarn = NULL, *sard = NULL, nsar = 0, sarcap = 0;
    int cur_sub = -1;
    long didx;
    size_t pos = 0;
    double pix_ratio, dar_ratio;
    wchar_t dar_str[64];
    int is_anamorphic, disp_w, disp_h;

    memset(info, 0, sizeof(*info));
    argv[argc++] = (wchar_t *)ffmpeg_exe;
    argv[argc++] = L"-hide_banner";
    argv[argc++] = L"-i";
    argv[argc++] = (wchar_t *)path;
    spawn_capture(argv, argc, NULL, &txt, &tlen);
    if (!txt) { txt = (uint8_t *)malloc(1); txt[0] = 0; tlen = 0; }

    didx = find_bytes((const char *)txt, tlen, "Duration:");
    if (didx >= 0) {
        size_t i = (size_t)didx + 9;
        long h, m;
        double s;
        size_t u;
        char *e = NULL;
        char buf[64];
        while (i < tlen && (txt[i] == ' ' || txt[i] == '\t')) i++;
        if (parse_uint((const char *)txt + i, tlen - i, &h, &u) == 0) {
            i += u;
            if (i < tlen && txt[i] == ':') {
                i++;
                if (parse_uint((const char *)txt + i, tlen - i, &m, &u) == 0) {
                    i += u;
                    if (i < tlen && txt[i] == ':') {
                        size_t j = i + 1, bl = 0;
                        i = j;
                        while (i < tlen && (isdigit(txt[i]) || txt[i] == '.') && bl < sizeof(buf) - 1)
                            buf[bl++] = (char)txt[i++];
                        buf[bl] = 0;
                        s = strtod(buf, &e);
                        if (e && e != buf) dur = (double)h * 3600.0 + (double)m * 60.0 + s;
                    }
                }
            }
        }
    }

    while (pos <= tlen) {
        size_t lend = pos;
        const char *line;
        size_t llen;
        while (lend <= tlen && (lend == tlen || txt[lend] != '\n')) lend++;
        line = (const char *)txt + pos;
        llen = lend - pos;
        pos = lend + 1;
        if (llen && line[llen - 1] == '\r') llen--;

        if (find_bytes(line, llen, "Stream #") >= 0 && find_bytes(line, llen, "Video:") >= 0) {
            int w, h;
            double fv;
            cur_sub = -1;
            if (find_resolution(line, llen, &w, &h)) { width = w; height = h; }
            find_ratios(line, llen, "DAR", &darn, &dard, &ndar, &darcap);
            find_ratios(line, llen, "SAR", &sarn, &sard, &nsar, &sarcap);
            if (find_fps_value(line, llen, "fps", &fv)) {
                if (fv >= 8.0 && fv <= 120.0) fps = fv;
            } else if (find_fps_value(line, llen, "tbr", &fv)) {
                if (fv >= 8.0 && fv <= 120.0) fps = fv;
            }
        } else if (find_bytes(line, llen, "Stream #") >= 0 && find_bytes(line, llen, "Audio:") >= 0) {
            static const char *kw[] = {"5.1", "5.0", "7.1", "6 channels", "eac3", "ac3"};
            size_t q;
            cur_sub = -1;
            has_audio = 1;
            for (q = 0; q < sizeof(kw) / sizeof(kw[0]); q++)
                if (contains_ci(line, llen, kw[q])) is_surround = 1;
        } else if (find_bytes(line, llen, "Stream #") >= 0 && find_bytes(line, llen, "Subtitle:") >= 0) {
            static const char *kw[] = {"subrip", "srt", "ass", "ssa", "webvtt", "mov_text", "text"};
            int ok = 0;
            size_t q;
            cur_sub = -1;
            for (q = 0; q < sizeof(kw) / sizeof(kw[0]); q++)
                if (contains_ci(line, llen, kw[q])) ok = 1;
            if (ok) {
                SubStream *ss;
                char langbuf[32] = "und";
                long lp = find_bytes(line, llen, "(");
                /* regex Stream #\d+:\d+\(([a-zA-Z0-9_-]+)\) */
                {
                    long sp = find_bytes(line, llen, "Stream #");
                    if (sp >= 0) {
                        size_t i2 = (size_t)sp + 8, u;
                        long a, b;
                        if (parse_uint(line + i2, llen - i2, &a, &u) == 0) {
                            i2 += u;
                            if (i2 < llen && line[i2] == ':') {
                                i2++;
                                if (parse_uint(line + i2, llen - i2, &b, &u) == 0) {
                                    i2 += u;
                                    if (i2 < llen && line[i2] == '(') {
                                        size_t j = i2 + 1, k = 0;
                                        while (j < llen && (isalnum((unsigned char)line[j]) || line[j] == '_' || line[j] == '-')) {
                                            if (k < sizeof(langbuf) - 1) langbuf[k++] = line[j];
                                            j++;
                                        }
                                        langbuf[k] = 0;
                                        if (j >= llen || line[j] != ')') strcpy(langbuf, "und");
                                    }
                                }
                            }
                        }
                    }
                }
                (void)lp;
                info->subs = (SubStream *)realloc(info->subs, (info->nsubs + 1) * sizeof(SubStream));
                ss = &info->subs[info->nsubs];
                memset(ss, 0, sizeof(*ss));
                ss->sub_idx = info->nsubs;
                {
                    size_t z;
                    for (z = 0; langbuf[z]; z++) langbuf[z] = (char)tolower((unsigned char)langbuf[z]);
                }
                strncpy(ss->lang, langbuf, sizeof(ss->lang) - 1);
                {
                    CB b = {0};
                    size_t q2;
                    for (q2 = 0; q2 < llen; q2++) cb_putc(&b, (char)tolower((unsigned char)line[q2]));
                    ss->title = cb_done(&b);
                }
                ss->is_default = contains_ci(line, llen, "(default)") ? 1 : 0;
                ss->is_forced = contains_ci(line, llen, "(forced)") ? 1 : 0;
                cur_sub = info->nsubs;
                info->nsubs++;
            }
        } else if (find_bytes(line, llen, "Stream #") >= 0) {
            cur_sub = -1;
        } else if (cur_sub >= 0) {
            /* ^\s*title\s*:\s*(.+)$ case-insensitive, first only */
            SubStream *ss = &info->subs[cur_sub];
            size_t i = 0;
            if (!ss->display_title) {
                while (i < llen && isspace((unsigned char)line[i])) i++;
                if (i + 5 <= llen && !strnicmp(line + i, "title", 5)) {
                    size_t j = i + 5;
                    while (j < llen && isspace((unsigned char)line[j])) j++;
                    if (j < llen && line[j] == ':') {
                        size_t k = j + 1, e2;
                        while (k < llen && isspace((unsigned char)line[k])) k++;
                        e2 = llen;
                        while (e2 > k && isspace((unsigned char)line[e2 - 1])) e2--;
                        ss->display_title = (char *)malloc(e2 - k + 1);
                        memcpy(ss->display_title, line + k, e2 - k);
                        ss->display_title[e2 - k] = 0;
                        {
                            CB b = {0};
                            size_t q2;
                            cb_puts(&b, ss->title);
                            cb_putc(&b, ' ');
                            for (q2 = k; q2 < e2; q2++) cb_putc(&b, (char)tolower((unsigned char)line[q2]));
                            free(ss->title);
                            ss->title = cb_done(&b);
                        }
                    }
                }
            }
        }
        if (lend >= tlen) break;
    }
    free(txt);

    {
        int vx, vy;
        if (probe_avi_vprp_dar(path, &vx, &vy)) {
            if (ndar == darcap) {
                darcap = darcap ? darcap * 2 : 8;
                darn = (int *)realloc(darn, darcap * sizeof(int));
                dard = (int *)realloc(dard, darcap * sizeof(int));
            }
            darn[ndar] = vx; dard[ndar] = vy; ndar++;
        }
    }

    pix_ratio = (double)width / (double)(height > 0 ? height : 1);
    dar_ratio = pix_ratio;
    wcscpy(dar_str, L"");

    {
        wchar_t far_buf[32];
        int use_forced = 0;
        if (forced_ar) {
            wchar_t *lc = xwdup_lower(forced_ar);
            size_t z;
            for (z = 0; lc[z]; z++) if (lc[z] == L' ' || lc[z] == L'\t') { /* keep */ }
            if (lc[0] && wcscmp(lc, L"auto") != 0) use_forced = 1;
            if (use_forced) {
                if (!wcscmp(lc, L"square") || !wcscmp(lc, L"1:1") ||
                    !wcscmp(lc, L"pixel") || !wcscmp(lc, L"pixels")) {
                    dar_ratio = pix_ratio;
                    wcscpy(dar_str, L"pixel");
                } else if (wcschr(lc, L':')) {
                    wchar_t num1[16], num2[16];
                    const wchar_t *colon = wcschr(lc, L':');
                    size_t n1 = (size_t)(colon - lc), q;
                    wchar_t *e1 = NULL, *e2 = NULL;
                    double d1, d2;
                    if (n1 > 14) n1 = 14;
                    memcpy(num1, lc, n1 * sizeof(wchar_t)); num1[n1] = 0;
                    for (q = 0; colon[1 + q] && q < 15; q++) num2[q] = colon[1 + q];
                    num2[q] = 0;
                    d1 = wcstod(num1, &e1);
                    d2 = wcstod(num2, &e2);
                    if (e1 && *e1 == 0 && e2 && *e2 == 0 && d2 != 0.0) {
                        dar_ratio = d1 / d2;
                        {
                            size_t fl = wcslen(lc);
                            if (fl > 31) fl = 31;
                            memcpy(far_buf, lc, fl * sizeof(wchar_t));
                            far_buf[fl] = 0;
                        }
                        wcscpy(dar_str, far_buf);
                    }
                } else {
                    wchar_t *e1 = NULL;
                    double d1 = wcstod(lc, &e1);
                    if (e1 && *e1 == 0) {
                        dar_ratio = d1;
                        wcscpy(dar_str, lc);
                    }
                }
            }
            free(lc);
        }
        if (!use_forced) {
            int picked = 0, q;
            if (!dar_str[0]) {
                swprintf(dar_str, 64, L"%d:%d", width, height);
            }
            for (q = ndar - 1; q >= 0; q--) {
                double r = (double)darn[q] / (double)dard[q];
                if (fabs(r - pix_ratio) > 0.02 && r >= 0.5 && r <= 3.5) {
                    dar_ratio = r;
                    swprintf(dar_str, 64, L"%d:%d", darn[q], dard[q]);
                    picked = 1;
                    break;
                }
            }
            if (!picked) {
                for (q = nsar - 1; q >= 0; q--) {
                    double sr = (double)sarn[q] / (double)sard[q];
                    if (fabs(sr - 1.0) > 0.02 && sr >= 0.4 && sr <= 2.5) {
                        dar_ratio = pix_ratio * sr;
                        swprintf(dar_str, 64, L"SAR %d:%d", sarn[q], sard[q]);
                        picked = 1;
                        break;
                    }
                }
            }
            if (!picked && ndar > 0) {
                dar_ratio = (double)darn[ndar - 1] / (double)dard[ndar - 1];
                swprintf(dar_str, 64, L"%d:%d", darn[ndar - 1], dard[ndar - 1]);
            }
        }
    }
    free(darn); free(dard); free(sarn); free(sard);

    is_anamorphic = fabs(dar_ratio - pix_ratio) > 0.02;
    if (is_anamorphic) {
        if (dar_ratio > pix_ratio) {
            disp_w = (int)rint(((double)height * dar_ratio) / 2.0) * 2;
            disp_h = (int)rint((double)height / 2.0) * 2;
        } else {
            disp_w = (int)rint((double)width / 2.0) * 2;
            disp_h = (int)rint(((double)width / dar_ratio) / 2.0) * 2;
        }
        if (disp_w < 2) disp_w = 2;
        if (disp_h < 2) disp_h = 2;
        _snwprintf(info->ar_note, 128, L" [DAR %s -> %dx%d]", dar_str, disp_w, disp_h);
    } else {
        disp_w = width;
        disp_h = height;
        info->ar_note[0] = 0;
    }

    info->duration = dur < 0.5 ? 0.5 : dur;
    info->width = width;
    info->height = height;
    info->disp_w = disp_w;
    info->disp_h = disp_h;
    wcscpy(info->dar_str, dar_str);
    info->is_anamorphic = is_anamorphic;
    info->fps = fps;
    info->has_audio = has_audio;
    info->is_surround_51 = is_surround;
}

static void free_video_info(VideoInfo *info)
{
    int i;
    for (i = 0; i < info->nsubs; i++) {
        free(info->subs[i].title);
        free(info->subs[i].display_title);
    }
    free(info->subs);
    info->subs = NULL;
    info->nsubs = 0;
}

static int choose_smart_fps(double orig_fps, double user_fps, int has_user)
{
    double f;
    if (has_user && user_fps > 0) return (int)rint(user_fps);
    f = orig_fps;
    while (f > 30.5) f *= 0.5;
    {
        int v = (int)rint(f);
        if (v > 24) v = 24;
        if (v < 10) v = 10;
        return v;
    }
}

static double choose_smart_kbps(double user_kbps, int has_user)
{
    if (has_user && user_kbps > 0) return user_kbps;
    return 150.0;
}

/* ---------------- external subtitle search ---------------- */

static wchar_t *make_absolute_w(const wchar_t *p)
{
    wchar_t buf[32768];
    DWORD n = GetFullPathNameW(p, 32768, buf, NULL);
    if (!n || n >= 32768) return xwdup(p);
    return xwdup(buf);
}


/* remove suffix matching \.f\d{2,4}$ from lowered stem (returns new len) */
static size_t strip_forced_suffix(wchar_t *s, size_t len)
{
    size_t i = len;
    int digits = 0;
    while (i >= 2 && iswdigit((unsigned char)s[i - 1])) { i--; digits++; }
    if (digits >= 2 && digits <= 4 && i >= 2 && s[i - 1] == L'f' && s[i - 2] == L'.')
        return i - 2;
    return len;
}

static int has_suffix_w(const wchar_t *s, const wchar_t *suf)
{
    size_t ls = wcslen(s), lf = wcslen(suf);
    return ls >= lf && _wcsicmp(s + ls - lf, suf) == 0;
}

typedef struct { int is_en, is_ass; wchar_t *path; } SubCand;

static wchar_t *find_external_subtitle_w(const wchar_t *video_path,
                                         const wchar_t *explicit_sub)
{
    wchar_t *abs_v, *folder, *vname_lc, *result = NULL;
    size_t vstem_len, vstem_clean_len;
    wchar_t *vstem, *vstem_clean;
    const wchar_t *slash;
    HANDLE hf;
    WIN32_FIND_DATAW fd;
    SubCand *cands = NULL;
    size_t ncand = 0, ccap = 0, i;

    if (explicit_sub && file_exists_w(explicit_sub))
        return make_absolute_w(explicit_sub);
    abs_v = make_absolute_w(video_path);
    slash = wcsrchr(abs_v, L'\\');
    if (!slash) slash = wcsrchr(abs_v, L'/');
    folder = slash ? wcsdup_range(abs_v, (size_t)(slash - abs_v)) : xwdup(L".");
    if (!folder[0]) { free(folder); folder = xwdup(L"\\"); }
    vname_lc = xwdup_lower(base_name_w(abs_v));
    {
        wchar_t *dot = wcsrchr(vname_lc, L'.');
        vstem_len = dot ? (size_t)(dot - vname_lc) : wcslen(vname_lc);
    }
    vstem = wcsdup_range(vname_lc, vstem_len);
    vstem_clean_len = strip_forced_suffix(vstem, vstem_len);
    vstem_clean = wcsdup_range(vstem, vstem_clean_len);

    {
        wchar_t pat[32768];
        _snwprintf(pat, 32768, L"%s\\*", folder);
        hf = FindFirstFileW(pat, &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                wchar_t *low = xwdup_lower(fd.cFileName);
                size_t ll = wcslen(low), s_no_ext_len;
                wchar_t *s_no_ext, *s_clean;
                wchar_t *dot;
                int is_en, is_ass;
                if (!(has_suffix_w(low, L".srt") || has_suffix_w(low, L".vtt") ||
                      has_suffix_w(low, L".ass") || has_suffix_w(low, L".ssa"))) {
                    free(low);
                    continue;
                }
                dot = wcsrchr(low, L'.');
                s_no_ext_len = dot ? (size_t)(dot - low) : ll;
                s_no_ext = wcsdup_range(low, s_no_ext_len);
                s_clean = xwdup(s_no_ext);
                {
                    static const wchar_t *sufs[] = {L".orig", L".auto", L".forced", L".sdh", L".cc", L".hi"};
                    size_t q;
                    for (q = 0; q < sizeof(sufs) / sizeof(sufs[0]); q++) {
                        size_t sl2 = wcslen(sufs[q]);
                        if (wcslen(s_clean) >= sl2 && _wcsicmp(s_clean + wcslen(s_clean) - sl2, sufs[q]) == 0)
                            s_clean[wcslen(s_clean) - sl2] = 0;
                    }
                    /* \.[a-z]{2,3}(-[a-z0-9]{2,8})?$ */
                    {
                        size_t cl2 = wcslen(s_clean), j;
                        /* find last '.' */
                        wchar_t *ld = wcsrchr(s_clean, L'.');
                        if (ld) {
                            size_t tail = cl2 - (size_t)(ld - s_clean) - 1;
                            int ok = 0;
                            if (tail >= 2 && tail <= 3) {
                                ok = 1;
                                for (j = 0; j < tail; j++)
                                    if (!(ld[1 + j] >= L'a' && ld[1 + j] <= L'z')) ok = 0;
                                if (ok) s_clean[cl2 - tail - 1] = 0;
                            } else {
                                /* lang-region form: letters{2,3}-[alnum]{2,8} */
                                size_t dash = 0;
                                int letters = 0;
                                for (j = 0; j < tail; j++) {
                                    wchar_t ch = ld[1 + j];
                                    if (ch == L'-') { dash = j; break; }
                                    if (ch >= L'a' && ch <= L'z') letters++;
                                    else { letters = -1; break; }
                                }
                                if (letters >= 2 && letters <= 3 && dash) {
                                    size_t rlen = tail - dash - 1;
                                    int ok2 = (rlen >= 2 && rlen <= 8);
                                    for (j = dash + 1; j < tail; j++) {
                                        wchar_t ch = ld[1 + j];
                                        if (!((ch >= L'a' && ch <= L'z') || (ch >= L'0' && ch <= L'9'))) ok2 = 0;
                                    }
                                    if (ok2) s_clean[cl2 - tail - 1] = 0;
                                }
                            }
                        }
                    }
                }
                if (wcscmp(s_no_ext, vstem) == 0 || wcscmp(s_clean, vstem_clean) == 0 ||
                    (wcslen(s_no_ext) > vstem_len && !wcsncmp(s_no_ext, vstem, vstem_len) &&
                     s_no_ext[vstem_len] == L'.') ||
                    (wcslen(s_no_ext) > vstem_clean_len && !wcsncmp(s_no_ext, vstem_clean, vstem_clean_len) &&
                     s_no_ext[vstem_clean_len] == L'.')) {
                    /* is_en: \.(en|eng)(-[a-z0-9]+)?\.(srt|vtt|ass|ssa)$ */
                    is_en = 1;
                    {
                        size_t q;
                        for (q = 0; low[q]; q++) {
                            if (low[q] == L'.') {
                                size_t r = q + 1, rl = 0;
                                const wchar_t *exts[] = {L".srt", L".vtt", L".ass", L".ssa", NULL};
                                int e2;
                                if (r + 2 <= ll && low[r] == L'e' && low[r + 1] == L'n') {
                                    size_t t = r + 2;
                                    int good = 0;
                                    if (t + 3 <= ll && !memcmp(low + t, L"g", 0) && low[t] == L'g') t++;
                                    if (t < ll && low[t] == L'-') {
                                        t++;
                                        while (t < ll && ((low[t] >= L'a' && low[t] <= L'z') || (low[t] >= L'0' && low[t] <= L'9'))) t++;
                                    }
                                    (void)rl;
                                    for (e2 = 0; exts[e2]; e2++)
                                        if (t + wcslen(exts[e2]) == ll &&
                                            _wcsicmp(low + t, exts[e2]) == 0) good = 1;
                                    if (good) is_en = 0;
                                    break;
                                }
                            }
                        }
                    }
                    is_ass = (has_suffix_w(low, L".ass") || has_suffix_w(low, L".ssa")) ? 0 : 1;
                    if (ncand == ccap) {
                        ccap = ccap ? ccap * 2 : 16;
                        cands = (SubCand *)realloc(cands, ccap * sizeof(SubCand));
                    }
                    cands[ncand].is_en = is_en;
                    cands[ncand].is_ass = is_ass;
                    {
                        WStr wp;
                        wstr_init(&wp);
                        wstr_cat(&wp, folder);
                        wstr_cat(&wp, L"\\");
                        wstr_cat(&wp, fd.cFileName);
                        cands[ncand].path = wp.buf;
                    }
                    ncand++;
                }
                free(s_no_ext);
                free(s_clean);
                free(low);
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    }
    /* stable sort by (is_en, is_ass) */
    for (i = 1; i < ncand; i++) {
        SubCand v = cands[i];
        size_t j = i;
        while (j > 0 && (cands[j - 1].is_en > v.is_en ||
                         (cands[j - 1].is_en == v.is_en && cands[j - 1].is_ass > v.is_ass))) {
            cands[j] = cands[j - 1];
            j--;
        }
        cands[j] = v;
    }
    if (ncand) result = cands[0].path;
    for (i = 0; i < ncand; i++)
        if (i) free(cands[i].path);
    free(cands);
    free(abs_v);
    free(folder);
    free(vname_lc);
    free(vstem);
    free(vstem_clean);
    return result;
}

/* ---------------- embedded subtitle choice ---------------- */

static const struct { const char *key; const char *aliases; } agv_lang_aliases[] = {
    {"en", "en|eng|english"}, {"eng", "en|eng|english"}, {"english", "en|eng|english"},
    {"ja", "ja|jpn|jap|japanese"}, {"jpn", "ja|jpn|jap|japanese"}, {"japanese", "ja|jpn|jap|japanese"},
    {"es", "es|spa|esp|spanish|espanol|espa\xc3\xb1ol|latino|castellano"},
    {"spa", "es|spa|esp|spanish|espanol|espa\xc3\xb1ol|latino|castellano"},
    {"spanish", "es|spa|esp|spanish|espanol|espa\xc3\xb1ol|latino|castellano"},
    {"fr", "fr|fre|fra|french|francais|fran\xc3\xa7" "ais"},
    {"fre", "fr|fre|fra|french|francais|fran\xc3\xa7" "ais"},
    {"fra", "fr|fre|fra|french|francais|fran\xc3\xa7" "ais"},
    {"de", "de|ger|deu|german|deutsch"}, {"ger", "de|ger|deu|german|deutsch"},
    {"deu", "de|ger|deu|german|deutsch"},
    {"it", "it|ita|italian|italiano"}, {"ita", "it|ita|italian|italiano"},
    {"pt", "pt|por|portuguese|portugues|portugu\xc3\xaas|brazilian|pt-br"},
    {"por", "pt|por|portuguese|portugues|portugu\xc3\xaas|brazilian|pt-br"},
    {"ru", "ru|rus|russian"}, {"rus", "ru|rus|russian"},
    {"zh", "zh|chi|zho|chinese|chs|cht"}, {"chi", "zh|chi|zho|chinese|chs|cht"},
    {"ko", "ko|kor|korean"}, {"kor", "ko|kor|korean"},
    {"ar", "ar|ara|arabic"}, {"ara", "ar|ara|arabic"},
};

static int agv_lang_match(const char *lang, const char *disp, const char *alias_list)
{
    /* split alias_list on '|'; mirror the Python any() checks */
    const char *p = alias_list;
    size_t ll = strlen(lang);
    while (1) {
        const char *bar = strchr(p, '|');
        size_t al = bar ? (size_t)(bar - p) : strlen(p);
        if (ll == al && !strncmp(lang, p, al)) return 1;
        if (ll > al && !strncmp(lang, p, al) && (lang[al] == '-' || lang[al] == '_')) return 1;
        if (al >= 2 && ll >= al && !strncmp(lang, p, al)) return 1;
        if (al >= 4) {
            char tmp[40];
            if (al < sizeof(tmp)) {
                memcpy(tmp, p, al);
                tmp[al] = 0;
                if (strstr(disp, tmp)) return 1;
            }
        }
        if (!bar) break;
        p = bar + 1;
    }
    return 0;
}

static int choose_embedded_subtitle_index_n(const VideoInfo *info, const wchar_t *preferred_lang)
{
    char pref[64];
    const char *aliases = NULL;
    int want_signs = 0;
    int best_si = 0, best_score = -1000000000;
    int i;
    size_t ai;
    if (!info->nsubs) return 0;
    {
        size_t z;
        const char *src = "eng";
        if (preferred_lang && preferred_lang[0]) {
            /* wide -> narrow ascii (substrate of Python .lower() on the str) */
            size_t q2;
            for (q2 = 0; preferred_lang[q2] && q2 < sizeof(pref) - 1; q2++)
                pref[q2] = (char)(preferred_lang[q2] < 128 ? tolower((unsigned char)preferred_lang[q2]) : '?');
            pref[q2] = 0;
            src = pref;
        }
        /* strip (Python .strip().lower() already) */
        {
            char *s2 = pref;
            while (*s2 == ' ' || *s2 == '\t') s2++;
            if (s2 != pref) memmove(pref, s2, strlen(s2) + 1);
        }
        (void)src;
        for (z = strlen(pref); z > 0 && (pref[z - 1] == ' ' || pref[z - 1] == '\t'); z--) pref[z - 1] = 0;
        if (!pref[0]) strcpy(pref, "eng");
    }
    if (pref[0] == '#' && pref[1]) {
        char *e = NULL;
        long v = strtol(pref + 1, &e, 10);
        if (e && *e == 0 && v >= 1 && v <= info->nsubs) return info->subs[v - 1].sub_idx;
    } else {
        char *e = NULL;
        long v = strtol(pref, &e, 10);
        if (e && *e == 0 && e != pref && v >= 0 && v < info->nsubs) return info->subs[v].sub_idx;
    }
    for (ai = 0; ai < sizeof(agv_lang_aliases) / sizeof(agv_lang_aliases[0]); ai++)
        if (!strcmp(agv_lang_aliases[ai].key, pref)) aliases = agv_lang_aliases[ai].aliases;
    if (!aliases) aliases = pref;
    want_signs = strstr(pref, "sign") || strstr(pref, "forced") || strstr(pref, "song");
    if (info->nsubs) best_si = info->subs[0].sub_idx;
    for (i = 0; i < info->nsubs; i++) {
        const SubStream *s = &info->subs[i];
        const char *lang = s->lang;
        const char *title = s->title;
        const char *disp = s->display_title ? s->display_title : "";
        char disp_lc[512];
        size_t z;
        int score = 0, lang_match;
        int is_signs;
        disp_lc[0] = 0;
        for (z = 0; disp[z] && z < sizeof(disp_lc) - 1; z++)
            disp_lc[z] = (char)tolower((unsigned char)disp[z]);
        disp_lc[z] = 0;
        lang_match = agv_lang_match(lang, disp_lc, aliases);
        if (lang_match) score += 1000;
        else if (!strcmp(lang, "en") || !strcmp(lang, "eng") || !strncmp(lang, "en", 2)) score += 200;
        is_signs = s->is_forced ||
                   strstr(title, "forced") || strstr(title, "sign") || strstr(title, "songs") ||
                   strstr(title, "song &") || strstr(title, "signs") || strstr(title, "commentary") ||
                   strstr(title, "karaoke");
        if (want_signs) {
            if (is_signs) score += 400;
        } else {
            if (is_signs) score -= 600;
            if (strstr(disp_lc, "full") || strstr(disp_lc, "dialogue") ||
                strstr(disp_lc, "main") || strstr(disp_lc, "complete")) score += 150;
        }
        if (strstr(disp_lc, "sdh") || strstr(disp_lc, "hearing impaired") || strstr(disp_lc, "cc")) score -= 80;
        if (s->is_default) score += 25;
        score -= s->sub_idx;
        if (score > best_score) { best_score = score; best_si = s->sub_idx; }
    }
    return best_si;
}

/* ---------------- subtitle staging ---------------- */

static uint8_t *read_file_bytes(const wchar_t *path, size_t *out_len)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER sz;
    uint8_t *buf;
    DWORD got = 0;
    *out_len = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &sz)) { CloseHandle(h); return NULL; }
    buf = (uint8_t *)malloc(sz.QuadPart ? (size_t)sz.QuadPart : 1);
    while ((int64_t)got < sz.QuadPart) {
        DWORD r = 0;
        if (!ReadFile(h, buf + got, (DWORD)(sz.QuadPart - got), &r, NULL) || r == 0) break;
        got += r;
    }
    CloseHandle(h);
    *out_len = got;
    /* utf-8-sig: strip one leading BOM */
    if (got >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
        memmove(buf, buf + 3, got - 3);
        got -= 3;
        *out_len = got;
    }
    return buf;
}

static int write_file_bytes(const wchar_t *path, const uint8_t *data, size_t len)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    size_t put = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    while (put < len) {
        DWORD n = 0;
        if (!WriteFile(h, data + put, (DWORD)(len - put), &n, NULL) || n == 0) {
            CloseHandle(h);
            return 0;
        }
        put += n;
    }
    CloseHandle(h);
    return 1;
}

static int run_ffmpeg_wait(wchar_t **argv, int argc)
{
    uint8_t *cap = NULL;
    size_t caplen = 0;
    int sz = argc;
    wchar_t **a2 = (wchar_t **)malloc((sz + 1) * sizeof(wchar_t *));
    int rc, i;
    (void)argv;
    for (i = 0; i < argc; i++) a2[i] = argv[i];
    a2[argc] = NULL;
    rc = spawn_capture(a2, argc, NULL, &cap, &caplen);
    free(a2);
    free(cap);
    return rc;
}

/* finalize: convert (if SRT-like) + normalize; write staged ASS file.
 * Returns wide basename of staged file or NULL (file cleaned up). */
static wchar_t *finalize_staged_subtitle(const uint8_t *raw, size_t raw_len,
                                         int is_srt, const wchar_t *tmp_sub_full,
                                         const wchar_t *tmp_sub_name,
                                         const AgvOptions *opt)
{
    char *text = NULL;
    size_t tlen = 0;
    int srt_like;
    if (!raw || raw_len == 0) {
        DeleteFileW(tmp_sub_full);
        return NULL;
    }
    srt_like = is_srt;
    if (!srt_like) {
        int has_events = find_bytes((const char *)raw, raw_len, "[Events]") >= 0;
        int has_arrow = find_bytes((const char *)raw, raw_len, "-->") >= 0;
        if (!has_events && has_arrow) srt_like = 1;
    }
    if (srt_like) {
        text = agv_convert_srt_to_ass((const char *)raw, raw_len, &tlen);
    } else {
        text = (char *)malloc(raw_len + 1);
        memcpy(text, raw, raw_len);
        text[raw_len] = 0;
        tlen = raw_len;
    }
    {
        size_t nlen = 0;
        char *norm_ass = agv_normalize_ass(text, tlen, opt->sub_height,
                                           opt->sub_outline,
                                           !opt->keep_sub_colors,
                                           opt->sub_font, &nlen);
        free(text);
        if (!norm_ass || find_bytes(norm_ass, nlen, "Dialogue:") < 0) {
            free(norm_ass);
            DeleteFileW(tmp_sub_full);
            return NULL;
        }
        if (!write_file_bytes(tmp_sub_full, (const uint8_t *)norm_ass, nlen)) {
            free(norm_ass);
            return NULL;
        }
        free(norm_ass);
        return xwdup(tmp_sub_name);
    }
}

static wchar_t *stage_clean_subtitle(const wchar_t *video_path, const VideoInfo *info,
                                     const wchar_t *ext_sub_path,
                                     const wchar_t *stage_dir,
                                     const AgvOptions *opt, int already_extracted,
                                     const AgvHooks *hk)
{
    wchar_t tmpname[64], tmprawname[64];
    WStr wp;
    wchar_t *tmp_sub_full, *tmp_extract_srt;
    uint8_t *raw = NULL;
    size_t raw_len = 0;
    int is_srt = 0;
    wchar_t *result = NULL;

    if (opt->no_subs) return NULL;
    swprintf(tmpname, 64, L"_gba_sub_tmp_%lu.ass", (unsigned long)GetCurrentProcessId());
    swprintf(tmprawname, 64, L"_gba_sub_raw_%lu.srt", (unsigned long)GetCurrentProcessId());
    wstr_init(&wp);
    wstr_cat(&wp, stage_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, tmpname);
    tmp_sub_full = wp.buf;
    wstr_init(&wp);
    wstr_cat(&wp, stage_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, tmprawname);
    tmp_extract_srt = wp.buf;

    if (ext_sub_path && file_exists_w(ext_sub_path)) {
        raw = read_file_bytes(ext_sub_path, &raw_len);
        is_srt = has_suffix_w(ext_sub_path, L".srt") || has_suffix_w(ext_sub_path, L".vtt");
    } else if (info->nsubs > 0) {
        int64_t sz = file_size_w(tmp_sub_full);
        if (already_extracted && sz > 32) {
            raw = read_file_bytes(tmp_sub_full, &raw_len);
            is_srt = 0;
        } else {
            int chosen = choose_embedded_subtitle_index_n(info, opt->sub_lang);
            wchar_t maparg[32];
            wchar_t *abs_v = make_absolute_w(video_path);
            wchar_t *argv[16];
            wchar_t *argv2[18];
            int argc = 0, argc2 = 0, rc;
            int64_t sz;
            swprintf(maparg, 32, L"0:s:%d", chosen);
            argv[argc++] = (wchar_t *)hk->ffmpeg;
            argv[argc++] = L"-y";
            argv[argc++] = L"-nostdin";
            argv[argc++] = L"-hide_banner";
            argv[argc++] = L"-loglevel";
            argv[argc++] = L"error";
            argv[argc++] = L"-i";
            argv[argc++] = abs_v;
            argv[argc++] = L"-vn";
            argv[argc++] = L"-an";
            argv[argc++] = L"-dn";
            argv[argc++] = L"-map";
            argv[argc++] = maparg;
            argv[argc++] = tmp_sub_full;
            rc = run_ffmpeg_wait(argv, argc);
            sz = file_size_w(tmp_sub_full);
            if (rc == 0 && sz > 32) {
                raw = read_file_bytes(tmp_sub_full, &raw_len);
                is_srt = 0;
            } else {
                argv2[argc2++] = (wchar_t *)hk->ffmpeg;
                argv2[argc2++] = L"-y";
                argv2[argc2++] = L"-nostdin";
                argv2[argc2++] = L"-hide_banner";
                argv2[argc2++] = L"-loglevel";
                argv2[argc2++] = L"error";
                argv2[argc2++] = L"-i";
                argv2[argc2++] = abs_v;
                argv2[argc2++] = L"-vn";
                argv2[argc2++] = L"-an";
                argv2[argc2++] = L"-dn";
                argv2[argc2++] = L"-map";
                argv2[argc2++] = maparg;
                argv2[argc2++] = L"-c:s";
                argv2[argc2++] = L"srt";
                argv2[argc2++] = tmp_extract_srt;
                rc = run_ffmpeg_wait(argv2, argc2);
                sz = file_size_w(tmp_extract_srt);
                if (rc == 0 && sz > 8) {
                    raw = read_file_bytes(tmp_extract_srt, &raw_len);
                    is_srt = 1;
                }
            }
            free(abs_v);
        }
    }
    DeleteFileW(tmp_extract_srt);
    free(tmp_extract_srt);
    result = finalize_staged_subtitle(raw, raw_len, is_srt, tmp_sub_full,
                                     tmpname, opt);
    free(raw);
    free(tmp_sub_full);
    return result;
}

/* ---------------- audio decode + normalize ---------------- */

typedef struct {
    float *v;
    size_t n, cap;
} FloatVec;

static void fv_push(FloatVec *f, float x)
{
    if (f->n == f->cap) {
        f->cap = f->cap ? f->cap * 2 : 1024;
        f->v = (float *)realloc(f->v, f->cap * sizeof(float));
    }
    f->v[f->n++] = x;
}

typedef struct {
    const AgvHooks *hk;
    int audio_rate;
    float bass_boost;
    FILE *spool;
    FloatVec active_rms;
    FloatVec blk_peaks;
    size_t n_total;
    int cancelled;
} AudioCtx;

/* process one core chunk with halos, collect stats, append to spool */
static void audio_flush(AudioCtx *ac, const float *core, size_t core_len,
                        const float *left_halo, size_t left_len,
                        const float *right_halo, size_t right_len)
{
    size_t total = left_len + core_len + right_len;
    float *padded = (float *)malloc((total ? total : 1) * sizeof(float));
    float *proc;
    size_t i;
    if (!padded) { ac->cancelled = 1; return; }
    if (left_len) memcpy(padded, left_halo, left_len * sizeof(float));
    memcpy(padded + left_len, core, core_len * sizeof(float));
    if (right_len) memcpy(padded + left_len + core_len, right_halo, right_len * sizeof(float));
    agv_audio_chunk_dsp(padded, total, ac->bass_boost, ac->audio_rate);
    proc = padded + left_len;
    if (core_len > 0) {
        size_t nb = (core_len + (size_t)ac->audio_rate - 1) / (size_t)ac->audio_rate;
        size_t b;
        float *sq = (float *)malloc(core_len * sizeof(float));
        for (b = 0; b < nb; b++) {
            size_t s0 = b * (size_t)ac->audio_rate;
            size_t s1 = s0 + (size_t)ac->audio_rate;
            size_t slen, t;
            float mean_abs, capd, capf, rms;
            float pk = 0.0f;
            if (s1 > core_len) s1 = core_len;
            slen = s1 - s0;
            if (!slen) continue;
            /* mean(|seg|) float32 pairwise, cap, clipped rms */
            {
                float *absbuf = sq; /* reuse sq as abs scratch */
                float ssum = 0.0f;
                for (t = 0; t < slen; t++) {
                    float av = fabsf(proc[s0 + t]);
                    absbuf[t] = av;
                    if (av > pk) pk = av;
                }
                ssum = agv_pairwise_sum_f32(absbuf, slen);
                mean_abs = ssum / (float)slen;
                capd = 3.2 * (double)mean_abs + 0.003;
                capf = (float)capd;
                for (t = 0; t < slen; t++) {
                    float v = proc[s0 + t];
                    if (v > capf) v = capf;
                    if (v < -capf) v = -capf;
                    sq[t] = v * v;
                }
                {
                    float ms = agv_pairwise_sum_f32(sq, slen) / (float)slen;
                    rms = sqrtf(ms);
                }
            }
            if ((double)rms > 0.002) {
                fv_push(&ac->active_rms, rms);
                fv_push(&ac->blk_peaks, pk);
            }
        }
        free(sq);
        fwrite(proc, sizeof(float), core_len, ac->spool);
        ac->n_total += core_len;
    }
    free(padded);
    (void)i;
}

/* one streaming attempt: spawn cmd (wide argv), spool DSP'd audio.
 * Returns ffmpeg exit code (0 ok). spool file must be open 'wb'. */
static int audio_stream_attempt(AudioCtx *ac, wchar_t **argv, int argc)
{
    ProcPipe pp;
    const size_t CHUNK_SAMPLES = 30u * (size_t)ac->audio_rate;
    const size_t CHUNK_BYTES = CHUNK_SAMPLES * 4;
    const size_t PAD = 512;
    uint8_t *rawbuf = (uint8_t *)malloc(CHUNK_BYTES);
    float *cur = NULL;
    size_t cur_len = 0;
    float prev_tail[512];
    size_t prev_tail_len = 0;
    int rc;

    if (!spawn_pipe(argv, argc, NULL, &pp)) { free(rawbuf); return -1; }
    for (;;) {
        size_t got = read_exact(pp.rd_out, rawbuf, CHUNK_BYTES);
        size_t valid, nfloats;
        float *nxt;
        if (agv_cancelled(ac->hk)) {
            procpipe_kill(&pp);
            ac->cancelled = 1;
            break;
        }
        if (!got) break;
        valid = (got / 4) * 4;
        if (!valid) break;
        nfloats = valid / 4;
        nxt = (float *)malloc(nfloats * sizeof(float));
        memcpy(nxt, rawbuf, valid);
        if (cur) {
            size_t rh = nfloats < PAD ? nfloats : PAD;
            audio_flush(ac, cur, cur_len, prev_tail, prev_tail_len, nxt, rh);
            if (ac->cancelled) { free(nxt); break; }
            prev_tail_len = cur_len < PAD ? cur_len : PAD;
            memcpy(prev_tail, cur + cur_len - prev_tail_len, prev_tail_len * sizeof(float));
            free(cur);
        }
        cur = nxt;
        cur_len = nfloats;
        if (got < CHUNK_BYTES) break;
    }
    if (!ac->cancelled && cur)
        audio_flush(ac, cur, cur_len, prev_tail, prev_tail_len, NULL, 0);
    free(cur);
    free(rawbuf);
    rc = procpipe_finish(&pp);
    free(pp.errd.buf);
    return rc;
}

static wchar_t *widen_ascii(const char *s)
{
    wchar_t *r = (wchar_t *)malloc((strlen(s) + 1) * sizeof(wchar_t));
    size_t i;
    for (i = 0; s[i]; i++) r[i] = (wchar_t)(unsigned char)s[i];
    r[i] = 0;
    return r;
}

/* Returns 1 ok (pcm filled), 0 decode failed entirely (silence filled),
 * -1 cancelled. pcm buffer malloc'd by caller via out params. */
static int decode_and_normalize_audio(const wchar_t *ffmpeg,
                                      const wchar_t *video_path,
                                      double duration_sec,
                                      double volume_mult,
                                      double bass_boost_d,
                                      int sub_si, const wchar_t *tmp_sub_full,
                                      int voice_mode, const wchar_t *temp_dir,
                                      int audio_rate, const AgvHooks *hk,
                                      uint8_t **out_pcm, size_t *out_len)
{
    size_t total_samples = (size_t)ceil(duration_sec * (double)audio_rate);
    if (total_samples < 1) total_samples = 1;
    {
        int nyq_lp = (int)((double)audio_rate * 0.45);
        double punch_db;
        char af_chain[768];
        wchar_t spool_path[32768];
        AudioCtx ac;
        wchar_t *abs_v = make_absolute_w(video_path);
        int attempt;

        if (nyq_lp < 4800) nyq_lp = 4800;
        if (nyq_lp > 9200) nyq_lp = 9200;
        punch_db = rint(4.5 * (bass_boost_d > 0.0 ? bass_boost_d : 0.0) * 100.0) / 100.0;
        if (voice_mode) {
            _snprintf(af_chain, sizeof(af_chain),
                      "highpass=f=85,equalizer=f=2400:t=q:w=1.1:g=3.2,lowpass=f=%d,"
                      "compand=attacks=0.002:decays=0.06:points=-80/-80|-18/-18|-6/-10|0/-12:gain=3,"
                      "dynaudnorm=f=150:g=7:p=0.95:m=8.0:r=0.25:s=12.0:b=1", nyq_lp);
        } else if (punch_db > 0.05) {
            _snprintf(af_chain, sizeof(af_chain),
                      "highpass=f=38,equalizer=f=165:t=q:w=0.9:g=%.15g,"
                      "equalizer=f=5600:t=q:w=1.2:g=-6,lowpass=f=%d,lowpass=f=%d",
                      punch_db, nyq_lp, nyq_lp);
        } else {
            _snprintf(af_chain, sizeof(af_chain),
                      "highpass=f=85,equalizer=f=5600:t=q:w=1.2:g=-6,lowpass=f=%d,lowpass=f=%d",
                      nyq_lp, nyq_lp);
        }

        memset(&ac, 0, sizeof(ac));
        ac.hk = hk;
        ac.audio_rate = audio_rate;
        ac.bass_boost = (float)bass_boost_d;
        _snwprintf(spool_path, 32768, L"%s\\.agv_audio_%lu.tmp", temp_dir,
                 (unsigned long)GetCurrentProcessId());

        for (attempt = 0; attempt < 3; attempt++) {
            wchar_t *argv[40];
            wchar_t *af_w = widen_ascii(af_chain);
            wchar_t ratebuf[16];
            char maparg[32];
            int argc = 0, rc;
            swprintf(ratebuf, 16, L"%d", audio_rate);
            ac.spool = _wfopen(spool_path, L"wb");
            ac.n_total = 0;
            ac.active_rms.n = 0;
            ac.blk_peaks.n = 0;
            if (!ac.spool) { free(af_w); continue; }
            argv[argc++] = (wchar_t *)ffmpeg;
            if (attempt == 0) argv[argc++] = L"-y";
            argv[argc++] = L"-nostdin";
            argv[argc++] = L"-v";
            argv[argc++] = L"error";
            argv[argc++] = L"-i";
            argv[argc++] = abs_v;
            if (attempt == 0 && sub_si >= 0 && tmp_sub_full) {
                wchar_t *mw = widen_ascii(maparg);
                (void)mw;
                _snprintf(maparg, sizeof(maparg), "0:s:%d", sub_si);
                {
                    wchar_t *mw2 = widen_ascii(maparg);
                    argv[argc++] = L"-map";
                    argv[argc++] = mw2;
                    argv[argc++] = (wchar_t *)tmp_sub_full;
                    argv[argc++] = L"-map";
                    argv[argc++] = L"0:a:0";
                    /* mw/leak: argv strings freed after spawn below via list */
                }
            }
            argv[argc++] = L"-vn";
            if (attempt < 2) {
                argv[argc++] = L"-af";
                argv[argc++] = af_w;
            }
            argv[argc++] = L"-ac";
            argv[argc++] = L"1";
            argv[argc++] = L"-ar";
            argv[argc++] = ratebuf;
            argv[argc++] = L"-f";
            argv[argc++] = L"f32le";
            argv[argc++] = L"-";
            rc = audio_stream_attempt(&ac, argv, argc);
            /* free widened map arg if allocated */
            if (attempt == 0 && sub_si >= 0 && tmp_sub_full) {
                /* find map arg pointer in argv (after -map) and free */
                int q;
                for (q = 0; q + 1 < argc; q++)
                    if (!wcscmp(argv[q], L"-map")) { free(argv[q + 1]); break; }
            }
            if (ac.spool) { fclose(ac.spool); ac.spool = NULL; }
            free(af_w);
            if (ac.cancelled) {
                free(ac.active_rms.v);
                free(ac.blk_peaks.v);
                free(abs_v);
                DeleteFileW(spool_path);
                return -1;
            }
            if (rc == 0 && ac.n_total > 0) break;
            if (attempt == 2) {
                /* total failure: silence */
                free(ac.active_rms.v);
                free(ac.blk_peaks.v);
                free(abs_v);
                DeleteFileW(spool_path);
                *out_pcm = (uint8_t *)calloc(total_samples ? total_samples : 1, 1);
                *out_len = total_samples;
                return 0;
            }
        }
        free(abs_v);

        /* gain stage */
        {
            double ref_rms, p95_rms, p90_peak, target_rms, gain, max_p95;
            FILE *sp = _wfopen(spool_path, L"rb");
            uint8_t *outpcm = (uint8_t *)calloc(ac.n_total ? ac.n_total : 1, 1);
            size_t write_off = 0;
            const size_t CHUNK_SAMPLES = 30u * (size_t)audio_rate;
            AgvPcg64 rng;
            float gainf;

            ref_rms = ac.active_rms.n ? agv_percentile_f32(ac.active_rms.v, ac.active_rms.n, voice_mode ? 65.0 : 60.0) : 0.08;
            p95_rms = ac.active_rms.n ? agv_percentile_f32(ac.active_rms.v, ac.active_rms.n, 95.0) : ref_rms * 1.35;
            p90_peak = ac.blk_peaks.n ? agv_percentile_f32(ac.blk_peaks.v, ac.blk_peaks.n, 90.0) : p95_rms * 3.8;
            target_rms = (voice_mode ? 0.15 : 0.13) * volume_mult;
            {
                double denom = ref_rms > 0.004 ? ref_rms : 0.004;
                double g = target_rms / denom;
                double lo = 0.50 * volume_mult, hi = 8.0 * volume_mult;
                gain = g < lo ? lo : (g > hi ? hi : g);
            }
            max_p95 = (voice_mode ? 0.24 : 0.22) * volume_mult;
            if (p95_rms > 0.004 && p95_rms * gain > max_p95) {
                double g2 = max_p95 / p95_rms;
                double lo = 0.50 * volume_mult;
                gain = g2 > lo ? g2 : lo;
            }
            if (p90_peak > 0.01 && p90_peak * gain > 0.84 * volume_mult) {
                double g3 = (0.84 * volume_mult) / p90_peak;
                if (g3 < gain) gain = g3;
            }
            gainf = (float)gain;
            agv_pcg64_seed(&rng);

            if (sp) {
                float *seg = (float *)malloc(CHUNK_SAMPLES * sizeof(float));
                float *da = (float *)malloc(CHUNK_SAMPLES * sizeof(float));
                float *dbb = (float *)malloc(CHUNK_SAMPLES * sizeof(float));
                while (write_off < ac.n_total) {
                    size_t want = CHUNK_SAMPLES;
                    size_t gotf, i2;
                    if (write_off + want > ac.n_total) want = ac.n_total - write_off;
                    gotf = fread(seg, sizeof(float), want, sp);
                    if (!gotf) break;
                    for (i2 = 0; i2 < gotf; i2++) da[i2] = agv_pcg64_random_f32(&rng);
                    for (i2 = 0; i2 < gotf; i2++) dbb[i2] = agv_pcg64_random_f32(&rng);
                    for (i2 = 0; i2 < gotf; i2++) {
                        float y = seg[i2] * gainf;
                        float v;
                        if (y > 0.85f) y = 0.85f + 0.14f * tanhf((y - 0.85f) / 0.14f);
                        else if (y < -0.85f) y = -0.85f - 0.14f * tanhf((-y - 0.85f) / 0.14f);
                        v = rintf(y * 127.0f + (da[i2] - dbb[i2]) * 0.5f);
                        if (v > 127.0f) v = 127.0f;
                        if (v < -127.0f) v = -127.0f;
                        outpcm[write_off + i2] = (uint8_t)(int8_t)v;
                    }
                    write_off += gotf;
                }
                free(seg); free(da); free(dbb);
                fclose(sp);
            }
            DeleteFileW(spool_path);
            free(ac.active_rms.v);
            free(ac.blk_peaks.v);
            *out_pcm = outpcm;
            *out_len = ac.n_total;
            return 1;
        }
    }
}

/* ---------------- AGV container + ROM assembly ---------------- */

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

typedef struct {
    uint8_t *data;
    uint32_t len;
} Blob;

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

typedef struct {
    uint32_t hdr_total;
    uint32_t audio_offset;
    uint32_t needed_audio;
    uint32_t total_size;
} AgvLayout;

static void agv_layout_compute(int total_frames, const Blob *blobs,
                               double fps, int audio_rate, uint32_t base_offset,
                               AgvLayout *lay)
{
    uint32_t hdr_bytes = (uint32_t)(10 + total_frames) * 4;
    uint32_t pad_hdr = (16 - (hdr_bytes % 16)) % 16;
    uint32_t cur = base_offset + hdr_bytes + pad_hdr;
    int f;
    for (f = 0; f < total_frames; f++) cur += blobs[f].len;
    cur += (16 - (cur % 16)) % 16;
    lay->hdr_total = hdr_bytes + pad_hdr;
    lay->audio_offset = cur;
    {
        double need = ceil(((double)total_frames * (double)audio_rate) / fps);
        int64_t v = (int64_t)need + 4096 + 15;
        v &= ~15LL;
        lay->needed_audio = (uint32_t)v;
    }
    lay->total_size = (lay->audio_offset - base_offset) + lay->needed_audio;
}

static void agv_fill_header(uint8_t *hdrbuf, const Blob *blobs, const uint8_t *is_kf,
                            int total_frames, double fps, int audio_rate,
                            uint32_t base_offset, const AgvLayout *lay)
{
    int vpf = (int)rint(60.0 / fps);
    int kf_int = (int)fps;
    int seek15 = 15 * (int)fps;
    int seek30 = 30 * (int)fps;
    int audio_step = (int)rint((double)audio_rate / 60.0);
    uint32_t timer0_reload;
    uint32_t cur;
    int f;
    if (vpf < 1) vpf = 1;
    if (kf_int < 1) kf_int = 1;
    if (audio_step < 32) audio_step = 32;
    timer0_reload = (uint32_t)((65536 - (int)rint(16777216.0 / (double)audio_rate)) & 0xFFFF);
    put_le32(hdrbuf + 0, 0x31564741u);
    put_le32(hdrbuf + 4, (uint32_t)total_frames);
    put_le32(hdrbuf + 8, (uint32_t)vpf);
    put_le32(hdrbuf + 12, (uint32_t)audio_rate);
    put_le32(hdrbuf + 16, (uint32_t)audio_step);
    put_le32(hdrbuf + 20, lay->audio_offset);
    put_le32(hdrbuf + 24, (uint32_t)kf_int);
    put_le32(hdrbuf + 28, (uint32_t)seek15);
    put_le32(hdrbuf + 32, (uint32_t)seek30);
    put_le32(hdrbuf + 36, timer0_reload);
    cur = base_offset + lay->hdr_total;
    for (f = 0; f < total_frames; f++) {
        uint32_t flag = is_kf[f] ? 0x80000000u : 0;
        put_le32(hdrbuf + 40 + (size_t)f * 4, (cur | flag) & 0xFFFFFFFFu);
        cur += blobs[f].len;
    }
}

static uint64_t agv_write_container_file(const wchar_t *out_path,
                                         const Blob *blobs, const uint8_t *is_kf,
                                         int nframes, const uint8_t *pcm,
                                         size_t pcm_len, double fps, int audio_rate)
{
    AgvLayout lay;
    HANDLE h;
    uint8_t *hdrbuf;
    int f, ok = 1;
    agv_layout_compute(nframes, blobs, fps, audio_rate, 0, &lay);
    hdrbuf = (uint8_t *)calloc(lay.hdr_total, 1);
    agv_fill_header(hdrbuf, blobs, is_kf, nframes, fps, audio_rate, 0, &lay);
    h = CreateFileW(out_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { free(hdrbuf); return 0; }
    ok = write_all(h, hdrbuf, lay.hdr_total);
    free(hdrbuf);
    for (f = 0; ok && f < nframes; f++)
        ok = write_all(h, blobs[f].data, blobs[f].len);
    if (ok) {
        uint32_t written = lay.hdr_total;
        int i;
        for (i = 0; i < nframes; i++) written += blobs[i].len;
        while (written < lay.audio_offset && ok) {
            static const uint8_t zeros[16] = {0};
            uint32_t chunk = lay.audio_offset - written;
            if (chunk > 16) chunk = 16;
            ok = write_all(h, zeros, chunk);
            written += chunk;
        }
    }
    if (ok) {
        uint8_t *tail = (uint8_t *)calloc(lay.needed_audio ? lay.needed_audio : 1, 1);
        size_t copy_len = pcm_len < lay.needed_audio ? pcm_len : lay.needed_audio;
        if (copy_len && pcm) memcpy(tail, pcm, copy_len);
        if (lay.needed_audio >= 16) memcpy(tail + lay.needed_audio - 16, "ARV45OK!", 8);
        ok = write_all(h, tail, lay.needed_audio);
        free(tail);
    }
    CloseHandle(h);
    if (!ok) { DeleteFileW(out_path); return 0; }
    return (uint64_t)lay.audio_offset + lay.needed_audio;
}

static uint8_t *agv_assemble_container(const Blob *blobs, const uint8_t *is_kf,
                                       int nframes, const uint8_t *pcm,
                                       size_t pcm_len, double fps, int audio_rate,
                                       uint32_t base_offset, size_t *out_len)
{
    AgvLayout lay;
    uint8_t *out;
    uint32_t pos;
    size_t copy_len;
    int f;
    agv_layout_compute(nframes, blobs, fps, audio_rate, base_offset, &lay);
    out = (uint8_t *)calloc(lay.total_size ? lay.total_size : 1, 1);
    if (!out) return NULL;
    agv_fill_header(out, blobs, is_kf, nframes, fps, audio_rate, base_offset, &lay);
    pos = lay.hdr_total;
    for (f = 0; f < nframes; f++) {
        memcpy(out + pos, blobs[f].data, blobs[f].len);
        pos += blobs[f].len;
    }
    copy_len = pcm_len < lay.needed_audio ? pcm_len : lay.needed_audio;
    if (copy_len && pcm)
        memcpy(out + (lay.audio_offset - base_offset), pcm, copy_len);
    if (lay.total_size >= 16)
        memcpy(out + lay.total_size - 16, "ARV45OK!", 8);
    *out_len = lay.total_size;
    return out;
}

/* standalone .gba ROM: player stub + AGV payload (base = stub length).
 * NOTE: upstream Python crashes here (stale 8192-byte stub assert);
 * the C port uses the actual stub length as the payload base. */
static uint8_t *agv_assemble_gba_rom(const Blob *blobs, const uint8_t *is_kf,
                                     int nframes, const uint8_t *pcm, size_t pcm_len,
                                     double fps, int audio_rate,
                                     const wchar_t *title_str,
                                     const uint8_t *stub, size_t stub_len,
                                     size_t *out_len)
{
    uint8_t *s;
    uint8_t *payload;
    size_t plen = 0, total;
    uint8_t *rom;
    int chk = 0, i;
    size_t t;
    if (!stub || stub_len < 0xBE) return NULL;
    s = (uint8_t *)malloc(stub_len);
    if (!s) return NULL;
    memcpy(s, stub, stub_len);
    {
        size_t tlen = wcslen(title_str);
        if (tlen > 12) tlen = 12;
        for (t = 0; t < 12; t++) {
            uint8_t b;
            if (t >= tlen) {
                b = ' ';
            } else {
                wchar_t up = (wchar_t)towupper(title_str[t]);
                b = up < 128 ? (uint8_t)up : (uint8_t)'?';
            }
            s[0xA0 + t] = b;
        }
    }
    for (i = 0xA0; i < 0xBD; i++) chk = (chk - s[i]) & 0xFF;
    s[0xBD] = (uint8_t)((chk - 0x19) & 0xFF);

    payload = agv_assemble_container(blobs, is_kf, nframes, pcm, pcm_len,
                                     fps, audio_rate, (uint32_t)stub_len, &plen);
    if (!payload) { free(s); return NULL; }
    total = stub_len + plen;
    if (total < 262160) total = 262160;
    rom = (uint8_t *)calloc(total, 1);
    if (!rom) { free(s); free(payload); return NULL; }
    memcpy(rom, s, stub_len);
    memcpy(rom + stub_len, payload, plen);
    free(s);
    free(payload);
    *out_len = total;
    return rom;
}

/* ---------------- video filter string ---------------- */
/* Returns malloc'd narrow filter string (ASCII), mirroring
 * build_video_filter byte-for-byte. */
static char *agv_build_video_filter(const wchar_t *staged_sub_name,
                                    int letterbox, double contrast, double saturation,
                                    int disp_w, int disp_h, int vertical)
{
    CB w = {0};
    char eq_str[96];
    char subnarrow[512];
    if (vertical) {
        int tw = disp_w;
        disp_w = disp_h;
        disp_h = tw;
        cb_puts(&w, "transpose=2,");
    }
    if (disp_w && disp_h) {
        char tmp[64];
        _snprintf(tmp, sizeof(tmp), "scale=%d:%d:flags=lanczos,setsar=1,", disp_w, disp_h);
        cb_puts(&w, tmp);
    } else {
        cb_puts(&w, "scale='trunc(iw*max(1,if(gt(sar,0.01),sar,1))/2)*2':"
                    "'trunc(ih/min(1,if(gt(sar,0.01),sar,1))/2)*2',setsar=1,");
    }
    _snprintf(eq_str, sizeof(eq_str), "eq=contrast=%.2f:saturation=%.2f", contrast, saturation);
    if (staged_sub_name && staged_sub_name[0]) {
        size_t q;
        for (q = 0; staged_sub_name[q] && q < sizeof(subnarrow) - 1; q++)
            subnarrow[q] = (char)(staged_sub_name[q] < 128 ? staged_sub_name[q] : (wchar_t)'?');
        subnarrow[q] = 0;
        if (letterbox)
            cb_puts(&w, "scale=480:320:force_original_aspect_ratio=decrease:flags=lanczos,"
                        "pad=480:320:(ow-iw)/2:(oh-ih)/2:black,");
        else
            cb_puts(&w, "scale=480:320:force_original_aspect_ratio=increase:flags=lanczos,"
                        "crop=480:320,");
        cb_puts(&w, eq_str);
        cb_puts(&w, ",subtitles=");
        cb_puts(&w, subnarrow);
        cb_puts(&w, ",scale=240:160:flags=area");
    } else {
        if (letterbox)
            cb_puts(&w, "scale=240:160:force_original_aspect_ratio=decrease:flags=lanczos,"
                        "pad=240:160:(ow-iw)/2:(oh-ih)/2:black,");
        else
            cb_puts(&w, "scale=240:160:force_original_aspect_ratio=increase:flags=lanczos,"
                        "crop=240:160,");
        cb_puts(&w, eq_str);
    }
    return cb_done(&w);
}

/* ---------------- frame streaming ---------------- */

typedef struct {
    Blob *blobs;
    uint8_t *is_kf;
    int n, cap;
} BlobList;

static void bloblist_push(BlobList *bl, uint8_t *data, uint32_t len, int is_kf)
{
    if (bl->n == bl->cap) {
        bl->cap = bl->cap ? bl->cap * 2 : 1024;
        bl->blobs = (Blob *)realloc(bl->blobs, bl->cap * sizeof(Blob));
        bl->is_kf = (uint8_t *)realloc(bl->is_kf, bl->cap);
    }
    bl->blobs[bl->n].data = data;
    bl->blobs[bl->n].len = len;
    bl->is_kf[bl->n] = (uint8_t)is_kf;
    bl->n++;
}

static void bloblist_free(BlobList *bl)
{
    int i;
    for (i = 0; i < bl->n; i++) free(bl->blobs[i].data);
    free(bl->blobs);
    free(bl->is_kf);
    bl->blobs = NULL; bl->is_kf = NULL; bl->n = bl->cap = 0;
}

static int64_t llround_bankers(double x) { return (int64_t)rint(x); }

/* returns 1 ok, 0 zero frames/error, -1 cancelled */
static int stream_and_encode_frames(wchar_t **cmd, int argc,
                                    const wchar_t *cwd_dir,
                                    int n_frames_est, int fps_int,
                                    int64_t target_bpf, int64_t max_rom_video_bytes,
                                    int skip_t, int solid_t, int m2_t,
                                    double t0_sec, int part_audio_bytes,
                                    const AgvHooks *hk, BlobList *out,
                                    int64_t *out_used, char **err_txt)
{
    ProcPipe pp;
    const size_t frame_len = 240u * 160u * 3u;
    uint8_t *raw = (uint8_t *)malloc(frame_len);
    uint8_t *prev_cells = (uint8_t *)calloc(2400 * 48, 1);
    uint8_t *encbuf = (uint8_t *)malloc(40000);
    int64_t used = 0;
    int f_idx = 0;
    int kf_int = fps_int < 1 ? 1 : fps_int;
    int result = 1;

    memset(out, 0, sizeof(*out));
    if (!spawn_pipe(cmd, argc, cwd_dir, &pp)) { free(raw); free(prev_cells); free(encbuf); return 0; }

    for (;;) {
        size_t got = read_exact(pp.rd_out, raw, frame_len);
        int is_kf;
        int64_t total_target, rem_frames, rem_kfs, min_floor_bpf;
        int64_t rem_budget, hard_rem_bpf, kf_mult_x10, kf_hard_cap, p_hard_cap;
        double base_p_bpf;
        int max_f_bytes, eff_solid_t, eff_m2_t;
        int blob_len;
        if (!got) break;
        if (got < frame_len) break;
        if (agv_cancelled(hk)) { procpipe_kill(&pp); result = -1; break; }

        is_kf = (f_idx % kf_int == 0);
        total_target = max_rom_video_bytes;
        {
            int64_t est = llround_bankers((double)n_frames_est * (double)target_bpf);
            if (est < total_target) total_target = est;
        }
        rem_frames = n_frames_est - f_idx;
        if (rem_frames < 1) rem_frames = 1;
        rem_kfs = (int64_t)ceil((double)rem_frames / (double)kf_int);
        {
            double rem_units = (double)rem_frames + (double)rem_kfs * 3.0;
            min_floor_bpf = llround_bankers((double)target_bpf * 0.78);
            if (min_floor_bpf < 700) min_floor_bpf = 700;
            rem_budget = rem_frames * min_floor_bpf;
            if (total_target - used > rem_budget) rem_budget = total_target - used;
            base_p_bpf = (double)rem_budget / rem_units;
        }
        hard_rem_bpf = (max_rom_video_bytes - used) / rem_frames;
        if (hard_rem_bpf < 620) hard_rem_bpf = 620;
        kf_mult_x10 = (f_idx == 0) ? 54 : 44;
        kf_hard_cap = (int64_t)((double)hard_rem_bpf * ((double)kf_mult_x10 / 10.0));
        if (kf_hard_cap < 4000) kf_hard_cap = 4000;
        {
            int64_t denom = kf_int - 1;
            int64_t numer = hard_rem_bpf * kf_int - (kf_hard_cap < 11500 ? kf_hard_cap : 11500);
            if (denom < 1) denom = 1;
            p_hard_cap = numer / denom;
            if (p_hard_cap < 850) p_hard_cap = 850;
        }
        if (is_kf) {
            if (f_idx == 0) {
                max_f_bytes = 29400;
            } else {
                int64_t v = llround_bankers(base_p_bpf * 4.4);
                if (v < 3200) v = 3200;
                if (v > kf_hard_cap) v = kf_hard_cap;
                max_f_bytes = v > 28800 ? 28800 : (int)v;
            }
        } else {
            int64_t v = llround_bankers(base_p_bpf * 1.15);
            if (v > p_hard_cap) v = p_hard_cap;
            if (v < 750) v = 750;
            max_f_bytes = v > 26000 ? 26000 : (int)v;
        }
        eff_solid_t = (f_idx == 0) ? 1 : solid_t;
        eff_m2_t = (f_idx == 0) ? (m2_t < 3 ? m2_t : 3) : m2_t;

        blob_len = agv_encode_frame(raw, prev_cells, is_kf, skip_t,
                                    eff_solid_t, eff_m2_t, max_f_bytes, encbuf);
        {
            uint8_t *copy = (uint8_t *)malloc(blob_len ? blob_len : 1);
            memcpy(copy, encbuf, blob_len);
            bloblist_push(out, copy, (uint32_t)blob_len, is_kf);
        }
        used += blob_len;
        f_idx++;

        if (fps_int >= 1 && (f_idx % (fps_int * 2)) == 0) {
            double elapsed = ((double)clock() / (double)CLOCKS_PER_SEC) - t0_sec;
            double pct = ((double)f_idx / (double)n_frames_est) * 100.0;
            double cur_mb = (double)(used + part_audio_bytes) / (1024.0 * 1024.0);
            double speed_x;
            wchar_t status[256];
            if (elapsed < 0.01) elapsed = 0.01;
            if (pct > 99.9) pct = 99.9;
            speed_x = ((double)f_idx / (double)fps_int) / elapsed;
            swprintf(status, 256, L"\r    Frame %d/%d (%5.1f%%) - %6.2f MiB - %4.1f x realtime   ",
                     f_idx, n_frames_est, pct, cur_mb, speed_x);
            if (hk->prog_fn) {
                int fp = n_frames_est ? (int)((int64_t)f_idx * 1000 / n_frames_est) : 0;
                int overall = hk->batch_count > 0
                    ? (hk->batch_index * 1000 + fp) / hk->batch_count : fp;
                hk->prog_fn(hk->prog_ctx, overall, status);
            }
        }
    }
    {
        int rc = procpipe_finish(&pp);
        (void)rc;
    }
    if (err_txt) {
        *err_txt = (char *)malloc(pp.errd.len + 1);
        if (pp.errd.len) memcpy(*err_txt, pp.errd.buf, pp.errd.len);
        (*err_txt)[pp.errd.len] = 0;
    }
    free(pp.errd.buf);
    free(raw);
    free(prev_cells);
    free(encbuf);
    *out_used = used;
    return result;
}

/* ---------------- encode single ---------------- */

static int has_arv45_marker(const wchar_t *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER sz;
    int found = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart >= 32) {
        uint8_t buf[32];
        DWORD got = 0;
        LARGE_INTEGER off;
        off.QuadPart = sz.QuadPart - 32;
        SetFilePointerEx(h, off, NULL, FILE_BEGIN);
        if (ReadFile(h, buf, 32, &got, NULL) && got >= 8)
            found = find_bytes((const char *)buf, got, "ARV45OK!") >= 0;
    }
    CloseHandle(h);
    return found;
}


static wchar_t *resolve_base_name_w(const wchar_t *abs_video,
                                    const wchar_t *out_dir,
                                    const wchar_t *group_first_abs,
                                    int group_count)
{
    const wchar_t *bn = base_name_w(abs_video);
    const wchar_t *dot = wcsrchr(bn, L'.');
    size_t stem_len = dot ? (size_t)(dot - bn) : wcslen(bn);
    wchar_t *stem = wcsdup_range(bn, stem_len);
    const wchar_t *ext_src = dot ? dot + 1 : L"VID";
    wchar_t ext_tag[16];
    size_t q, el = wcslen(ext_src);
    WStr tw;
    wchar_t *tagged_name, *tagged_agv, *tagged_gba, *plain_agv, *plain_gba;
    wchar_t *result;

    if (group_count <= 1) return stem;
    if (el > 15) el = 15;
    for (q = 0; q < el; q++) ext_tag[q] = (wchar_t)towupper(ext_src[q]);
    ext_tag[q] = 0;
    if (!q) wcscpy(ext_tag, L"VID");

    wstr_init(&tw);
    wstr_cat(&tw, stem); wstr_cat(&tw, L" ("); wstr_cat(&tw, ext_tag); wstr_cat(&tw, L")");
    tagged_name = tw.buf;
    {
        WStr w2;
        wstr_init(&w2); wstr_cat(&w2, out_dir); wstr_cat(&w2, L"\\"); wstr_cat(&w2, tagged_name); wstr_cat(&w2, L".agv");
        tagged_agv = w2.buf;
        wstr_init(&w2); wstr_cat(&w2, out_dir); wstr_cat(&w2, L"\\"); wstr_cat(&w2, tagged_name); wstr_cat(&w2, L".gba");
        tagged_gba = w2.buf;
        wstr_init(&w2); wstr_cat(&w2, out_dir); wstr_cat(&w2, L"\\"); wstr_cat(&w2, stem); wstr_cat(&w2, L".agv");
        plain_agv = w2.buf;
        wstr_init(&w2); wstr_cat(&w2, out_dir); wstr_cat(&w2, L"\\"); wstr_cat(&w2, stem); wstr_cat(&w2, L".gba");
        plain_gba = w2.buf;
    }
    if (file_exists_w(tagged_agv) || file_exists_w(tagged_gba)) {
        result = tagged_name;
        free(stem);
    } else if ((file_exists_w(plain_agv) || file_exists_w(plain_gba)) &&
               group_first_abs && wcscmp(group_first_abs, abs_video) == 0) {
        result = stem;
        free(tagged_name);
    } else {
        result = tagged_name;
        free(stem);
    }
    free(tagged_agv); free(tagged_gba); free(plain_agv); free(plain_gba);
    return result;
}

/* returns 1 ok (incl. skip), 0 fail, -1 cancelled */
static int encode_single_video_file(const wchar_t *video_path,
                                    const wchar_t *out_dir,
                                    const AgvOptions *opt,
                                    const wchar_t *explicit_sub,
                                    const wchar_t *stem_group_first,
                                    int stem_group_count,
                                    const AgvHooks *hk)
{
    wchar_t *abs_video = make_absolute_w(video_path);
    wchar_t *base_name;
    int want_agv = (opt->format == 0 || opt->format == 2);
    int want_gba = (opt->format == 1 || opt->format == 2);
    WStr wp;
    wchar_t *out_agv_path, *out_gba_path;
    double t0 = (double)clock() / (double)CLOCKS_PER_SEC;
    VideoInfo info;
    double dur;
    int fps, n_frames_est;
    double user_kbps;
    wchar_t *ext_sub = NULL;
    int has_emb_subs = 0;
    wchar_t tmpname[64], tmprawname[64];
    wchar_t *tmp_sub_full, *tmp_extract_srt;
    wchar_t *staged_sub_name = NULL;
    wchar_t *staged_sub_full = NULL;
    uint8_t *pcm = NULL;
    size_t pcm_len = 0;
    int result = 0;
    BlobList blobs;
    char *err_txt = NULL;
    int64_t used_video = 0;

    memset(&blobs, 0, sizeof(blobs));
    mkdirs_w(out_dir);

    base_name = resolve_base_name_w(abs_video, out_dir, stem_group_first, stem_group_count);

    wstr_init(&wp); wstr_cat(&wp, out_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, base_name); wstr_cat(&wp, L".agv");
    out_agv_path = wp.buf;
    wstr_init(&wp); wstr_cat(&wp, out_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, base_name); wstr_cat(&wp, L".gba");
    out_gba_path = wp.buf;

    probe_video(abs_video, opt->ar, hk->ffmpeg, &info);
    dur = info.duration;

    if (want_agv && !want_gba && !opt->overwrite) {
        int64_t sz = file_size_w(out_agv_path);
        if (sz > 1024) {
            if (info.is_anamorphic && !has_arv45_marker(out_agv_path)) {
                agv_logf(hk, L"  [AUTO-FIX AR] Re-encoding anamorphic video %s (%dx%d%s)...",
                         base_name, info.width, info.height, info.ar_note);
            } else {
                agv_logf(hk, L"  [SKIP] %s.agv already exists (%.2f MiB). Use --overwrite to re-encode.",
                         base_name, (double)sz / (1024.0 * 1024.0));
                free_video_info(&info);
                free(abs_video); free(base_name); free(out_agv_path); free(out_gba_path);
                return 1;
            }
        }
    }
    if (want_gba && !want_agv && !opt->overwrite) {
        int64_t sz = file_size_w(out_gba_path);
        if (sz > 1024) {
            if (info.is_anamorphic && !has_arv45_marker(out_gba_path)) {
                agv_logf(hk, L"  [AUTO-FIX AR] Re-encoding anamorphic video %s (%dx%d%s)...",
                         base_name, info.width, info.height, info.ar_note);
            } else {
                agv_logf(hk, L"  [SKIP] %s.gba already exists (%.2f MiB). Use --overwrite to re-encode.",
                         base_name, (double)sz / (1024.0 * 1024.0));
                free_video_info(&info);
                free(abs_video); free(base_name); free(out_agv_path); free(out_gba_path);
                return 1;
            }
        }
    }

    fps = choose_smart_fps(info.fps, opt->fps, opt->fps > 0);
    user_kbps = choose_smart_kbps(opt->kbps, opt->kbps > 0);
    n_frames_est = (int)rint(dur * (double)fps);
    if (n_frames_est < 1) n_frames_est = 1;

    if (!opt->no_subs)
        ext_sub = find_external_subtitle_w(abs_video, explicit_sub ? explicit_sub : opt->subs);
    has_emb_subs = (!opt->no_subs && !ext_sub && info.nsubs > 0);

    swprintf(tmpname, 64, L"_gba_sub_tmp_%lu.ass", (unsigned long)GetCurrentProcessId());
    swprintf(tmprawname, 64, L"_gba_sub_raw_%lu.srt", (unsigned long)GetCurrentProcessId());
    wstr_init(&wp); wstr_cat(&wp, out_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, tmpname);
    tmp_sub_full = wp.buf;
    wstr_init(&wp); wstr_cat(&wp, out_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, tmprawname);
    tmp_extract_srt = wp.buf;

    {
        wchar_t sub_note[1024];
        if (ext_sub)
            _snwprintf(sub_note, 1024, L" + external subs (%s)", base_name_w(ext_sub));
        else if (has_emb_subs)
            swprintf(sub_note, 1024, L" + embedded subs (%d track(s))", info.nsubs);
        else
            sub_note[0] = 0;
        agv_logf(hk, L"\n[ENCODE] %s (%.1f min, %dx%d%s -> 240x160 @ %d fps, %.0f kbps)%s",
                 base_name_w(abs_video), dur / 60.0, info.width, info.height,
                 info.ar_note, fps, user_kbps, sub_note);
    }

    {
        int chosen_sub_idx = 0;
        int sub_si = -1;
        if (has_emb_subs) {
            const SubStream *s_meta;
            chosen_sub_idx = choose_embedded_subtitle_index_n(&info, opt->sub_lang);
            s_meta = &info.subs[0];
            {
                int q;
                for (q = 0; q < info.nsubs; q++)
                    if (info.subs[q].sub_idx == chosen_sub_idx) { s_meta = &info.subs[q]; break; }
            }
            agv_logf(hk, L"  [Sub] Selected embedded track #%d/%d (0:s:%d, lang=%S%s%S%s)",
                     chosen_sub_idx + 1, info.nsubs, chosen_sub_idx,
                     s_meta ? s_meta->lang : "und",
                     (s_meta && s_meta->display_title && s_meta->display_title[0]) ? L", title='" : L"",
                     (s_meta && s_meta->display_title) ? s_meta->display_title : "",
                     (s_meta && s_meta->display_title && s_meta->display_title[0]) ? L"'" : L"");
        }
        if (has_emb_subs && info.has_audio) sub_si = chosen_sub_idx;

        {
            wchar_t ratebuf[32];
            fmt_commas(opt->audio_rate, ratebuf, sizeof(ratebuf) / sizeof(wchar_t));
            agv_logf(hk, L"  [1/3] Decoding & de-essing %s Hz DirectSound audio (%s%s)...",
                     ratebuf,
                     info.is_surround_51 ? L"5.1 Surround Leveler" : L"Linear Stereo/Mono PCM",
                     opt->voice ? L" + Voice Compression" : L"");
        }

        if (info.has_audio) {
            int arc = decode_and_normalize_audio(hk->ffmpeg, abs_video, dur,
                                                 opt->volume, opt->bass_boost,
                                                 sub_si, tmp_sub_full,
                                                 opt->voice, out_dir,
                                                 opt->audio_rate, hk,
                                                 &pcm, &pcm_len);
            if (arc < 0) {
                result = -1;
                goto done;
            }
        } else {
            pcm = (uint8_t *)calloc(1, 1);
            pcm_len = 0;
        }

        if (!opt->no_subs) {
            int already_ext = (sub_si >= 0 && file_size_w(tmp_sub_full) > 32);
            staged_sub_name = stage_clean_subtitle(abs_video, &info, ext_sub,
                                                   out_dir, opt, already_ext, hk);
            if (staged_sub_name) {
                wstr_init(&wp); wstr_cat(&wp, out_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, staged_sub_name);
                staged_sub_full = wp.buf;
            }
        }
        if (pcm_len >= (size_t)opt->audio_rate) {
            double audio_dur = (double)pcm_len / (double)opt->audio_rate;
            if (fabs(audio_dur - dur) > 1.5 || dur <= 10.5) {
                if (audio_dur > dur) dur = audio_dur;
                n_frames_est = (int)rint(dur * (double)fps);
                if (n_frames_est < 1) n_frames_est = 1;
            }
        }
        {
            int64_t part_audio_bytes = (int64_t)ceil(((double)n_frames_est * (double)opt->audio_rate) / (double)fps) + 4096;
            int64_t max_container = (want_gba && !want_agv)
                ? (int64_t)(opt->max_rom_mb * 1024.0 * 1024.0)
                : (int64_t)(1980 * 1024 * 1024);
            int64_t max_rom_video = max_container - part_audio_bytes - 65536;
            int64_t hard_cap_bpf, user_target_bpf, target_bpf;
            int skip_t, solid_t, m2_t;
            char *vf_str;
            wchar_t *vf_w;
            wchar_t fpsbuf[16];
            const wchar_t *fflags_val = L"+genpts";
            const wchar_t *ext_low = base_name_w(abs_video);
            wchar_t *cmd[32];
            int argc2 = 0;

            if (max_rom_video < 512 * 1024) max_rom_video = 512 * 1024;
            hard_cap_bpf = max_rom_video / n_frames_est;
            if (hard_cap_bpf < 620) hard_cap_bpf = 620;
            user_target_bpf = 400 + llround_bankers((user_kbps * 950.0) / (double)fps);
            target_bpf = user_target_bpf < hard_cap_bpf ? user_target_bpf : hard_cap_bpf;

            skip_t = user_kbps >= 1200 ? 3 : (user_kbps >= 75 ? 5 : (user_kbps >= 52 ? 6 : (user_kbps >= 38 ? 8 : 10)));
            solid_t = user_kbps >= 1200 ? 2 : (user_kbps >= 75 ? 4 : (user_kbps >= 52 ? 5 : 6));
            m2_t = user_kbps >= 1200 ? 5 : (user_kbps >= 75 ? 9 : (user_kbps >= 52 ? 11 : (user_kbps >= 38 ? 13 : 15)));

            {
                static const wchar_t *mpg_exts[] = {
                    L".mpg", L".mpeg", L".mpe", L".mpv", L".m2v", L".m1v", L".mp2v",
                    L".vob", L".evo", L".ts", L".mts", L".m2ts", L".avi", NULL
                };
                int q;
                for (q = 0; mpg_exts[q]; q++)
                    if (has_suffix_w(ext_low, mpg_exts[q])) fflags_val = L"+genpts+igndts";
            }

            vf_str = agv_build_video_filter(staged_sub_name, opt->letterbox,
                                            opt->contrast, opt->saturation,
                                            info.disp_w, info.disp_h, opt->vertical);
            vf_w = widen_ascii(vf_str);
            swprintf(fpsbuf, 16, L"%d", fps);
            agv_logf(hk, L"  [2/3] Streaming & encoding 240x160 AGV1 video frames...");
            cmd[argc2++] = (wchar_t *)hk->ffmpeg;
            cmd[argc2++] = L"-nostdin";
            cmd[argc2++] = L"-v";
            cmd[argc2++] = L"error";
            cmd[argc2++] = L"-fflags";
            cmd[argc2++] = (wchar_t *)fflags_val;
            cmd[argc2++] = L"-i";
            cmd[argc2++] = abs_video;
            cmd[argc2++] = L"-vf";
            cmd[argc2++] = vf_w;
            cmd[argc2++] = L"-r";
            cmd[argc2++] = fpsbuf;
            cmd[argc2++] = L"-f";
            cmd[argc2++] = L"rawvideo";
            cmd[argc2++] = L"-pix_fmt";
            cmd[argc2++] = L"rgb24";
            cmd[argc2++] = L"-";

            {
                int src_rc = stream_and_encode_frames(cmd, argc2, out_dir, n_frames_est,
                                                      fps, target_bpf, max_rom_video,
                                                      skip_t, solid_t, m2_t, t0,
                                                      (int)part_audio_bytes, hk,
                                                      &blobs, &used_video, &err_txt);
                if (src_rc < 0) { result = -1; free(vf_w); free(vf_str); goto done; }
            }
            free(vf_w);
            free(vf_str);

            if (blobs.n == 0 && staged_sub_name) {
                char *vf2;
                wchar_t *vf2w;
                int q, vfpos = -1;
                agv_logf(hk, L"\n  [INFO] Subtitle filter could not render track; retrying video stream without subtitle burn-in...");
                bloblist_free(&blobs);
                free(err_txt);
                err_txt = NULL;
                vf2 = agv_build_video_filter(NULL, opt->letterbox, opt->contrast,
                                             opt->saturation, 0, 0, opt->vertical);
                vf2w = widen_ascii(vf2);
                for (q = 0; q < argc2; q++) if (!wcscmp(cmd[q], L"-vf")) vfpos = q + 1;
                /* cmd[vfpos] was freed above — assign new */
                cmd[vfpos] = vf2w;
                {
                    int src_rc = stream_and_encode_frames(cmd, argc2, out_dir, n_frames_est,
                                                          fps, target_bpf, max_rom_video,
                                                          skip_t, solid_t, m2_t, t0,
                                                          (int)part_audio_bytes, hk,
                                                          &blobs, &used_video, &err_txt);
                    if (src_rc < 0) { result = -1; free(vf2w); free(vf2); goto done; }
                }
                free(vf2w);
                free(vf2);
            }

            if (blobs.n == 0) {
                char *et = err_txt ? err_txt : (char *)"";
                /* Python prints err_txt.strip() */
                while (*et && isspace((unsigned char)*et)) et++;
                {
                    size_t el = strlen(et);
                    while (el && isspace((unsigned char)et[el - 1])) et[--el] = 0;
                }
                agv_logf(hk, L"\n  [ERROR] Zero frames decoded from %s: %S", abs_video, et);
                result = 0;
                goto done;
            }
            agv_logf(hk, L"\r    Encoded %d frames (%.2f MiB video).                          ",
                     blobs.n, (double)used_video / (1024.0 * 1024.0));

            if (want_agv) {
                WStr tp;
                wchar_t *tmp_path;
                uint64_t total_len;
                agv_logf(hk, L"  [3/3] Writing %s...", out_agv_path);
                wstr_init(&tp); wstr_cat(&tp, out_agv_path); wstr_cat(&tp, L".part");
                tmp_path = tp.buf;
                total_len = agv_write_container_file(tmp_path, blobs.blobs, blobs.is_kf,
                                                     blobs.n, pcm, pcm_len,
                                                     (double)fps, opt->audio_rate);
                if (!total_len || !MoveFileExW(tmp_path, out_agv_path, MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileW(tmp_path);
                    free(tmp_path);
                    result = 0;
                    goto done;
                }
                free(tmp_path);
                {
                    double dt = (double)clock() / (double)CLOCKS_PER_SEC - t0;
                    agv_logf(hk, L"  [OK] Saved %s (%.2f MiB in %.1fs)",
                             base_name_w(out_agv_path),
                             (double)total_len / (1024.0 * 1024.0), dt);
                }
            }
            if (want_gba) {
                size_t rom_len = 0;
                uint8_t *rom;
                WStr tp;
                wchar_t *tmp_gba;
                agv_logf(hk, L"  [3/3] Writing playable ROM %s...", out_gba_path);
                rom = agv_assemble_gba_rom(blobs.blobs, blobs.is_kf, blobs.n,
                                           pcm, pcm_len, (double)fps, opt->audio_rate,
                                           base_name, hk->stub, hk->stub_len, &rom_len);
                if (!rom) { result = 0; goto done; }
                wstr_init(&tp); wstr_cat(&tp, out_gba_path); wstr_cat(&tp, L".part");
                tmp_gba = tp.buf;
                if (!write_file_bytes(tmp_gba, rom, rom_len) ||
                    !MoveFileExW(tmp_gba, out_gba_path, MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileW(tmp_gba);
                    free(tmp_gba);
                    free(rom);
                    result = 0;
                    goto done;
                }
                free(tmp_gba);
                {
                    double dt = (double)clock() / (double)CLOCKS_PER_SEC - t0;
                    agv_logf(hk, L"  [OK] Saved %s (%.2f MiB in %.1fs)",
                             base_name_w(out_gba_path),
                             (double)rom_len / (1024.0 * 1024.0), dt);
                }
                free(rom);
            }
            result = 1;
        }
    }

done:
    if (staged_sub_full) DeleteFileW(staged_sub_full);
    free(staged_sub_name);
    free(staged_sub_full);
    free(tmp_sub_full);
    free(tmp_extract_srt);
    free(ext_sub);
    free(pcm);
    free(err_txt);
    bloblist_free(&blobs);
    free_video_info(&info);
    free(abs_video);
    free(base_name);
    free(out_agv_path);
    free(out_gba_path);
    return result;
}

/* ---------------- collect ---------------- */

static const wchar_t *agv_video_exts[] = {
    L".mp4", L".mkv", L".webm", L".avi", L".mov", L".qt", L".m4v",
    L".mpg", L".mpeg", L".mpe", L".mpv", L".m2v", L".m1v", L".mp2v",
    L".ts", L".mts", L".m2ts", L".vob", L".evo", L".wmv", L".asf",
    L".flv", L".f4v", L".3gp", L".3g2", L".ogv", L".ogm", L".divx",
    L".rm", L".rmvb", L".dv", L".amv", L".mxf", NULL
};
static const wchar_t *agv_non_video_exts[] = {
    L".srt", L".vtt", L".ass", L".ssa",
    L".py", L".agv", L".gba", L".part", L".txt", L".md", L".json", L".html",
    L".css", L".js", L".sav", L".srm", L".exe", L".dll", L".zip", L".7z",
    L".rar", L".jpg", L".jpeg", L".png", L".gif", L".bmp", L".webp",
    L".mp3", L".wav", L".flac", L".ogg", L".m4a", L".aac", L".opus", NULL
};
static const wchar_t *agv_partial_sufs[] = {
    L".!ut", L".part", L".crdownload", L".aria2", L".download", L".!qB", NULL
};

static int ends_with_any_w(const wchar_t *s, const wchar_t *const *list)
{
    int i;
    for (i = 0; list[i]; i++)
        if (has_suffix_w(s, list[i])) return 1;
    return 0;
}

/* natural sort compare (Python natural_sort_key semantics) */
static int natural_cmp_w(const wchar_t *a, const wchar_t *b)
{
    size_t ia = 0, ib = 0;
    for (;;) {
        int da, db;
        if (!a[ia] && !b[ib]) return 0;
        if (!a[ia]) return -1;
        if (!b[ib]) return 1;
        da = iswdigit((unsigned char)a[ia]) != 0;
        db = iswdigit((unsigned char)b[ib]) != 0;
        if (da && db) {
            size_t sa = ia, sb = ib;
            while (a[ia] && iswdigit((unsigned char)a[ia])) ia++;
            while (b[ib] && iswdigit((unsigned char)b[ib])) ib++;
            /* numeric compare: strip leading zeros */
            while (sa + 1 < ia && a[sa] == L'0') sa++;
            while (sb + 1 < ib && b[sb] == L'0') sb++;
            {
                size_t la = ia - sa, lb = ib - sb;
                if (la != lb) return la < lb ? -1 : 1;
            }
            {
                int cmp = wcsncmp(a + sa, b + sb, ia - sa);
                if (cmp) return cmp < 0 ? -1 : 1;
            }
            continue;
        }
        {
            /* non-digit run: compare lowercased char by char until a
             * digit boundary in either (Python compares whole tokens;
             * token boundaries align because digit-ness pattern of the
             * split is the same structure — comparing char-by-char with
             * digit-token handling at boundaries is equivalent here) */
            wchar_t ca = (wchar_t)towlower(a[ia]);
            wchar_t cb = (wchar_t)towlower(b[ib]);
            if (ca != cb) return ca < cb ? -1 : 1;
            ia++; ib++;
        }
    }
}

static int cmp_wptr_natural(const void *pa, const void *pb)
{
    const wchar_t *a = *(wchar_t *const *)pa;
    const wchar_t *b = *(wchar_t *const *)pb;
    return natural_cmp_w(a, b);
}

/* fnmatch (case-insensitive on Windows): * ? [seq] [!seq] */
static int fnmatch_ci(const wchar_t *pat, const wchar_t *str)
{
    const wchar_t *p = pat, *s = str;
    while (*p) {
        if (*p == L'*') {
            while (*p == L'*') p++;
            if (!*p) return 1;
            for (;;) {
                if (fnmatch_ci(p, s)) return 1;
                if (!*s) return 0;
                s++;
            }
        } else if (*p == L'?') {
            if (!*s) return 0;
            p++; s++;
        } else if (*p == L'[') {
            const wchar_t *q = p + 1;
            int neg = 0, matched = 0;
            wchar_t c = *s;
            if (*q == L'!' || *q == L'^') { neg = 1; q++; }
            if (!c) return 0;
            while (*q && *q != L']') {
                if (q[1] == L'-' && q[2] != L']' && q[2]) {
                    if (towlower(c) >= towlower(q[0]) && towlower(c) <= towlower(q[2])) matched = 1;
                    q += 3;
                } else {
                    if (towlower(c) == towlower(*q)) matched = 1;
                    q++;
                }
            }
            if (*q != L']') return 0;
            if (matched == neg) return 0;
            p = q + 1;
            s++;
        } else {
            if (towlower(*p) != towlower(*s)) return 0;
            p++; s++;
        }
    }
    return *s == 0;
}

typedef struct {
    wchar_t **v;
    size_t n, cap;
    wchar_t **seen;
    size_t nseen, seencap;
    wchar_t **partials;
    size_t npart, partcap;
    wchar_t **scanned;
    size_t nscan, scancap;
    int recursive;
} CollectCtx;

static void collect_add(CollectCtx *cx, const wchar_t *path)
{
    wchar_t *ap = make_absolute_w(path);
    wchar_t *key = xwdup_lower(ap);
    size_t i;
    for (i = 0; i < cx->nseen; i++) {
        if (!wcscmp(cx->seen[i], key)) { free(ap); free(key); return; }
    }
    if (cx->nseen == cx->seencap) {
        cx->seencap = cx->seencap ? cx->seencap * 2 : 64;
        cx->seen = (wchar_t **)realloc(cx->seen, cx->seencap * sizeof(wchar_t *));
    }
    cx->seen[cx->nseen++] = key;
    if (cx->n == cx->cap) {
        cx->cap = cx->cap ? cx->cap * 2 : 64;
        cx->v = (wchar_t **)realloc(cx->v, cx->cap * sizeof(wchar_t *));
    }
    cx->v[cx->n++] = ap;
}

static int is_partial_torrent_w(const wchar_t *name_low)
{
    int i;
    for (i = 0; agv_partial_sufs[i]; i++) {
        size_t sl = wcslen(agv_partial_sufs[i]);
        if (has_suffix_w(name_low, agv_partial_sufs[i])) {
            wchar_t *stem = wcsdup_range(name_low, wcslen(name_low) - sl);
            int m = ends_with_any_w(stem, agv_video_exts);
            free(stem);
            if (m) return 1;
        }
    }
    return 0;
}

static int matches_video_w(CollectCtx *cx, const wchar_t *entry_name)
{
    wchar_t *low = xwdup_lower(entry_name);
    int m = ends_with_any_w(low, agv_video_exts);
    (void)cx;
    if (!m && is_partial_torrent_w(low)) {
        /* include_partial is False in our flows (collect_video_files
         * default & GUI), so partials only tracked separately */
        m = 0;
    }
    free(low);
    return m;
}

static void collect_scan_dir(CollectCtx *cx, const wchar_t *d_path, const wchar_t *pat,
                             const AgvHooks *hk)
{
    wchar_t *ap_dir = make_absolute_w(d_path);
    size_t q;
    int dup = 0;
    for (q = 0; q < cx->nscan; q++)
        if (!wcscmp(cx->scanned[q], ap_dir)) dup = 1;
    if (!dup) {
        if (cx->nscan == cx->scancap) {
            cx->scancap = cx->scancap ? cx->scancap * 2 : 16;
            cx->scanned = (wchar_t **)realloc(cx->scanned, cx->scancap * sizeof(wchar_t *));
        }
        cx->scanned[cx->nscan++] = xwdup(ap_dir);
    }

    if (cx->recursive) {
        /* stack-based walk, contents sorted per dir */
        wchar_t **stack = NULL;
        size_t nst = 0, stcap = 0;
        stack = (wchar_t **)malloc(16 * sizeof(wchar_t *));
        stcap = 16;
        stack[nst++] = make_absolute_w(d_path);
        while (nst > 0) {
            wchar_t *dir = stack[--nst];
            wchar_t pat2[32768];
            HANDLE hf;
            WIN32_FIND_DATAW fd;
            wchar_t **entries = NULL, **subdirs = NULL;
            size_t ne = 0, ecap = 0, ns = 0, scap = 0, e2;
            _snwprintf(pat2, 32768, L"%s\\*", dir);
            hf = FindFirstFileW(pat2, &fd);
            if (hf != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.cFileName[0] == L'.' &&
                        (fd.cFileName[1] == 0 ||
                         (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0)))
                        continue;
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        if (fd.cFileName[0] != L'.' &&
                            _wcsicmp(fd.cFileName, L"__pycache__") != 0 &&
                            _wcsicmp(fd.cFileName, L"node_modules") != 0) {
                            if (ns == scap) { scap = scap ? scap * 2 : 16; subdirs = (wchar_t **)realloc(subdirs, scap * sizeof(wchar_t *)); }
                            subdirs[ns++] = xwdup(fd.cFileName);
                        }
                    } else {
                        if (fd.cFileName[0] == L'.') continue;
                        if (ne == ecap) { ecap = ecap ? ecap * 2 : 32; entries = (wchar_t **)realloc(entries, ecap * sizeof(wchar_t *)); }
                        entries[ne++] = xwdup(fd.cFileName);
                    }
                } while (FindNextFileW(hf, &fd));
                FindClose(hf);
            }
            qsort(subdirs, ns, sizeof(wchar_t *), cmp_wptr_natural);
            qsort(entries, ne, sizeof(wchar_t *), cmp_wptr_natural);
            for (e2 = 0; e2 < ne; e2++) {
                wchar_t *low = xwdup_lower(entries[e2]);
                int patok = 1;
                if (pat) {
                    wchar_t *plow = xwdup_lower(pat);
                    patok = fnmatch_ci(plow, low);
                    free(plow);
                }
                if (patok) {
                    WStr wp;
                    wstr_init(&wp);
                    wstr_cat(&wp, dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, entries[e2]);
                    if (matches_video_w(cx, entries[e2])) {
                        collect_add(cx, wp.buf);
                    } else if (is_partial_torrent_w(low)) {
                        if (cx->npart == cx->partcap) {
                            cx->partcap = cx->partcap ? cx->partcap * 2 : 16;
                            cx->partials = (wchar_t **)realloc(cx->partials, cx->partcap * sizeof(wchar_t *));
                        }
                        cx->partials[cx->npart++] = xwdup(wp.buf);
                    }
                    free(wp.buf);
                }
                free(low);
                free(entries[e2]);
            }
            free(entries);
            /* push subdirs reversed so stack pops in sorted order */
            for (e2 = ns; e2-- > 0;) {
                WStr wp;
                wstr_init(&wp);
                wstr_cat(&wp, dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, subdirs[e2]);
                if (nst == stcap) { stcap *= 2; stack = (wchar_t **)realloc(stack, stcap * sizeof(wchar_t *)); }
                stack[nst++] = wp.buf;
                free(subdirs[e2]);
            }
            free(subdirs);
            free(dir);
        }
        free(stack);
    } else {
        wchar_t pat2[32768];
        HANDLE hf;
        WIN32_FIND_DATAW fd;
        wchar_t **entries = NULL;
        size_t ne = 0, ecap = 0, e2;
        _snwprintf(pat2, 32768, L"%s\\*", ap_dir);
        hf = FindFirstFileW(pat2, &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                if (ne == ecap) { ecap = ecap ? ecap * 2 : 32; entries = (wchar_t **)realloc(entries, ecap * sizeof(wchar_t *)); }
                entries[ne++] = xwdup(fd.cFileName);
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
        qsort(entries, ne, sizeof(wchar_t *), cmp_wptr_natural);
        for (e2 = 0; e2 < ne; e2++) {
            wchar_t *low = xwdup_lower(entries[e2]);
            int patok = 1;
            if (pat) {
                wchar_t *plow = xwdup_lower(pat);
                patok = fnmatch_ci(plow, low);
                free(plow);
            }
            if (patok) {
                WStr wp;
                wstr_init(&wp);
                wstr_cat(&wp, ap_dir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, entries[e2]);
                if (matches_video_w(cx, entries[e2])) collect_add(cx, wp.buf);
                else if (is_partial_torrent_w(low)) {
                    if (cx->npart == cx->partcap) {
                        cx->partcap = cx->partcap ? cx->partcap * 2 : 16;
                        cx->partials = (wchar_t **)realloc(cx->partials, cx->partcap * sizeof(wchar_t *));
                    }
                    cx->partials[cx->npart++] = xwdup(wp.buf);
                }
                free(wp.buf);
            }
            free(low);
            free(entries[e2]);
        }
        free(entries);
    }
    free(ap_dir);
    (void)hk;
}

static wchar_t *clean_input_w(const wchar_t *raw)
{
    /* strip ws, then strip '"' chars, then '\'' chars (Python str.strip(chars)
     * semantics), then trailing slashes if len>3 */
    wchar_t *s = xwdup(raw ? raw : L"");
    size_t len = wcslen(s), a = 0, b = len;
    while (a < b && iswspace((unsigned char)s[a])) a++;
    while (b > a && iswspace((unsigned char)s[b - 1])) b--;
    while (a < b && s[a] == L'"') a++;
    while (b > a && s[b - 1] == L'"') b--;
    while (a < b && s[a] == L'\'') a++;
    while (b > a && s[b - 1] == L'\'') b--;
    {
        wchar_t *r = wcsdup_range(s + a, b - a);
        size_t rl = b - a;
        if (rl > 3 && (r[rl - 1] == L'\\' || r[rl - 1] == L'/')) {
            while (rl > 0 && (r[rl - 1] == L'\\' || r[rl - 1] == L'/')) r[--rl] = 0;
        }
        free(s);
        return r;
    }
}

static void exe_dir_w(wchar_t *out, size_t outsz)
{
    DWORD n = GetModuleFileNameW(NULL, out, (DWORD)outsz);
    wchar_t *slash;
    if (!n) { out[0] = 0; return; }
    slash = wcsrchr(out, L'\\');
    if (slash) *slash = 0;
    if (!out[0]) wcscpy(out, L".");
}

wchar_t **agv_collect_videos(wchar_t **inputs, int ninputs, int recursive,
                             int *out_count, AgvHooks *hk)
{
    CollectCtx cx;
    wchar_t script_dir[32768], cwd_dir[32768];
    wchar_t **cleaned = NULL;
    size_t nclean = 0, i;
    wchar_t **normalized = NULL;
    size_t nnorm = 0, normcap = 0;

    memset(&cx, 0, sizeof(cx));
    cx.recursive = recursive;
    exe_dir_w(script_dir, 32768);
    GetCurrentDirectoryW(32768, cwd_dir);

    for (i = 0; i < (size_t)ninputs; i++) {
        wchar_t *c = clean_input_w(inputs[i]);
        if (c[0]) {
            cleaned = (wchar_t **)realloc(cleaned, (nclean + 1) * sizeof(wchar_t *));
            cleaned[nclean++] = c;
        } else {
            free(c);
        }
    }
    if (nclean > 1) {
        int all_exist = 1;
        for (i = 0; i < nclean; i++)
            if (GetFileAttributesW(cleaned[i]) == INVALID_FILE_ATTRIBUTES) all_exist = 0;
        if (!all_exist) {
            WStr w;
            wchar_t *joined;
            wstr_init(&w);
            for (i = 0; i < nclean; i++) {
                if (i) wstr_cat(&w, L" ");
                wstr_cat(&w, cleaned[i]);
            }
            joined = clean_input_w(w.buf);
            free(w.buf);
            if (GetFileAttributesW(joined) != INVALID_FILE_ATTRIBUTES) {
                for (i = 0; i < nclean; i++) free(cleaned[i]);
                free(cleaned);
                cleaned = (wchar_t **)malloc(sizeof(wchar_t *));
                cleaned[0] = joined;
                nclean = 1;
            } else {
                free(joined);
            }
        }
    }

    for (i = 0; i < nclean; i++) {
        const wchar_t *inp = cleaned[i];
        int is_dot = !wcscmp(inp, L".") || !wcscmp(inp, L"./") || !wcscmp(inp, L".\\");
        int is_toc = 0;
        if (!is_dot) {
            wchar_t *lc = xwdup_lower(inp);
            size_t z;
            for (z = 0; lc[z]; z++) if (lc[z] == L'/') lc[z] = L'\\';
            is_toc = !wcscmp(lc, L"c:\\videos\\to_convert") &&
                     GetFileAttributesW(inp) == INVALID_FILE_ATTRIBUTES;
            free(lc);
        }
        if (is_dot || is_toc) {
            if (nnorm == normcap) { normcap = normcap ? normcap * 2 : 16; normalized = (wchar_t **)realloc(normalized, normcap * sizeof(wchar_t *)); }
            normalized[nnorm++] = xwdup(script_dir);
            {
                wchar_t *a1 = make_absolute_w(script_dir);
                wchar_t *a2 = make_absolute_w(cwd_dir);
                if (wcscmp(a1, a2) != 0) {
                    if (nnorm == normcap) { normcap = normcap ? normcap * 2 : 16; normalized = (wchar_t **)realloc(normalized, normcap * sizeof(wchar_t *)); }
                    normalized[nnorm++] = xwdup(cwd_dir);
                }
                free(a1); free(a2);
            }
        } else {
            if (nnorm == normcap) { normcap = normcap ? normcap * 2 : 16; normalized = (wchar_t **)realloc(normalized, normcap * sizeof(wchar_t *)); }
            normalized[nnorm++] = xwdup(inp);
        }
        free(cleaned[i]);
    }
    free(cleaned);
    if (!nnorm) {
        normalized = (wchar_t **)malloc(sizeof(wchar_t *));
        normalized[0] = xwdup(script_dir);
        nnorm = 1;
    }

    for (i = 0; i < nnorm; i++) {
        wchar_t *inp = normalized[i];
        DWORD at = GetFileAttributesW(inp);
        if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) {
            collect_scan_dir(&cx, inp, NULL, hk);
        } else if (at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY)) {
            wchar_t *low = xwdup_lower(inp);
            if (matches_video_w(&cx, low) || !ends_with_any_w(low, agv_non_video_exts))
                collect_add(&cx, inp);
            free(low);
        } else {
            const wchar_t *slash = wcsrchr(inp, L'\\');
            const wchar_t *slash2 = wcsrchr(inp, L'/');
            const wchar_t *pat;
            wchar_t *parent;
            if (slash2 && (!slash || slash2 > slash)) slash = slash2;
            pat = slash ? slash + 1 : inp;
            parent = slash ? wcsdup_range(inp, (size_t)(slash - inp)) : xwdup(L"");
            if (wcschr(pat, L'*') || wcschr(pat, L'?')) {
                collect_scan_dir(&cx, parent[0] ? parent : script_dir, pat, hk);
            } else {
                /* glob fallback: walk parent (recursive per flag) matching pattern on basename */
                collect_scan_dir(&cx, parent[0] ? parent : script_dir, pat, hk);
            }
            free(parent);
        }
        free(normalized[i]);
    }
    free(normalized);

    if (!cx.n) {
        const wchar_t *fbs[2];
        int q;
        fbs[0] = script_dir;
        fbs[1] = cwd_dir;
        for (q = 0; q < 2; q++) {
            DWORD at = GetFileAttributesW(fbs[q]);
            if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) {
                collect_scan_dir(&cx, fbs[q], NULL, hk);
                if (cx.n) {
                    agv_logf(hk, L"[INFO] Auto-detected %d video(s) in current folder: %s",
                             (int)cx.n, fbs[q]);
                    break;
                }
            }
        }
    }

    if (!cx.n && cx.npart) {
        agv_logf(hk, L"[INFO] Found %d file(s) with incomplete torrent suffix (%s, etc.).",
                 (int)cx.npart, base_name_w(cx.partials[0]));
        agv_logf(hk, L"       Probing playable video streams in completed/partial torrent files...");
        for (i = 0; i < cx.npart; i++) {
            int64_t sz = file_size_w(cx.partials[i]);
            if (sz >= 256 * 1024) collect_add(&cx, cx.partials[i]);
        }
    }

    if (!cx.n) {
        /* DIAG block (approximates Python list repr formats) */
        CB b = {0};
        cb_puts(&b, "[DIAG] Batch Encoder v4.9f scanned: ");
        if (cx.nscan) {
            size_t q;
            cb_putc(&b, '[');
            for (q = 0; q < cx.nscan; q++) {
                char *narrow = NULL;
                /* wide path -> narrow ?-fallback for the diag line */
                size_t wl = wcslen(cx.scanned[q]), z;
                narrow = (char *)malloc(wl + 1);
                for (z = 0; z < wl; z++) narrow[z] = cx.scanned[q][z] < 128 ? (char)cx.scanned[q][z] : '?';
                narrow[wl] = 0;
                if (q) cb_puts(&b, ", ");
                cb_putc(&b, '\'');
                cb_puts(&b, narrow);
                cb_putc(&b, '\'');
                free(narrow);
            }
            cb_putc(&b, ']');
        } else {
            cb_puts(&b, "[]");
        }
        agv_logf(hk, L"%S", cb_done(&b));
        agv_logf(hk, L"[DIAG] Raw CLI args received: (see encoder invocation)");
        {
            const wchar_t *dirs[2];
            int q;
            dirs[0] = cx.nscan ? NULL : script_dir;
            dirs[1] = cwd_dir;
            for (q = 0; q < 2; q++) {
                const wchar_t *d = cx.nscan ? (q == 0 ? cx.scanned[0] : NULL) : dirs[q];
                HANDLE hf;
                WIN32_FIND_DATAW fd;
                wchar_t pat2[32768];
                wchar_t **ents = NULL;
                size_t ne = 0, ec = 0, e2, shown;
                if (!d) continue;
                if (GetFileAttributesW(d) == INVALID_FILE_ATTRIBUTES ||
                    !(GetFileAttributesW(d) & FILE_ATTRIBUTE_DIRECTORY)) continue;
                _snwprintf(pat2, 32768, L"%s\\*", d);
                hf = FindFirstFileW(pat2, &fd);
                if (hf != INVALID_HANDLE_VALUE) {
                    do {
                        if (fd.cFileName[0] == L'.') continue;
                        if (ne == ec) { ec = ec ? ec * 2 : 32; ents = (wchar_t **)realloc(ents, ec * sizeof(wchar_t *)); }
                        ents[ne++] = xwdup(fd.cFileName);
                    } while (FindNextFileW(hf, &fd));
                    FindClose(hf);
                }
                qsort(ents, ne, sizeof(wchar_t *), cmp_wptr_natural);
                shown = ne > 12 ? 12 : ne;
                {
                    CB b2 = {0};
                    cb_puts(&b2, "[DIAG] Contents of '");
                    {
                        size_t wl = wcslen(d), z;
                        for (z = 0; z < wl; z++) cb_putc(&b2, d[z] < 128 ? (char)d[z] : '?');
                    }
                    cb_puts(&b2, "' (first ");
                    {
                        char nb[32];
                        _snprintf(nb, sizeof(nb), "%d", (int)shown);
                        cb_puts(&b2, nb);
                    }
                    cb_puts(&b2, " items): [");
                    for (e2 = 0; e2 < shown; e2++) {
                        size_t wl = wcslen(ents[e2]), z;
                        if (e2) cb_puts(&b2, ", ");
                        cb_putc(&b2, '\'');
                        for (z = 0; z < wl; z++) cb_putc(&b2, ents[e2][z] < 128 ? (char)ents[e2][z] : '?');
                        cb_putc(&b2, '\'');
                    }
                    cb_puts(&b2, "]");
                    agv_logf(hk, L"%S", cb_done(&b2));
                }
                for (e2 = 0; e2 < ne; e2++) free(ents[e2]);
                free(ents);
                if (cx.nscan) break;
            }
        }
    }

    for (i = 0; i < cx.npart; i++) free(cx.partials[i]);
    free(cx.partials);
    for (i = 0; i < cx.nseen; i++) free(cx.seen[i]);
    free(cx.seen);
    for (i = 0; i < cx.nscan; i++) free(cx.scanned[i]);
    free(cx.scanned);

    *out_count = (int)cx.n;
    return cx.v;
}

void agv_free_paths(wchar_t **paths, int n)
{
    int i;
    if (!paths) return;
    for (i = 0; i < n; i++) free(paths[i]);
    free(paths);
}

void agv_options_init(AgvOptions *opt)
{
    memset(opt, 0, sizeof(*opt));
    opt->format = 0;
    opt->fps = 0;
    opt->kbps = 0;
    opt->audio_rate = 21024;
    opt->volume = 1.0;
    opt->bass_boost = 1.0;
    opt->contrast = 1.10;
    opt->saturation = 1.25;
    wcscpy(opt->ar, L"auto");
    opt->sub_height = 8.5;
    opt->sub_outline = 2.0;
    strcpy(opt->sub_font, "Arial");
    wcscpy(opt->sub_lang, L"eng");
    opt->max_rom_mb = 31.8;
}

/* ---------------- batch loop ---------------- */

AgvStats agv_encode_files(const wchar_t *const *videos,
                          const wchar_t *const *subs_or_null, int n,
                          const AgvOptions *opt, AgvHooks *hk)
{
    AgvStats st;
    double t_start = (double)clock() / (double)CLOCKS_PER_SEC;
    int i;
    wchar_t ratebuf[32];
    fmt_commas(opt->audio_rate, ratebuf, sizeof(ratebuf) / sizeof(wchar_t));
    memset(&st, 0, sizeof(st));

    agv_logf(hk, L"======================================================================");
    agv_logf(hk, L"  GBA Video Studio & Batch Encoder v4.9f - %d video(s) queued", n);
    agv_logf(hk, L"  FFmpeg: %s", hk->ffmpeg);
    agv_logf(hk, L"  Output: .%s | Audio: %s Hz DirectSound%s",
             opt->format == 1 ? L"GBA" : (opt->format == 2 ? L"BOTH" : L"AGV"),
             ratebuf, opt->voice ? L" + Voice Compression" : L" De-Essed + TPDF Dither");
    agv_logf(hk, L"======================================================================");

    for (i = 0; i < n; i++) {
        wchar_t *abs_vp = make_absolute_w(videos[i]);
        wchar_t *out_dir_abs;
        const wchar_t *bn = base_name_w(abs_vp);
        int group_count = 0, j;
        wchar_t *group_first = NULL;
        int r;

        agv_logf(hk, L"\n[%d/%d] %s", i + 1, n, bn);

        if (opt->out_dir && opt->out_dir[0])
            out_dir_abs = make_absolute_w(opt->out_dir);
        else {
            const wchar_t *slash = wcsrchr(abs_vp, L'\\');
            out_dir_abs = slash ? wcsdup_range(abs_vp, (size_t)(slash - abs_vp)) : xwdup(L".");
        }
        if (!mkdirs_w(out_dir_abs)) {
            agv_logf(hk, L"  [ERROR] Failed on %s: cannot create output folder", bn);
            st.failed++;
            free(abs_vp);
            free(out_dir_abs);
            continue;
        }

        for (j = 0; j < n; j++) {
            wchar_t *aj = make_absolute_w(videos[j]);
            wchar_t *odj;
            const wchar_t *bnj = base_name_w(aj);
            const wchar_t *dotj = wcsrchr(bnj, L'.');
            size_t sjlen = dotj ? (size_t)(dotj - bnj) : wcslen(bnj);
            wchar_t *stemj = wcsdup_range(bnj, sjlen);
            const wchar_t *doti = wcsrchr(bn, L'.');
            size_t silen = doti ? (size_t)(doti - bn) : wcslen(bn);
            wchar_t *stemi = wcsdup_range(bn, silen);
            int same;
            if (opt->out_dir && opt->out_dir[0]) {
                odj = make_absolute_w(opt->out_dir);
            } else {
                const wchar_t *sl = wcsrchr(aj, L'\\');
                odj = sl ? wcsdup_range(aj, (size_t)(sl - aj)) : xwdup(L".");
            }
            same = (wcscmp(odj, out_dir_abs) == 0);
            /* lowercased stem compare */
            {
                wchar_t *lj = xwdup_lower(stemj);
                wchar_t *li2 = xwdup_lower(stemi);
                same = same && (wcscmp(lj, li2) == 0);
                free(lj); free(li2);
            }
            if (same) {
                if (!group_first) group_first = xwdup(aj);
                group_count++;
            }
            free(stemj);
            free(stemi);
            free(odj);
            free(aj);
        }

        if (group_count > 1) {
            wchar_t *resolved = resolve_base_name_w(abs_vp, out_dir_abs,
                                                    group_first ? group_first : abs_vp,
                                                    group_count);
            const wchar_t *dot = wcsrchr(bn, L'.');
            size_t slen2 = dot ? (size_t)(dot - bn) : wcslen(bn);
            wchar_t *stem = wcsdup_range(bn, slen2);
            agv_logf(hk, L"  [STEM-COLLISION] %d files share stem '%s' -> output stem: '%s'",
                     group_count, stem, resolved);
            free(stem);
            free(resolved);
        }

        hk->batch_index = i;
        hk->batch_count = n;
        r = encode_single_video_file(videos[i], out_dir_abs, opt,
                                     subs_or_null ? subs_or_null[i] : NULL,
                                     group_first, group_count, hk);
        free(group_first);
        free(abs_vp);
        free(out_dir_abs);
        if (hk->item_done_fn) hk->item_done_fn(hk->log_ctx, i, r);
        if (r < 0) {
            st.cancelled = 1;
            agv_logf(hk, L"\nInterrupted by user. Re-run anytime to resume remaining files!");
            break;
        }
        if (r > 0) st.ok++;
        else st.failed++;
    }

    if (!st.cancelled) {
        double total_min = ((double)clock() / (double)CLOCKS_PER_SEC - t_start) / 60.0;
        agv_logf(hk, L"\n======================================================================");
        agv_logf(hk, L"  Batch Complete! %d/%d video(s) ready in %.1f min.", st.ok, n, total_min);
        if (st.ok > 0)
            agv_logf(hk, L"  Copy your .agv/.gba files to your SD card!");
        else
            agv_logf(hk, L"  No videos were encoded. Check the error output above.");
        agv_logf(hk, L"======================================================================");
    }
    return st;
}
