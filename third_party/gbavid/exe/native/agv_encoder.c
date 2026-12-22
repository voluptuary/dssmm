/* agv_encoder.c: AGV Encoder — single-file Windows GUI + headless
 * mode for the .AGV/.GBA video encoder (native C port of the Python
 * Tkinter app in ../python/, same process and requirements as the
 * GBAmp3 Re-encoder: embedded static FFmpeg staged into the output
 * folder, worker-thread GUI with live progress, no console windows
 * during work, all temp files in the output folder).
 *
 * Modes:
 *   AGV-Encoder.exe                     GUI
 *   AGV-Encoder.exe video.mp4 ...       GUI with files queued
 *   AGV-Encoder.exe --agv-encode <args> headless encode (same flags
 *                                       as the Python encoder CLI)
 *   AGV-Encoder.exe --selftest <resultfile> <folder> [shot.bmp]
 *                                       GUI automation for Wine tests
 *
 * Encoder: upstream agv_batch_encode.py v4.9f by argie (CC0), vendored
 * in ../../converter/, ported to agvcore.c/agvkern.c/agvtext.c.
 * FFmpeg is GPLv3; its license text is bundled in the release zip.
 */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <process.h>
#include <zlib.h>

#include "agvcore.h"

#define APP_TITLE_W L"AGV Encoder \u2014 DSSMM .AGV Video Studio"
#define IDR_FFMPEG 201
#define IDR_STUB   202
#define IDI_APPICON 200

#define ID_LIST      1001
#define ID_BTN_ADD   1002
#define ID_BTN_ADDFOLDER 1003
#define ID_BTN_REMOVE 1004
#define ID_BTN_CLEAR 1005
#define ID_ED_OUTDIR 1006
#define ID_BTN_BROWSE 1007
#define ID_BTN_OPEN  1008
#define ID_ENCODE    1009
#define ID_CANCEL    1010
#define ID_EDIT_LOG  1011
#define ID_PROGRESS  1012
#define ID_STATUS    1013
#define ID_CMB_FPS   1100
#define ID_CMB_ASPECT 1101
#define ID_ED_KBPS   1102
#define ID_CHK_AUTO  1103
#define ID_CMB_AUDIO 1104
#define ID_CMB_SUBTRACK 1105
#define ID_CMB_FORMAT 1106
#define ID_CHK_VERTICAL 1107
#define ID_ED_CONTRAST 1108
#define ID_ED_SATURATION 1109
#define ID_ED_SUBH   1110
#define ID_ED_SUBOL  1111
#define ID_CHK_SUBS  1112
#define ID_CHK_WHITE 1113
#define ID_CHK_VOICE 1114
#define ID_CHK_OVERWRITE 1115
#define ID_CHK_LIVE  1116
#define ID_CHK_BOOST 1117

#define WM_APP_LOG      (WM_APP + 1)
#define WM_APP_PROGRESS (WM_APP + 2)
#define WM_APP_DONE     (WM_APP + 3)
#define WM_APP_ITEM     (WM_APP + 4)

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

static void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) { /* OOM: give up process rather than crash on NULL deref */
        ExitProcess(1);
    }
    return p;
}
static wchar_t *xstrdup(const wchar_t *s)
{
    size_t n = wcslen(s) + 1;
    wchar_t *r = (wchar_t *)xmalloc(n * sizeof(wchar_t));
    memcpy(r, s, n * sizeof(wchar_t));
    return r;
}
static wchar_t *path_join(const wchar_t *a, const wchar_t *b)
{
    WStr w;
    size_t la;
    wstr_init(&w);
    wstr_cat(&w, a);
    la = w.len;
    if (la && w.buf[la - 1] != L'\\' && w.buf[la - 1] != L'/') wstr_cat(&w, L"\\");
    wstr_cat(&w, b);
    return w.buf;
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
    wchar_t *r = (wchar_t *)xmalloc((n + 1) * sizeof(wchar_t));
    memcpy(r, s, n * sizeof(wchar_t));
    r[n] = 0;
    return r;
}
static wchar_t *xwdup_lower(const wchar_t *s)
{
    wchar_t *r = xstrdup(s);
    size_t i;
    for (i = 0; r[i]; i++) r[i] = (wchar_t)towlower(r[i]);
    return r;
}

static uint64_t file_size_of(const wchar_t *p)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fad)) return UINT64_MAX;
    return ((uint64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
}

/* mkdir -p (wide, UNC-aware) */
static int mkdirs_w(const wchar_t *path)
{
    wchar_t *tmp;
    size_t len, i;
    int has_drive_hint;
    if (!path || !*path) return 0;
    tmp = xstrdup(path);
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

/* ---------------- console output (headless, fail-soft) ---------------- */
static void console_write_w(const wchar_t *s)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    char stackbuf[8192];
    char *buf = stackbuf;
    int need;
    DWORD written = 0;
    if (h == INVALID_HANDLE_VALUE || !h) {
        HANDLE he = GetStdHandle(STD_ERROR_HANDLE);
        if (he == INVALID_HANDLE_VALUE || !he) return;
        h = he;
    }
    need = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    if (need <= 0) return;
    if (need > (int)sizeof(stackbuf)) buf = (char *)xmalloc(need);
    if (WideCharToMultiByte(CP_UTF8, 0, s, -1, buf, need, NULL, NULL) > 0)
        WriteFile(h, buf, need - 1, &written, NULL);
    if (buf != stackbuf) free(buf);
}

/* ---------------- bundled ffmpeg + stub resources ---------------- */

static int extract_resource_to_file(int resid, const wchar_t *dst,
                                    uint64_t *raw_size_out)
{
    HRSRC hrs = FindResourceW(NULL, MAKEINTRESOURCEW(resid), MAKEINTRESOURCEW(10));
    HGLOBAL hg;
    const unsigned char *data;
    DWORD rsize;
    uint64_t raw = 0;
    unsigned char *plain;
    uLongf destlen;
    int zr, i, ok = 1;
    HANDLE f;
    uint64_t off = 0;

    if (!hrs) return 0;
    hg = LoadResource(NULL, hrs);
    if (!hg) return 0;
    data = (const unsigned char *)LockResource(hg);
    rsize = SizeofResource(NULL, hrs);
    if (!data || rsize < 8) return 0;
    for (i = 0; i < 8; i++) raw |= (uint64_t)data[i] << (8 * i);
    plain = (unsigned char *)xmalloc((size_t)raw);
    destlen = (uLongf)raw;
    zr = uncompress(plain, &destlen, data + 8, rsize - 8);
    if (zr != Z_OK || destlen != raw) { free(plain); return 0; }
    f = CreateFileW(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { free(plain); return 0; }
    while (off < raw) {
        DWORD want = (DWORD)((raw - off) > 0x400000 ? 0x400000 : (raw - off));
        DWORD wrote = 0;
        if (!WriteFile(f, plain + off, want, &wrote, NULL) || wrote != want) { ok = 0; break; }
        off += wrote;
    }
    CloseHandle(f);
    free(plain);
    if (!ok) { DeleteFileW(dst); return 0; }
    if (raw_size_out) *raw_size_out = raw;
    return 1;
}

/* Stage the embedded ffmpeg into out_root; returns path or NULL.
 * The staged copy is reused when its size already matches. */
static wchar_t *stage_ffmpeg(const wchar_t *out_root,
                             void (*logfn)(void *, const wchar_t *), void *logctx)
{
    wchar_t *staged = path_join(out_root, L".agv-ffmpeg.exe");
    HRSRC hrs = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_FFMPEG), MAKEINTRESOURCEW(10));
    uint64_t raw = 0, got = 0;
    int i;
    if (!hrs) {
        if (logfn) logfn(logctx, L"ERROR: bundled ffmpeg resource missing");
        free(staged);
        return NULL;
    }
    {
        HGLOBAL hg = LoadResource(NULL, hrs);
        const unsigned char *hdr = hg ? (const unsigned char *)LockResource(hg) : NULL;
        DWORD rsize = SizeofResource(NULL, hrs);
        if (!hdr || rsize < 8) { free(staged); return NULL; }
        for (i = 0; i < 8; i++) raw |= (uint64_t)hdr[i] << (8 * i);
    }
    if (file_size_of(staged) == raw) return staged;
    if (!extract_resource_to_file(IDR_FFMPEG, staged, &got) || got != raw) {
        wchar_t msg[1024];
        _snwprintf(msg, 1024, L"ERROR: cannot stage bundled ffmpeg in %s", out_root);
        if (logfn) logfn(logctx, msg);
        free(staged);
        return NULL;
    }
    return staged;
}

/* Load the embedded GBA player stub (for .gba output). */
static uint8_t *load_stub(size_t *stub_len)
{
    HRSRC hrs = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_STUB), MAKEINTRESOURCEW(10));
    HGLOBAL hg;
    const unsigned char *data;
    DWORD rsize;
    uint8_t *buf;
    if (!hrs) return NULL;
    hg = LoadResource(NULL, hrs);
    if (!hg) return NULL;
    data = (const unsigned char *)LockResource(hg);
    rsize = SizeofResource(NULL, hrs);
    if (!data || rsize == 0) return NULL;
    buf = (uint8_t *)xmalloc(rsize);
    memcpy(buf, data, rsize);
    *stub_len = rsize;
    return buf;
}

/* ---------------- GUI globals + choices ---------------- */

static HWND g_hwnd = NULL;
static HWND g_lst_queue = NULL;
static HWND g_btn_encode = NULL, g_btn_cancel = NULL;
static HWND g_ed_outdir = NULL;
static HWND g_progress = NULL, g_status = NULL, g_log = NULL;
static HWND g_cmb_fps = NULL, g_cmb_aspect = NULL, g_cmb_audio = NULL;
static HWND g_cmb_subtrack = NULL, g_cmb_format = NULL;
static HWND g_ed_kbps = NULL, g_ed_contrast = NULL, g_ed_saturation = NULL;
static HWND g_ed_subh = NULL, g_ed_subol = NULL;
static HWND g_chk_auto = NULL, g_chk_vertical = NULL, g_chk_subs = NULL;
static HWND g_chk_white = NULL, g_chk_voice = NULL, g_chk_overwrite = NULL;
static HWND g_chk_live = NULL;
static HWND g_chk_boost = NULL;
static HFONT g_font = NULL, g_font_bold = NULL, g_font_log = NULL;
static HBRUSH g_bg_brush = NULL, g_white_brush = NULL;
static HANDLE g_worker = NULL;
static volatile LONG g_encoding = 0;
static volatile LONG g_cancel = 0;
static int g_close_pending = 0;

typedef struct { const wchar_t *label; const wchar_t *value; } Choice;

static const Choice FPS_CHOICES[] = {
    {L"Original (auto)", L"original"},
    {L"20 fps", L"20"},
    {L"30 fps", L"30"},
    {L"24 fps", L"24"},
    {L"25 fps (PAL)", L"25"},
    {L"15 fps", L"15"},
    {L"12 fps", L"12"},
};
static const Choice ASPECT_CHOICES[] = {
    {L"Auto DAR \u00b7 3:2 Crop", L"auto"},
    {L"Auto DAR \u00b7 Letterbox", L"auto|fit"},
    {L"Force 16:9 \u00b7 Crop", L"16:9"},
    {L"Force 16:9 \u00b7 Letterbox", L"16:9|fit"},
    {L"Force 4:3 \u00b7 Crop", L"4:3"},
    {L"Force 4:3 \u00b7 Letterbox", L"4:3|fit"},
    {L"Force 3:2 Stretch", L"3:2"},
    {L"Raw Pixels (square)", L"square"},
};
static const Choice AUDIO_CHOICES[] = {
    {L"21024 Hz (default)", L"21024"},
    {L"18157 Hz", L"18157"},
    {L"16384 Hz", L"16384"},
    {L"13379 Hz", L"13379"},
};
static const Choice SUBTRACK_CHOICES[] = {
    {L"Auto (English)", L"auto"},
    {L"English", L"eng"},
    {L"Japanese", L"jpn"},
    {L"Spanish", L"spa"},
    {L"French", L"fre"},
    {L"German", L"ger"},
    {L"Korean", L"kor"},
    {L"Chinese", L"chi"},
};
static const Choice FORMAT_CHOICES[] = {
    {L".AGV (default)", L"agv"},
    {L".GBA ROM", L"gba"},
    {L"Both .AGV + .GBA", L"both"},
};

/* ---------------- queue items ---------------- */

enum { Q_QUEUED = 0, Q_ENCODING = 1, Q_DONE = 2, Q_ERROR = 3, Q_CANCELLED = 4 };

typedef struct {
    wchar_t *video;
    wchar_t *sub;
    int status;
} QItem;

static QItem *g_items = NULL;
static int g_nitems = 0, g_items_cap = 0;

static const wchar_t *q_status_name(int st)
{
    switch (st) {
    case Q_ENCODING: return L"encoding";
    case Q_DONE: return L"done";
    case Q_ERROR: return L"error";
    case Q_CANCELLED: return L"cancelled";
    default: return L"queued";
    }
}

static void queue_refresh_item(int idx)
{
    WStr w;
    int sel;
    const wchar_t *bn;
    if (idx < 0 || idx >= g_nitems) return;
    sel = (int)SendMessageW(g_lst_queue, LB_GETCURSEL, 0, 0);
    wstr_init(&w);
    wstr_cat(&w, L"[");
    wstr_cat(&w, q_status_name(g_items[idx].status));
    wstr_cat(&w, L"] ");
    bn = g_items[idx].video;
    {
        const wchar_t *s1 = wcsrchr(bn, L'\\');
        const wchar_t *s2 = wcsrchr(bn, L'/');
        if (s2 && (!s1 || s2 > s1)) s1 = s2;
        if (s1) bn = s1 + 1;
    }
    wstr_cat(&w, bn);
    if (g_items[idx].sub) {
        const wchar_t *sn = g_items[idx].sub;
        const wchar_t *s1 = wcsrchr(sn, L'\\');
        const wchar_t *s2 = wcsrchr(sn, L'/');
        if (s2 && (!s1 || s2 > s1)) s1 = s2;
        if (s1) sn = s1 + 1;
        wstr_cat(&w, L" + ");
        wstr_cat(&w, sn);
    }
    SendMessageW(g_lst_queue, LB_DELETESTRING, idx, 0);
    SendMessageW(g_lst_queue, LB_INSERTSTRING, idx, (LPARAM)w.buf);
    free(w.buf);
    if (sel == idx) SendMessageW(g_lst_queue, LB_SETCURSEL, idx, 0);
}


static void append_log_w(const wchar_t *msg)
{
    int len = (int)SendMessageW(g_log, WM_GETTEXTLENGTH, 0, 0);
    if (len > 1024 * 1024) {
        SendMessageW(g_log, WM_SETTEXT, 0, (LPARAM)L"");
        len = 0;
    }
    SendMessageW(g_log, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)msg);
    SendMessageW(g_log, EM_SCROLLCARET, 0, 0);
}

/* ---------------- control helpers ---------------- */

static HWND make_ctl_ex2(DWORD exstyle, const wchar_t *cls, const wchar_t *text,
                         DWORD style, int x, int y, int w, int h, int id, HFONT font)
{
    HWND c = CreateWindowExW(exstyle, cls, text, style, x, y, w, h, g_hwnd,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (c && font) SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}
static HWND make_ctl(const wchar_t *cls, const wchar_t *text, DWORD style,
                     int x, int y, int w, int h, int id)
{
    return make_ctl_ex2(0, cls, text, style, x, y, w, h, id, g_font);
}
static HWND make_combo(int x, int y, int w, const Choice *choices, int nchoices,
                       int defidx, int id)
{
    HWND c = make_ctl(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST |
                      WS_VSCROLL, x, y, w, 240, id);
    int i;
    for (i = 0; i < nchoices; i++)
        SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)choices[i].label);
    SendMessageW(c, CB_SETCURSEL, defidx, 0);
    return c;
}
static const wchar_t *combo_value(HWND c, const Choice *choices, int nchoices)
{
    int idx = (int)SendMessageW(c, CB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= nchoices) return choices[0].value;
    return choices[idx].value;
}
static double entry_double(HWND ed, double dflt, int *ok)
{
    wchar_t buf[128];
    wchar_t *e = NULL;
    double v;
    *ok = 0;
    GetWindowTextW(ed, buf, 128);
    if (!buf[0]) return dflt;
    v = wcstod(buf, &e);
    if (e == buf || *e) return dflt;
    *ok = 1;
    return v;
}

/* ---------------- window creation ---------------- */

#define CLIENT_W 960
#define CLIENT_H 672

static HWND make_label(int x, int y, int w, const wchar_t *text)
{
    return make_ctl(L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, 26, 0);
}
static HWND make_label_b(int x, int y, int w, const wchar_t *text)
{
    return make_ctl_ex2(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, 26, 0, g_font_bold);
}
static HWND make_entry(int x, int y, int w, const wchar_t *text, int id)
{
    return make_ctl_ex2(WS_EX_CLIENTEDGE, L"EDIT", text,
                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, x, y, w, 30, id, g_font);
}
static HWND make_check(int x, int y, int w, const wchar_t *text, int id, int checked)
{
    HWND c = make_ctl(L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                      x, y, w, 28, id);
    if (checked) SendMessageW(c, BM_SETCHECK, BST_CHECKED, 0);
    return c;
}
static HWND make_button(int x, int y, int w, const wchar_t *text, int id)
{
    return make_ctl(L"BUTTON", text, WS_CHILD | WS_VISIBLE, x, y, w, 34, id);
}

static HWND create_main_window(void)
{
    WNDCLASSEXW wc = {0};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, CLIENT_W, CLIENT_H};
    int ww, wh, sw, sh, x, y;
    HWND hwnd;

    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = NULL; /* filled by caller via extern below */
    extern LRESULT CALLBACK agv_wnd_proc(HWND, UINT, WPARAM, LPARAM);
    wc.lpfnWndProc = agv_wnd_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"AgvEncoderWnd";
    wc.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APPICON));
    wc.hIconSm = wc.hIcon;
    if (!g_bg_brush) g_bg_brush = CreateSolidBrush(RGB(255, 255, 255));
    wc.hbrBackground = g_bg_brush;
    RegisterClassExW(&wc);
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    ww = wr.right - wr.left;
    wh = wr.bottom - wr.top;
    sw = GetSystemMetrics(SM_CXSCREEN);
    sh = GetSystemMetrics(SM_CYSCREEN);
    x = (sw - ww) / 2;
    y = (sh - wh) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE_W, style, x, y, ww, wh,
                           NULL, NULL, wc.hInstance, NULL);
    return hwnd;
}

static void gui_build_controls(HWND hwnd)
{
    g_hwnd = hwnd;
    if (!g_bg_brush) g_bg_brush = CreateSolidBrush(RGB(255, 255, 255));
    if (!g_white_brush) g_white_brush = CreateSolidBrush(RGB(255, 255, 255));
    g_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_font_bold = CreateFontW(-16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_font_log = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    make_label_b(12, 6, 936, L"DSSMM .AGV Video Studio");
    make_label(12, 30, 936, L"Add one or more videos, pick settings, then Encode.");

    /* settings: label-above-control columns (aligned starts/ends) */
    make_label(12, 56, 210, L"Frame Rate");
    g_cmb_fps = make_combo(12, 78, 210, FPS_CHOICES, 7, 0, ID_CMB_FPS);
    SendMessageW(g_cmb_fps, CB_SETDROPPEDWIDTH, 270, 0);
    make_label(234, 56, 300, L"Aspect");
    g_cmb_aspect = make_combo(234, 78, 300, ASPECT_CHOICES, 8, 0, ID_CMB_ASPECT);
    SendMessageW(g_cmb_aspect, CB_SETDROPPEDWIDTH, 340, 0);
    make_label(546, 56, 200, L"Bitrate (kbps)");
    g_ed_kbps = make_entry(546, 78, 90, L"150", ID_ED_KBPS);
    g_chk_auto = make_check(644, 80, 64, L"Auto", ID_CHK_AUTO, 0);
    g_chk_boost = make_check(720, 80, 228, L"Audio Boost", ID_CHK_BOOST, 0);

    make_label(12, 112, 210, L"Audio Rate");
    g_cmb_audio = make_combo(12, 134, 210, AUDIO_CHOICES, 4, 0, ID_CMB_AUDIO);
    SendMessageW(g_cmb_audio, CB_SETDROPPEDWIDTH, 270, 0);
    make_label(234, 112, 300, L"Subtitle Track");
    g_cmb_subtrack = make_combo(234, 134, 300, SUBTRACK_CHOICES, 8, 0, ID_CMB_SUBTRACK);
    SendMessageW(g_cmb_subtrack, CB_SETDROPPEDWIDTH, 270, 0);
    make_label(546, 112, 402, L"Output Format");
    g_cmb_format = make_combo(546, 134, 402, FORMAT_CHOICES, 3, 0, ID_CMB_FORMAT);
    SendMessageW(g_cmb_format, CB_SETDROPPEDWIDTH, 300, 0);

    make_label(12, 168, 90, L"Contrast");
    g_ed_contrast = make_entry(12, 190, 90, L"1.10", ID_ED_CONTRAST);
    make_label(114, 168, 90, L"Saturation");
    g_ed_saturation = make_entry(114, 190, 90, L"1.25", ID_ED_SATURATION);
    make_label(216, 168, 90, L"Sub Height %");
    g_ed_subh = make_entry(216, 190, 90, L"8.0", ID_ED_SUBH);
    make_label(318, 168, 70, L"Outline");
    g_ed_subol = make_entry(318, 190, 70, L"2", ID_ED_SUBOL);
    g_chk_vertical = make_check(400, 194, 190, L"Vertical (TATE)", ID_CHK_VERTICAL, 0);

    g_chk_subs = make_check(12, 226, 180, L"Include Subtitles", ID_CHK_SUBS, 0);
    g_chk_white = make_check(216, 226, 160, L"Plain White Subs", ID_CHK_WHITE, 0);
    g_chk_voice = make_check(400, 226, 180, L"Voice Compression", ID_CHK_VOICE, 0);
    g_chk_overwrite = make_check(592, 226, 180, L"Overwrite Existing", ID_CHK_OVERWRITE, 0);
    g_chk_live = make_check(780, 226, 168, L"Live Action +30%", ID_CHK_LIVE, 0);
    /* NOTE: the Live Action toggle existed in the Python GUI but was
     * never read by its settings pipeline (dead checkbox); kept for
     * layout parity and likewise ignored here. */

    /* queue buttons + list */
    make_button(12, 260, 130, L"Add Videos\u2026", ID_BTN_ADD);
    make_button(150, 260, 130, L"Add Folder\u2026", ID_BTN_ADDFOLDER);
    make_button(288, 260, 160, L"Remove Selected", ID_BTN_REMOVE);
    make_button(456, 260, 130, L"Clear Queue", ID_BTN_CLEAR);
    g_lst_queue = make_ctl_ex2(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                               WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
                               12, 300, 936, 100, ID_LIST, g_font);

    /* output folder row */
    make_label(12, 410, 118, L"Output Folder:");
    g_ed_outdir = make_entry(134, 406, 536, L"", ID_ED_OUTDIR);
    make_button(678, 406, 100, L"Browse\u2026", ID_BTN_BROWSE);
    make_button(786, 406, 80, L"Open", ID_BTN_OPEN);

    /* actions + status */
    g_btn_encode = make_button(12, 444, 170, L"Encode", ID_ENCODE);
    g_btn_cancel = make_button(190, 444, 130, L"Cancel", ID_CANCEL);
    EnableWindow(g_btn_encode, FALSE);
    EnableWindow(g_btn_cancel, FALSE);
    g_status = make_label(332, 448, 616, L"");

    g_progress = CreateWindowExW(WS_EX_CLIENTEDGE, PROGRESS_CLASSW, NULL,
                                 WS_CHILD | WS_VISIBLE, 12, 484, 936, 16, hwnd,
                                 (HMENU)(INT_PTR)ID_PROGRESS, GetModuleHandleW(NULL), NULL);
    SendMessageW(g_progress, PBM_SETRANGE, 0, MAKELPARAM(0, 1000));
    SendMessageW(g_progress, PBM_SETPOS, 0, 0);

    g_log = make_ctl_ex2(WS_EX_CLIENTEDGE, L"EDIT", L"",
                         WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                         ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                         12, 508, 936, 130, ID_EDIT_LOG, g_font_log);
    /* Raise the EDIT text limit: the default (~32K chars) silently
     * truncates appends mid-line on long batches. */
    SendMessageW(g_log, EM_SETLIMITTEXT, 16 * 1024 * 1024, 0);

    {
        HWND foot = make_ctl(L"STATIC",
                             L"AGV encoder by argie (CC0), with a local vertical-video addition. FFmpeg is GPLv3.",
                             WS_CHILD | WS_VISIBLE | SS_CENTER, 12, 646, 936, 20, 0);
        (void)foot;
    }
    DragAcceptFiles(hwnd, TRUE);
}

/* ---------------- queue management ---------------- */


static int has_suffix_w2(const wchar_t *s, const wchar_t *suf)
{
    size_t ls = wcslen(s), lf = wcslen(suf);
    return ls >= lf && _wcsicmp(s + ls - lf, suf) == 0;
}

static wchar_t *gui_make_absolute(const wchar_t *p)
{
    /* heap buffer: 32768 wchars would be a 64 KB stack frame */
    wchar_t *buf = (wchar_t *)xmalloc(32768 * sizeof(wchar_t));
    DWORD n = GetFullPathNameW(p, 32768, buf, NULL);
    wchar_t *r;
    if (!n || n >= 32768) r = xstrdup(p);
    else r = xstrdup(buf);
    free(buf);
    return r;
}

static int path_is_video_ext(const wchar_t *p)
{
    static const wchar_t *exts[] = {
        L".mp4", L".mkv", L".webm", L".avi", L".mov", L".qt", L".m4v",
        L".mpg", L".mpeg", L".mpe", L".mpv", L".m2v", L".m1v", L".mp2v",
        L".ts", L".mts", L".m2ts", L".vob", L".evo", L".wmv", L".asf",
        L".flv", L".f4v", L".3gp", L".3g2", L".ogv", L".ogm", L".divx",
        L".rm", L".rmvb", L".dv", L".amv", L".mxf", NULL
    };
    int i;
    for (i = 0; exts[i]; i++)
        if (has_suffix_w2(p, exts[i])) return 1;
    return 0;
}

static int path_is_sub_ext(const wchar_t *p)
{
    return has_suffix_w2(p, L".ass") || has_suffix_w2(p, L".ssa") ||
           has_suffix_w2(p, L".srt") || has_suffix_w2(p, L".vtt");
}

static wchar_t *pair_sub_for_video(const wchar_t *video)
{
    static const wchar_t *exts[] = {L".ass", L".ssa", L".srt", L".vtt"};
    const wchar_t *slash = wcsrchr(video, L'\\');
    const wchar_t *slash2 = wcsrchr(video, L'/');
    const wchar_t *bn;
    const wchar_t *dot;
    WStr stem_part;
    int i;
    if (slash2 && (!slash || slash2 > slash)) slash = slash2;
    bn = slash ? slash + 1 : video;
    dot = wcsrchr(bn, L'.');
    wstr_init(&stem_part);
    if (slash) wstr_catn(&stem_part, video, (size_t)(slash - video) + 1);
    wstr_catn(&stem_part, bn, dot ? (size_t)(dot - bn) : wcslen(bn));
    for (i = 0; i < 4; i++) {
        WStr cand;
        wstr_init(&cand);
        wstr_cat(&cand, stem_part.buf);
        wstr_cat(&cand, exts[i]);
        if (file_size_of(cand.buf) != UINT64_MAX) {
            free(stem_part.buf);
            return cand.buf;
        }
        free(cand.buf);
    }
    free(stem_part.buf);
    return NULL;
}

static void queue_add_paths(wchar_t **paths, int npaths)
{
    /* subs by stem from the dropped set */
    typedef struct { wchar_t *stem_low; wchar_t *path; } StemSub;
    StemSub *subs = NULL;
    size_t nsubs = 0, subcap = 0;
    int added = 0, i;
    for (i = 0; i < npaths; i++) {
        if (path_is_sub_ext(paths[i])) {
            const wchar_t *bn = base_name_w(paths[i]);
            const wchar_t *dot = wcsrchr(bn, L'.');
            size_t sl = dot ? (size_t)(dot - bn) : wcslen(bn);
            wchar_t *stem = wcsdup_range(bn, sl);
            size_t z;
            for (z = 0; stem[z]; z++) stem[z] = (wchar_t)towlower(stem[z]);
            if (nsubs == subcap) {
                subcap = subcap ? subcap * 2 : 16;
                subs = (StemSub *)realloc(subs, subcap * sizeof(StemSub));
            }
            subs[nsubs].stem_low = stem;
            subs[nsubs].path = xstrdup(paths[i]);
            nsubs++;
        }
    }
    for (i = 0; i < npaths; i++) {
        wchar_t *v = paths[i];
        wchar_t *abs_v;
        wchar_t *sub = NULL;
        int dup = 0, j;
        if (path_is_sub_ext(v)) continue;
        abs_v = gui_make_absolute(v);
        if (!path_is_video_ext(abs_v)) { free(abs_v); continue; }
        for (j = 0; j < g_nitems; j++)
            if (!wcscmp(g_items[j].video, abs_v)) dup = 1;
        if (dup) { free(abs_v); continue; }
        {
            const wchar_t *bn = base_name_w(abs_v);
            const wchar_t *dot = wcsrchr(bn, L'.');
            size_t sl = dot ? (size_t)(dot - bn) : wcslen(bn);
            wchar_t *stem = wcsdup_range(bn, sl);
            size_t z;
            for (z = 0; stem[z]; z++) stem[z] = (wchar_t)towlower(stem[z]);
            for (j = 0; j < (int)nsubs; j++)
                if (!wcscmp(subs[j].stem_low, stem)) { sub = xstrdup(subs[j].path); break; }
            free(stem);
        }
        if (!sub) sub = pair_sub_for_video(abs_v);
        if (g_nitems == g_items_cap) {
            g_items_cap = g_items_cap ? g_items_cap * 2 : 32;
            g_items = (QItem *)realloc(g_items, g_items_cap * sizeof(QItem));
        }
        g_items[g_nitems].video = abs_v;
        g_items[g_nitems].sub = sub;
        g_items[g_nitems].status = Q_QUEUED;
        {
            uint64_t sz = file_size_of(abs_v);
            WStr msg;
            wstr_init(&msg);
            wstr_cat(&msg, L"Queued: ");
            wstr_cat(&msg, base_name_w(abs_v));
            if (sz >= 1024 * 1024) {
                wchar_t num[64];
                _snwprintf(num, 64, L" (%.1f MiB)", (double)sz / (1024.0 * 1024.0));
                wstr_cat(&msg, num);
            } else if (sz != UINT64_MAX) {
                wchar_t num[64];
                _snwprintf(num, 64, L" (%llu B)", (unsigned long long)sz);
                wstr_cat(&msg, num);
            }
            if (sub) {
                wstr_cat(&msg, L" + ");
                wstr_cat(&msg, base_name_w(sub));
            }
            wstr_cat(&msg, L"\n");
            append_log_w(msg.buf);
            free(msg.buf);
        }
        /* Increment first so queue_refresh_item's bounds check passes,
         * and pass a real (empty) string: LB_ADDSTRING with a NULL
         * lParam faults inside user32 on Windows (Wine tolerates it). */
        g_nitems++;
        SendMessageW(g_lst_queue, LB_ADDSTRING, 0, (LPARAM)L"");
        queue_refresh_item(g_nitems - 1);
        added++;
    }
    for (i = 0; i < (int)nsubs; i++) { free(subs[i].stem_low); free(subs[i].path); }
    free(subs);
    if (!added && npaths > 0)
        append_log_w(L"No new videos added (unsupported type or already queued).\n");
    EnableWindow(g_btn_encode, g_nitems > 0 && !g_encoding);
}

static void queue_remove_selected(void)
{
    int idx;
    if (g_encoding || !g_nitems) return;
    idx = (int)SendMessageW(g_lst_queue, LB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= g_nitems) idx = g_nitems - 1;
    free(g_items[idx].video);
    free(g_items[idx].sub);
    memmove(&g_items[idx], &g_items[idx + 1], (g_nitems - idx - 1) * sizeof(QItem));
    g_nitems--;
    SendMessageW(g_lst_queue, LB_RESETCONTENT, 0, 0);
    {
        int i;
        for (i = 0; i < g_nitems; i++) {
            SendMessageW(g_lst_queue, LB_ADDSTRING, 0, (LPARAM)L"");
            queue_refresh_item(i);
        }
    }
    EnableWindow(g_btn_encode, g_nitems > 0 && !g_encoding);
}

static void queue_clear(void)
{
    int i;
    if (g_encoding) return;
    for (i = 0; i < g_nitems; i++) { free(g_items[i].video); free(g_items[i].sub); }
    g_nitems = 0;
    SendMessageW(g_lst_queue, LB_RESETCONTENT, 0, 0);
    SetWindowTextW(g_status, L"");
    EnableWindow(g_btn_encode, FALSE);
}

/* ---------------- settings -> options ---------------- */

static double entry_or_default(HWND ed, double dflt)
{
    int ok;
    double v = entry_double(ed, dflt, &ok);
    return ok ? v : dflt;
}

static void settings_to_options(AgvOptions *opt)
{
    const wchar_t *fpsv = combo_value(g_cmb_fps, FPS_CHOICES, 7);
    const wchar_t *aspv = combo_value(g_cmb_aspect, ASPECT_CHOICES, 8);
    const wchar_t *audv = combo_value(g_cmb_audio, AUDIO_CHOICES, 4);
    const wchar_t *subv = combo_value(g_cmb_subtrack, SUBTRACK_CHOICES, 8);
    const wchar_t *fmtv = combo_value(g_cmb_format, FORMAT_CHOICES, 3);
    wchar_t outbuf[32768];

    agv_options_init(opt);
    if (wcscmp(fpsv, L"original") != 0) {
        wchar_t *e = NULL;
        double v = wcstod(fpsv, &e);
        if (e && *e == 0 && v > 0) opt->fps = v;
    }
    {
        const wchar_t *bar = wcschr(aspv, L'|');
        if (bar) {
            size_t n = (size_t)(bar - aspv);
            if (n > 31) n = 31;
            memcpy(opt->ar, aspv, n * sizeof(wchar_t));
            opt->ar[n] = 0;
            opt->letterbox = wcscmp(bar + 1, L"fit") == 0;
        } else {
            wcscpy(opt->ar, aspv);
        }
    }
    if (SendMessageW(g_chk_auto, BM_GETCHECK, 0, 0) != BST_CHECKED) {
        int ok;
        double v = entry_double(g_ed_kbps, 0.0, &ok);
        if (ok && v > 0) opt->kbps = v;
    }
    opt->contrast = entry_or_default(g_ed_contrast, 1.10);
    opt->saturation = entry_or_default(g_ed_saturation, 1.25);
    opt->sub_height = entry_or_default(g_ed_subh, 8.5);
    opt->sub_outline = entry_or_default(g_ed_subol, 2.0);
    opt->no_subs = SendMessageW(g_chk_subs, BM_GETCHECK, 0, 0) != BST_CHECKED;
    opt->keep_sub_colors = SendMessageW(g_chk_white, BM_GETCHECK, 0, 0) != BST_CHECKED;
    opt->voice = SendMessageW(g_chk_voice, BM_GETCHECK, 0, 0) == BST_CHECKED;
    /* Boost Audio: +20% level via the core volume multiplier (default 1.0) */
    if (SendMessageW(g_chk_boost, BM_GETCHECK, 0, 0) == BST_CHECKED) opt->volume = 1.2;
    opt->vertical = SendMessageW(g_chk_vertical, BM_GETCHECK, 0, 0) == BST_CHECKED;
    opt->overwrite = SendMessageW(g_chk_overwrite, BM_GETCHECK, 0, 0) == BST_CHECKED;
    /* live_action: read by the Python GUI but never used downstream
     * (dead toggle preserved for layout parity). */
    opt->audio_rate = (int)wcstol(audv, NULL, 10);
    if (wcscmp(subv, L"auto") != 0) wcscpy(opt->sub_lang, subv);
    if (!wcscmp(fmtv, L"gba")) opt->format = 1;
    else if (!wcscmp(fmtv, L"both")) opt->format = 2;
    else opt->format = 0;
    GetWindowTextW(g_ed_outdir, outbuf, 32768);
    opt->out_dir = outbuf[0] ? xstrdup(outbuf) : NULL;
    opt->subs = NULL;
}

/* ---------------- worker ---------------- */

typedef struct {
    wchar_t **videos;
    wchar_t **subs;
    int n;
    AgvOptions opt;
    wchar_t *staged_ffmpeg;
    uint8_t *stub;
    size_t stub_len;
} WorkerArgs;

static void worker_log(void *ctx, const wchar_t *msg)
{
    wchar_t *copy = xstrdup(msg);
    (void)ctx;
    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_LOG, 0, (LPARAM)copy);
    else free(copy);
}

static void worker_prog(void *ctx, int overall_permille, const wchar_t *status)
{
    WorkerArgs *wa = (WorkerArgs *)ctx;
    wchar_t buf[1024];
    (void)status;
    if (!g_hwnd) return;
    if (wa->n > 0) {
        /* batch_index is maintained by the core before each file */
        const wchar_t *bn = wa->videos[0];
        (void)bn;
    }
    _snwprintf(buf, 1024, L"%d", overall_permille);
    PostMessageW(g_hwnd, WM_APP_PROGRESS, (WPARAM)overall_permille, 0);
    (void)buf;
}

static void worker_item(void *ctx, int index, int result)
{
    (void)ctx;
    if (g_hwnd)
        PostMessageW(g_hwnd, WM_APP_ITEM, (WPARAM)index, (LPARAM)(result + 1));
}

static void free_worker_args(WorkerArgs *wa);
static DWORD WINAPI encode_thread(LPVOID arg)
{
    WorkerArgs *wa = (WorkerArgs *)arg;
    AgvHooks hk;
    memset(&hk, 0, sizeof(hk));
    hk.ffmpeg = wa->staged_ffmpeg;
    hk.stub = wa->stub;
    hk.stub_len = wa->stub_len;
    hk.log_ctx = wa;
    hk.log_fn = worker_log;
    hk.prog_ctx = wa;
    hk.prog_fn = worker_prog;
    hk.item_done_fn = worker_item;
    hk.cancel_flag = &g_cancel;
    agv_encode_files((const wchar_t *const *)wa->videos,
                     (const wchar_t *const *)wa->subs,
                     wa->n, &wa->opt, &hk);
    if (wa->staged_ffmpeg) DeleteFileW(wa->staged_ffmpeg);
    if (g_hwnd) PostMessageW(g_hwnd, WM_APP_DONE, g_cancel ? 1 : 0, 0);
    free_worker_args(wa);
    return 0;
}

static void free_worker_args(WorkerArgs *wa)
{
    int i;
    if (!wa) return;
    for (i = 0; i < wa->n; i++) { free(wa->videos[i]); free(wa->subs ? wa->subs[i] : NULL); }
    free(wa->videos);
    free(wa->subs);
    free(wa->opt.out_dir);
    free(wa->staged_ffmpeg);
    free(wa->stub);
    free(wa);
}

static void start_encode(void)
{
    WorkerArgs *wa;
    wchar_t *out_base;
    int i;
    if (g_encoding || !g_nitems) return;
    for (i = 0; i < g_nitems; i++)
        if (g_items[i].status == Q_ERROR || g_items[i].status == Q_CANCELLED) {
            g_items[i].status = Q_QUEUED;
            queue_refresh_item(i);
        }
    wa = (WorkerArgs *)calloc(1, sizeof(WorkerArgs));
    wa->n = g_nitems;
    {
        size_t nw = wa->n > 0 ? (size_t)wa->n : 1;
        wa->videos = (wchar_t **)calloc(nw, sizeof(wchar_t *));
        wa->subs = (wchar_t **)calloc(nw, sizeof(wchar_t *));
    }
    for (i = 0; i < wa->n; i++) {
        wa->videos[i] = xstrdup(g_items[i].video);
        wa->subs[i] = g_items[i].sub ? xstrdup(g_items[i].sub) : NULL;
    }
    settings_to_options(&wa->opt);

    if (wa->opt.out_dir && wa->opt.out_dir[0]) {
        out_base = xstrdup(wa->opt.out_dir);
    } else {
        const wchar_t *slash = wcsrchr(wa->videos[0], L'\\');
        out_base = slash ? wcsdup_range(wa->videos[0], (size_t)(slash - wa->videos[0]))
                         : xstrdup(L".");
    }
    mkdirs_w(out_base);
    wa->staged_ffmpeg = stage_ffmpeg(out_base, worker_log, wa);
    free(out_base);
    if (!wa->staged_ffmpeg) {
        append_log_w(L"ERROR: cannot stage bundled ffmpeg (see above).\n");
        free_worker_args(wa);
        return;
    }
    wa->stub = load_stub(&wa->stub_len);

    InterlockedExchange(&g_cancel, 0);
    g_encoding = 1;
    EnableWindow(g_btn_encode, FALSE);
    EnableWindow(g_btn_cancel, TRUE);
    SendMessageW(g_progress, PBM_SETPOS, 0, 0);
    SetWindowTextW(g_status, L"Encoding\u2026");
    append_log_w(L"\n");
    {
        wchar_t line[128];
        _snwprintf(line, 128, L"=== Encoding %d file(s) ===\n", wa->n);
        append_log_w(line);
    }
    g_worker = CreateThread(NULL, 0, encode_thread, wa, 0, NULL);
    if (!g_worker) {
        append_log_w(L"ERROR: cannot start the encoder thread.\n");
        g_encoding = 0;
        EnableWindow(g_btn_encode, TRUE);
        EnableWindow(g_btn_cancel, FALSE);
        free_worker_args(wa);
    }
}

static void cancel_encode(void)
{
    if (!g_encoding) return;
    InterlockedExchange(&g_cancel, 1);
    EnableWindow(g_btn_cancel, FALSE);
    SetWindowTextW(g_status, L"Cancelling...");
}

/* ---------------- dialogs + window proc ---------------- */

/* Parse a GetOpenFileNameW result buffer. Explorer-style format (MSDN):
 *   single selection: "C:\dir\file.ext" NUL          (no separator)
 *   multi selection:  "C:\dir" NUL "file1" NUL "file2" NUL NUL
 * Tell them apart by whether the character after the first string's NUL
 * is non-zero. Do NOT rebuild paths from nFileOffset chars: in the multi
 * case that range includes the separator NUL, embedding a NUL in every
 * reconstructed path (truncating it to the bare directory, extension
 * lost) -- that was the "No new videos added" multi-select bug.
 * The caller zero-fills the buffer so single picks are double-NUL
 * terminated too. Returns a malloc'd array of malloc'd paths. */
static wchar_t **parse_ofn_paths(const wchar_t *buf, size_t max_chars, int *out_n)
{
    wchar_t **arr = NULL;
    int n = 0, cap = 0;
    const wchar_t *second;
    if (out_n) *out_n = 0;
    if (!buf || !buf[0]) return NULL;
    second = buf + wcslen(buf) + 1;
    if (second >= buf + max_chars || !*second) {
        arr = (wchar_t **)xmalloc(sizeof(wchar_t *));
        arr[0] = xstrdup(buf);
        n = 1;
    } else {
        const wchar_t *p = second;
        while (p < buf + max_chars && *p) {
            if (n == cap) {
                cap = cap ? cap * 2 : 16;
                arr = (wchar_t **)realloc(arr, (size_t)cap * sizeof(wchar_t *));
            }
            arr[n++] = path_join(buf, p);
            p += wcslen(p) + 1;
        }
    }
    if (out_n) *out_n = n;
    return arr;
}

static void free_ofn_paths(wchar_t **arr, int n)
{
    int i;
    for (i = 0; i < n; i++) free(arr[i]);
    free(arr);
}

static void browse_add_videos(void)
{
    /* heap buffer: 65536 wchars (128 KB) must not be a stack frame --
     * the common dialog and shell call chain below it needs the stack */
    wchar_t *buf = (wchar_t *)xmalloc(65536 * sizeof(wchar_t));
    OPENFILENAMEW ofn;
    wchar_t **arr;
    int n = 0;
    memset(&ofn, 0, sizeof(ofn));
    memset(buf, 0, 65536 * sizeof(wchar_t));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrTitle = L"Select videos (and optional subtitle files)";
    ofn.lpstrFilter =
        L"Videos + subtitles\0*.mp4;*.mkv;*.webm;*.avi;*.mov;*.m4v;*.mpg;*.mpeg;*.ts;*.wmv;*.flv;*.3gp;*.ass;*.ssa;*.srt;*.vtt\0All files\0*.*\0\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 65536;
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) { free(buf); return; }
    arr = parse_ofn_paths(buf, 65536, &n);
    free(buf);
    if (arr && n) queue_add_paths(arr, n);
    free_ofn_paths(arr, n);
}

static void browse_add_folder(void)
{
    BROWSEINFOW bi;
    ITEMIDLIST *pidl;
    wchar_t *pathbuf = (wchar_t *)xmalloc(32768 * sizeof(wchar_t)); /* heap: no 64 KB stack frame */
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = L"Select folder containing videos";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) { free(pathbuf); return; }
    if (!SHGetPathFromIDListW(pidl, pathbuf)) { CoTaskMemFree(pidl); free(pathbuf); return; }
    CoTaskMemFree(pidl);
    {
        wchar_t *inputs[1];
        wchar_t **vids;
        int nv = 0, i;
        AgvHooks hk;
        memset(&hk, 0, sizeof(hk));
        inputs[0] = pathbuf;
        vids = agv_collect_videos(inputs, 1, 1, &nv, &hk);
        if (nv) queue_add_paths(vids, nv);
        else append_log_w(L"No videos found in that folder.\n");
        agv_free_paths(vids, nv);
        (void)i;
    }
    free(pathbuf);
}

static void browse_out_dir(void)
{
    BROWSEINFOW bi;
    ITEMIDLIST *pidl;
    wchar_t *pathbuf = (wchar_t *)xmalloc(32768 * sizeof(wchar_t)); /* heap: no 64 KB stack frame */
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = L"Select output folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) { free(pathbuf); return; }
    if (SHGetPathFromIDListW(pidl, pathbuf))
        SetWindowTextW(g_ed_outdir, pathbuf);
    free(pathbuf);
    CoTaskMemFree(pidl);
}

static void open_out_dir(void)
{
    wchar_t buf[32768];
    GetWindowTextW(g_ed_outdir, buf, 32768);
    if (!buf[0] && g_nitems > 0) {
        const wchar_t *slash = wcsrchr(g_items[0].video, L'\\');
        if (slash) {
            size_t n = (size_t)(slash - g_items[0].video);
            if (n >= 32768) n = 32767;
            memcpy(buf, g_items[0].video, n * sizeof(wchar_t));
            buf[n] = 0;
        }
    }
    if (buf[0] && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES)
        ShellExecuteW(NULL, L"open", buf, NULL, NULL, SW_SHOWNORMAL);
}

LRESULT CALLBACK agv_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        gui_build_controls(hwnd);
        return 0;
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
    case WM_COMMAND: {
        int id = LOWORD(wp);
        switch (id) {
        case ID_BTN_ADD: browse_add_videos(); break;
        case ID_BTN_ADDFOLDER: browse_add_folder(); break;
        case ID_BTN_REMOVE: queue_remove_selected(); break;
        case ID_BTN_CLEAR: queue_clear(); break;
        case ID_BTN_BROWSE: browse_out_dir(); break;
        case ID_BTN_OPEN: open_out_dir(); break;
        case ID_ENCODE: start_encode(); break;
        case ID_CANCEL: cancel_encode(); break;
        default: break;
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP hd = (HDROP)wp;
        UINT n = DragQueryFileW(hd, 0xFFFFFFFF, NULL, 0);
        UINT i;
        wchar_t **arr = (wchar_t **)calloc(n ? n : 1, sizeof(wchar_t *));
        for (i = 0; i < n; i++) {
            UINT len = DragQueryFileW(hd, i, NULL, 0);
            arr[i] = (wchar_t *)xmalloc((len + 1) * sizeof(wchar_t));
            DragQueryFileW(hd, i, arr[i], len + 1);
        }
        DragFinish(hd);
        /* expand folders via collect (files passed directly) */
        {
            wchar_t **paths = NULL;
            int npaths = 0, pcap = 0;
            UINT q;
            for (q = 0; q < n; q++) {
                DWORD at = GetFileAttributesW(arr[q]);
                if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) {
                    wchar_t *inputs[1];
                    wchar_t **vids;
                    int nv = 0, z;
                    AgvHooks hk;
                    memset(&hk, 0, sizeof(hk));
                    inputs[0] = arr[q];
                    vids = agv_collect_videos(inputs, 1, 1, &nv, &hk);
                    for (z = 0; z < nv; z++) {
                        if (npaths == pcap) { pcap = pcap ? pcap * 2 : 32; paths = (wchar_t **)realloc(paths, pcap * sizeof(wchar_t *)); }
                        paths[npaths++] = xstrdup(vids[z]);
                    }
                    agv_free_paths(vids, nv);
                } else {
                    if (npaths == pcap) { pcap = pcap ? pcap * 2 : 32; paths = (wchar_t **)realloc(paths, pcap * sizeof(wchar_t *)); }
                    paths[npaths++] = xstrdup(arr[q]);
                }
                free(arr[q]);
            }
            free(arr);
            if (npaths) queue_add_paths(paths, npaths);
            {
                int z;
                for (z = 0; z < npaths; z++) free(paths[z]);
            }
            free(paths);
        }
        return 0;
    }
    case WM_APP_LOG:
        append_log_w((const wchar_t *)lp);
        free((void *)lp);
        return 0;
    case WM_APP_PROGRESS:
        SendMessageW(g_progress, PBM_SETPOS, wp, 0);
        if (g_encoding) {
            wchar_t buf[128];
            _snwprintf(buf, 128, L"Encoding\u2026 %d%%", (int)wp / 10);
            SetWindowTextW(g_status, buf);
        }
        return 0;
    case WM_APP_ITEM: {
        int idx = (int)wp;
        int res = (int)lp - 1;
        if (idx >= 0 && idx < g_nitems) {
            g_items[idx].status = (res < 0) ? Q_CANCELLED : (res > 0 ? Q_DONE : Q_ERROR);
            queue_refresh_item(idx);
        }
        return 0;
    }
    case WM_APP_DONE: {
        int cancelled = (wp != 0);
        int done = 0, i;
        g_encoding = 0;
        EnableWindow(g_btn_encode, g_nitems > 0);
        EnableWindow(g_btn_cancel, FALSE);
        for (i = 0; i < g_nitems; i++) if (g_items[i].status == Q_DONE) done++;
        if (cancelled) {
            wchar_t buf[128];
            SetWindowTextW(g_status, L"Cancelled.");
            append_log_w(L"\n=== Encoding cancelled ===\n");
            (void)buf;
        } else {
            wchar_t buf[256];
            _snwprintf(buf, 256, L"Done: %d/%d encoded.", done, g_nitems);
            SetWindowTextW(g_status, buf);
            _snwprintf(buf, 256, L"\n=== Batch complete: %d/%d succeeded ===\n", done, g_nitems);
            append_log_w(buf);
        }
        if (g_worker) { CloseHandle(g_worker); g_worker = NULL; }
        if (g_close_pending) {
            g_close_pending = 0;
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_CLOSE:
        if (g_encoding) {
            g_close_pending = 1;
            cancel_encode();
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

/* ---------------- headless (--agv-encode) ---------------- */

static volatile LONG g_headless_cancel = 0;
static BOOL WINAPI headless_ctrl(DWORD type)
{
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT) {
        InterlockedExchange(&g_headless_cancel, 1);
        return TRUE;
    }
    return FALSE;
}

static void headless_log(void *ctx, const wchar_t *msg)
{
    size_t n;
    (void)ctx;
    n = wcslen(msg);
    console_write_w(msg);
    if (n == 0 || msg[n - 1] != L'\n') console_write_w(L"\n");
}

static void headless_prog(void *ctx, int overall_permille, const wchar_t *status)
{
    (void)ctx;
    (void)overall_permille;
    if (status && status[0]) console_write_w(status);
}

/* _clean() from apply_bat_env_defaults (wide version) */
static wchar_t *env_clean_w(const wchar_t *val)
{
    wchar_t *v;
    size_t len;
    if (!val) return xstrdup(L"");
    v = xstrdup(val);
    len = wcslen(v);
    /* strip */
    {
        size_t a = 0, b = len;
        while (a < b && iswspace((unsigned char)v[a])) a++;
        while (b > a && iswspace((unsigned char)v[b - 1])) b--;
        if (a || b < len) { memmove(v, v + a, (b - a) * sizeof(wchar_t)); v[b - a] = 0; len = b - a; }
    }
    while (len >= 2 && ((v[0] == L'"' && v[len - 1] == L'"') || (v[0] == L'\'' && v[len - 1] == L'\''))) {
        memmove(v, v + 1, (len - 2) * sizeof(wchar_t));
        v[len - 2] = 0;
        len -= 2;
        {
            size_t a = 0, b = len;
            while (a < b && iswspace((unsigned char)v[a])) a++;
            while (b > a && iswspace((unsigned char)v[b - 1])) b--;
            if (a || b < len) { memmove(v, v + a, (b - a) * sizeof(wchar_t)); v[b - a] = 0; len = b - a; }
        }
    }
    /* strip '"' then '\'' then ws (str.strip(chars) semantics) */
    {
        size_t a = 0, b = len;
        while (a < b && v[a] == L'"') a++;
        while (b > a && v[b - 1] == L'"') b--;
        while (a < b && v[a] == L'\'') a++;
        while (b > a && v[b - 1] == L'\'') b--;
        while (a < b && iswspace((unsigned char)v[a])) a++;
        while (b > a && iswspace((unsigned char)v[b - 1])) b--;
        if (a || b < len) { memmove(v, v + a, (b - a) * sizeof(wchar_t)); v[b - a] = 0; len = b - a; }
    }
    if (len > 3 && v[len - 1] == L'\\' && !(len >= 2 && v[len - 2] == L':')) {
        while (len > 0 && v[len - 1] == L'\\') v[--len] = 0;
    }
    return v;
}

static wchar_t *get_env_clean(const wchar_t *name)
{
    wchar_t buf[32768];
    DWORD n = GetEnvironmentVariableW(name, buf, 32768);
    if (!n) return xstrdup(L"");
    return env_clean_w(buf);
}

static int env_is_zero_or_auto(const wchar_t *v)
{
    return !v[0] || !_wcsicmp(v, L"0") || !_wcsicmp(v, L"auto") ||
           !_wcsicmp(v, L"source") || !_wcsicmp(v, L"none");
}

/* _float_env: env applies only when cur == default */
static double float_env(const wchar_t *key, double cur, double dflt, int *has)
{
    wchar_t *raw = get_env_clean(key);
    double r = cur;
    if (raw[0] && !env_is_zero_or_auto(raw)) {
        wchar_t *e = NULL;
        double f = wcstod(raw, &e);
        if (e && *e == 0 && cur == dflt) { r = f; *has = 1; }
    }
    free(raw);
    return r;
}

static void apply_env_defaults(AgvOptions *opt, wchar_t **inputs, int *ninputs,
                               int *has_fps, int *has_kbps, int *format_given)
{
    if (*ninputs == 0) {
        wchar_t *env_in = get_env_clean(L"INPUT_PATH");
        if (env_in[0] && wcscmp(env_in, L".") != 0) {
            inputs[0] = env_in;
            *ninputs = 1;
            env_in = NULL;
        }
        free(env_in);
    }
    if (!opt->out_dir) {
        wchar_t *env_out = get_env_clean(L"OUTPUT_DIR");
        if (env_out[0]) opt->out_dir = env_out;
        else free(env_out);
    }
    if (!*format_given) {
        wchar_t *ff = get_env_clean(L"FORMAT_FLAG");
        wchar_t *lc = xwdup_lower(ff);
        if (wcsstr(lc, L"both")) { opt->format = 2; *format_given = 1; }
        else if (wcsstr(lc, L"gba")) { opt->format = 1; *format_given = 1; }
        else if (wcsstr(lc, L"agv")) { opt->format = 0; *format_given = 1; }
        free(ff);
        free(lc);
    }
    opt->kbps = float_env(L"KBPS", opt->kbps, 0.0, has_kbps);
    {
        wchar_t *raw = get_env_clean(L"FPS");
        if (!*has_fps && raw[0] && !env_is_zero_or_auto(raw)) {
            wchar_t *e = NULL;
            double f = wcstod(raw, &e);
            if (e && *e == 0 && f > 0) { opt->fps = f; *has_fps = 1; }
        }
        free(raw);
    }
    {
        int dummy = 0;
        double nv;
        nv = float_env(L"VOLUME", opt->volume, 1.0, &dummy);
        if (!dummy) {} else opt->volume = nv;
        dummy = 0;
        nv = float_env(L"BASS_BOOST", opt->bass_boost, 1.0, &dummy);
        if (dummy) opt->bass_boost = nv;
        dummy = 0;
        nv = float_env(L"CONTRAST", opt->contrast, 1.10, &dummy);
        if (dummy) opt->contrast = nv;
        dummy = 0;
        nv = float_env(L"SATURATION", opt->saturation, 1.25, &dummy);
        if (dummy) opt->saturation = nv;
        dummy = 0;
        nv = float_env(L"SUB_HEIGHT", opt->sub_height, 8.5, &dummy);
        if (dummy) opt->sub_height = nv;
        dummy = 0;
        nv = float_env(L"SUB_OUTLINE", opt->sub_outline, 2.0, &dummy);
        if (dummy) opt->sub_outline = nv;
    }
    {
        wchar_t *env_ar = get_env_clean(L"ASPECT");
        if (!wcscmp(opt->ar, L"auto") && env_ar[0]) {
            wcsncpy(opt->ar, env_ar, 31);
            opt->ar[31] = 0;
        }
        free(env_ar);
    }
    {
        wchar_t *env_font = get_env_clean(L"SUB_FONT");
        if (env_font[0] && !strcmp(opt->sub_font, "Arial")) {
            size_t q;
            for (q = 0; env_font[q] && q < sizeof(opt->sub_font) - 1; q++)
                opt->sub_font[q] = (char)(env_font[q] < 128 ? env_font[q] : (wchar_t)'?');
            opt->sub_font[q] = 0;
        }
        free(env_font);
    }
    {
        wchar_t *env_sl = get_env_clean(L"SUB_LANG");
        if (env_sl[0] && !wcscmp(opt->sub_lang, L"eng")) {
            wcsncpy(opt->sub_lang, env_sl, 63);
            opt->sub_lang[63] = 0;
        }
        free(env_sl);
    }
    {
        wchar_t *v;
        v = get_env_clean(L"LETTERBOX"); if (!wcscmp(v, L"1")) opt->letterbox = 1; free(v);
        v = get_env_clean(L"KEEP_SUB_COLORS"); if (!wcscmp(v, L"1")) opt->keep_sub_colors = 1; free(v);
        v = get_env_clean(L"NO_SUBS"); if (!wcscmp(v, L"1")) opt->no_subs = 1; free(v);
        v = get_env_clean(L"OVERWRITE"); if (!wcscmp(v, L"1")) opt->overwrite = 1; free(v);
        v = get_env_clean(L"NO_RECURSIVE"); if (!wcscmp(v, L"1")) opt->no_recursive = 1; free(v);
        v = get_env_clean(L"VOICE_COMP"); if (!wcscmp(v, L"1")) opt->voice = 1; free(v);
        v = get_env_clean(L"AUDIO_RATE");
        if (v[0]) {
            int alldig = 1;
            size_t q;
            for (q = 0; v[q]; q++) if (!iswdigit((unsigned char)v[q])) alldig = 0;
            if (alldig) opt->audio_rate = (int)wcstol(v, NULL, 10);
        }
        free(v);
    }
}

static void headless_usage(void)
{
    console_write_w(L"usage: AGV-Encoder.exe --agv-encode [options] inputs...\n"
                    L"  -o, --out-dir DIR        output folder (default: video folder)\n"
                    L"  --kbps/--bitrate-kbps N  target video bitrate (default auto)\n"
                    L"  --fps N                  target framerate (default auto)\n"
                    L"  --rate N                 audio rate: 10512/13379/16384/18157/21024\n"
                    L"  --voice                  voice compression\n"
                    L"  --volume F               audio volume multiplier\n"
                    L"  --bass-boost F           sub-bass exciter amount\n"
                    L"  --contrast F  --saturation F\n"
                    L"  --letterbox              preserve frame with black bars\n"
                    L"  --vertical               rotate 90 deg CCW (TATE)\n"
                    L"  --ar/--aspect A          auto/16:9/4:3/3:2/square\n"
                    L"  --subs FILE              explicit subtitle file\n"
                    L"  --no-subs                disable subtitle burn-in\n"
                    L"  --sub-height F  --sub-outline F  --sub-font NAME  --sub-lang L\n"
                    L"  --keep-sub-colors        keep original .ass colors\n"
                    L"  --gba  --agv  --both     output format\n"
                    L"  --max-rom-mb F           max .gba ROM size in MiB\n"
                    L"  --no-recursive           scan top level only\n"
                    L"  --overwrite              re-encode existing outputs\n");
}

static int headless_main(int argc, wchar_t **argv)
{
    AgvOptions opt;
    AgvHooks hk;
    wchar_t **inputs = NULL;
    int ninputs = 0, incap = 0;
    int has_fps = 0, has_kbps = 0, format_given = 0;
    wchar_t *staged = NULL;
    uint8_t *stub = NULL;
    size_t stub_len = 0;
    wchar_t **videos = NULL;
    int nvideos = 0;
    int i, rc = 0;

    AttachConsole(ATTACH_PARENT_PROCESS);
    SetConsoleCtrlHandler(headless_ctrl, TRUE);
    agv_options_init(&opt);

    for (i = 1; i < argc; i++) {
        const wchar_t *a = argv[i];
        const wchar_t *eq = NULL;
        wchar_t flagbuf[64];
        const wchar_t *val_inline = NULL;
        const wchar_t *flag = a;
        if (a[0] == L'-' && a[1]) {
            eq = wcschr(a, L'=');
            if (eq) {
                size_t fl = (size_t)(eq - a);
                if (fl > 63) fl = 63;
                memcpy(flagbuf, a, fl * sizeof(wchar_t));
                flagbuf[fl] = 0;
                flag = flagbuf;
                val_inline = eq + 1;
            }
        }
        if (!wcscmp(flag, L"-h") || !wcscmp(flag, L"--help")) {
            headless_usage();
            return 0;
        } else if (!wcscmp(flag, L"-o") || !wcscmp(flag, L"--out-dir")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --out-dir requires a value\n"); return 2; }
            opt.out_dir = xstrdup(v);
        } else if (!wcscmp(flag, L"--kbps") || !wcscmp(flag, L"--bitrate-kbps")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            wchar_t *e = NULL;
            if (!v) { console_write_w(L"error: --kbps requires a value\n"); return 2; }
            opt.kbps = wcstod(v, &e);
            if (e && *e == 0) has_kbps = 1; else { console_write_w(L"error: invalid kbps value\n"); return 2; }
        } else if (!wcscmp(flag, L"--fps")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            wchar_t *e = NULL;
            if (!v) { console_write_w(L"error: --fps requires a value\n"); return 2; }
            opt.fps = wcstod(v, &e);
            if (e && *e == 0) has_fps = 1; else { console_write_w(L"error: invalid fps value\n"); return 2; }
        } else if (!wcscmp(flag, L"--rate")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            long rv;
            if (!v) { console_write_w(L"error: --rate requires a value\n"); return 2; }
            rv = wcstol(v, NULL, 10);
            if (!(rv == 10512 || rv == 13379 || rv == 16384 || rv == 18157 || rv == 21024)) {
                wchar_t msg[256];
                _snwprintf(msg, 256, L"error: argument --rate: invalid choice: %ld (choose from 10512, 13379, 16384, 18157, 21024)\n", rv);
                console_write_w(msg);
                return 2;
            }
            opt.audio_rate = (int)rv;
        } else if (!wcscmp(flag, L"--voice")) {
            opt.voice = 1;
        } else if (!wcscmp(flag, L"--volume")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --volume requires a value\n"); return 2; }
            opt.volume = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--bass-boost")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --bass-boost requires a value\n"); return 2; }
            opt.bass_boost = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--contrast")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --contrast requires a value\n"); return 2; }
            opt.contrast = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--saturation")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --saturation requires a value\n"); return 2; }
            opt.saturation = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--letterbox")) {
            opt.letterbox = 1;
        } else if (!wcscmp(flag, L"--vertical")) {
            opt.vertical = 1;
        } else if (!wcscmp(flag, L"--ar") || !wcscmp(flag, L"--aspect")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --ar requires a value\n"); return 2; }
            wcsncpy(opt.ar, v, 31);
            opt.ar[31] = 0;
        } else if (!wcscmp(flag, L"--subs")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --subs requires a value\n"); return 2; }
            opt.subs = xstrdup(v);
        } else if (!wcscmp(flag, L"--no-subs")) {
            opt.no_subs = 1;
        } else if (!wcscmp(flag, L"--sub-height")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --sub-height requires a value\n"); return 2; }
            opt.sub_height = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--sub-outline")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --sub-outline requires a value\n"); return 2; }
            opt.sub_outline = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--sub-font")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            size_t q;
            if (!v) { console_write_w(L"error: --sub-font requires a value\n"); return 2; }
            for (q = 0; v[q] && q < sizeof(opt.sub_font) - 1; q++)
                opt.sub_font[q] = (char)(v[q] < 128 ? v[q] : (wchar_t)'?');
            opt.sub_font[q] = 0;
        } else if (!wcscmp(flag, L"--sub-lang")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --sub-lang requires a value\n"); return 2; }
            wcsncpy(opt.sub_lang, v, 63);
            opt.sub_lang[63] = 0;
        } else if (!wcscmp(flag, L"--keep-sub-colors")) {
            opt.keep_sub_colors = 1;
        } else if (!wcscmp(flag, L"--gba")) {
            opt.format = 1; format_given = 1;
        } else if (!wcscmp(flag, L"--agv")) {
            opt.format = 0; format_given = 1;
        } else if (!wcscmp(flag, L"--both")) {
            opt.format = 2; format_given = 1;
        } else if (!wcscmp(flag, L"--max-rom-mb")) {
            const wchar_t *v = val_inline ? val_inline : (i + 1 < argc ? argv[++i] : NULL);
            if (!v) { console_write_w(L"error: --max-rom-mb requires a value\n"); return 2; }
            opt.max_rom_mb = wcstod(v, NULL);
        } else if (!wcscmp(flag, L"--parts")) {
            if (!val_inline && i + 1 < argc) i++;   /* legacy, ignored */
        } else if (!wcscmp(flag, L"--no-recursive")) {
            opt.no_recursive = 1;
        } else if (!wcscmp(flag, L"--overwrite")) {
            opt.overwrite = 1;
        } else if (a[0] == L'-' && a[1] && wcscmp(a, L"--")) {
            wchar_t msg[512];
            _snwprintf(msg, 512, L"AGV-Encoder.exe --agv-encode: error: unrecognized arguments: %s\n", a);
            console_write_w(msg);
            headless_usage();
            return 2;
        } else {
            if (ninputs == incap) {
                incap = incap ? incap * 2 : 16;
                inputs = (wchar_t **)realloc(inputs, incap * sizeof(wchar_t *));
            }
            inputs[ninputs++] = xstrdup(a);
        }
    }

    apply_env_defaults(&opt, inputs, &ninputs, &has_fps, &has_kbps, &format_given);
    if (!has_fps) opt.fps = 0;
    if (!has_kbps) opt.kbps = 0;

    memset(&hk, 0, sizeof(hk));
    hk.log_fn = headless_log;
    hk.prog_fn = headless_prog;
    hk.cancel_flag = &g_headless_cancel;

    {
        int q;
        videos = agv_collect_videos(inputs, ninputs, !opt.no_recursive, &nvideos, &hk);
        for (q = 0; q < ninputs; q++) free(inputs[q]);
        free(inputs);
    }
    if (!nvideos) {
        console_write_w(L"No video files (.mp4, .mkv, .mpg, .mpeg, .mov, .avi, .webm, .wmv, .flv, .ts, .vob, .m4v) found in this folder!\n");
        console_write_w(L"Tip: Put agv_batch_encode.py inside your videos folder and run it, or pass a folder path:\n");
        console_write_w(L"  python agv_batch_encode.py \"C:/Users/You/My Videos\"\n");
        free(opt.out_dir);
        free(opt.subs);
        return 0;
    }

    {
        wchar_t *out_base;
        if (opt.out_dir && opt.out_dir[0]) {
            out_base = xstrdup(opt.out_dir);
        } else {
            const wchar_t *slash = wcsrchr(videos[0], L'\\');
            out_base = slash ? wcsdup_range(videos[0], (size_t)(slash - videos[0])) : xstrdup(L".");
        }
        mkdirs_w(out_base);
        staged = stage_ffmpeg(out_base, headless_log, NULL);
        free(out_base);
        if (!staged) {
            console_write_w(L"ERROR: cannot stage bundled ffmpeg.\n");
            agv_free_paths(videos, nvideos);
            free(opt.out_dir);
            free(opt.subs);
            return 1;
        }
    }
    stub = load_stub(&stub_len);
    hk.ffmpeg = staged;
    hk.stub = stub;
    hk.stub_len = stub_len;

    {
        AgvStats st = agv_encode_files((const wchar_t *const *)videos, NULL,
                                       nvideos, &opt, &hk);
        rc = st.cancelled ? 1 : 0;
    }
    DeleteFileW(staged);
    free(staged);
    free(stub);
    agv_free_paths(videos, nvideos);
    free(opt.out_dir);
    free(opt.subs);
    return rc;
}

/* ---------------- self-test ---------------- */

static int save_window_bmp(HWND hwnd, const wchar_t *path)
{
    RECT rc;
    int w, h, ok = 0;
    HDC mdc, scr_dc;
    HBITMAP bmp;
    HGDIOBJ old;
    POINT org = {0, 0};
    BOOL printed;
    GetClientRect(hwnd, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    mdc = CreateCompatibleDC(NULL);
    bmp = CreateCompatibleBitmap(mdc, w, h);
    old = SelectObject(mdc, bmp);
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    Sleep(250);
    ClientToScreen(hwnd, &org);
    scr_dc = GetDC(NULL);
    printed = scr_dc && BitBlt(mdc, 0, 0, w, h, scr_dc, org.x, org.y, SRCCOPY);
    if (scr_dc) ReleaseDC(NULL, scr_dc);
    if (printed) {
        BITMAPINFOHEADER bih = {0};
        DWORD imgbytes;
        unsigned char *bits;
        HDC scr = GetDC(hwnd);
        bih.biSize = sizeof(bih);
        bih.biWidth = w;
        bih.biHeight = -h;
        bih.biPlanes = 1;
        bih.biBitCount = 32;
        bih.biCompression = BI_RGB;
        imgbytes = (DWORD)w * h * 4;
        bits = (unsigned char *)xmalloc(imgbytes);
        if (GetDIBits(scr, bmp, 0, h, bits, (BITMAPINFO *)&bih, DIB_RGB_COLORS)) {
            BITMAPFILEHEADER bfh = {0};
            HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
            if (f != INVALID_HANDLE_VALUE) {
                DWORD wr;
                bfh.bfType = 0x4D42;
                bfh.bfSize = sizeof(bfh) + sizeof(bih) + imgbytes;
                bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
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
    SelectObject(mdc, old);
    DeleteObject(bmp);
    DeleteDC(mdc);
    return ok;
}

static void pump_messages_ms(int ms)
{
    DWORD end = GetTickCount() + (DWORD)ms;
    while (GetTickCount() < end) {
        MSG msg;
        DWORD now = GetTickCount();
        DWORD wait = now < end ? end - now : 0;
        DWORD r = MsgWaitForMultipleObjects(0, NULL, FALSE, wait, QS_ALLINPUT);
        if (r == WAIT_OBJECT_0) {
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) return;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
}

static FILE *st_result = NULL;
static int st_fails = 0;
static void st_check(int cond, const wchar_t *name, const wchar_t *detail)
{
    char dbuf[8192];
    wchar_t line[8192];
    if (detail && detail[0])
        _snwprintf(line, 8192, L"%s %s %s\n", cond ? L"PASS" : L"FAIL", name, detail);
    else
        _snwprintf(line, 8192, L"%s %s\n", cond ? L"PASS" : L"FAIL", name);
    if (!cond) st_fails++;
    {
        int need = WideCharToMultiByte(CP_UTF8, 0, line, -1, NULL, 0, NULL, NULL);
        if (need > 0) {
            if (need > (int)sizeof(dbuf)) {
                char *big = (char *)xmalloc(need);
                WideCharToMultiByte(CP_UTF8, 0, line, -1, big, need, NULL, NULL);
                fwrite(big, 1, need - 1, st_result);
                free(big);
            } else {
                WideCharToMultiByte(CP_UTF8, 0, line, -1, dbuf, need, NULL, NULL);
                fwrite(dbuf, 1, need - 1, st_result);
            }
        }
    }
    fflush(st_result);
}
#define ST_CHECK(cond, name, ...) do { \
    wchar_t _d[1024]; \
    _snwprintf(_d, 1024, __VA_ARGS__); \
    st_check((cond), (name), _d); \
} while (0)
#define ST_CHECK0(cond, name) st_check((cond), (name), L"")

static int text_extent_w(HDC dc, HFONT font, const wchar_t *s)
{
    SIZE sz = {0, 0};
    HGDIOBJ old = font ? SelectObject(dc, font) : NULL;
    GetTextExtentPoint32W(dc, s, (int)wcslen(s), &sz);
    if (old) SelectObject(dc, old);
    return (int)sz.cx;
}

static int count_residue(const wchar_t *dir)
{
    /* *.part, _gba_sub_tmp*, .agv_audio_*, .agv-ffmpeg.exe (top level) */
    int count = 0;
    WIN32_FIND_DATAW fd;
    wchar_t pat[32768];
    HANDLE hf;
    _snwprintf(pat, 32768, L"%s\\*", dir);
    hf = FindFirstFileW(pat, &fd);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    do {
        const wchar_t *n = fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (has_suffix_w2(n, L".part")) count++;
        else if (!_wcsnicmp(n, L"_gba_sub_tmp", 12)) count++;
        else if (!_wcsnicmp(n, L".agv_audio_", 11)) count++;
        else if (!_wcsicmp(n, L".agv-ffmpeg.exe")) count++;
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    return count;
}

static int selftest_main(const wchar_t *result_path, const wchar_t *folder,
                         const wchar_t *shot_path)
{
    HWND hwnd;
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    HDC dc;
    RECT wr, cr;
    int scr_w, scr_h, inside = 1;
    HWND c;

    InitCommonControlsEx(&icc);
    st_result = _wfopen(result_path, L"wb");
    if (!st_result) return 1;

    hwnd = create_main_window();
    if (!hwnd) {
        st_check(0, L"window-created", L"");
        fclose(st_result);
        return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    pump_messages_ms(700);

    GetWindowRect(hwnd, &wr);
    GetClientRect(hwnd, &cr);
    scr_w = GetSystemMetrics(SM_CXSCREEN);
    scr_h = GetSystemMetrics(SM_CYSCREEN);
    ST_CHECK((wr.right - wr.left) <= scr_w && (wr.bottom - wr.top) <= scr_h,
             L"window-fits-screen", L"%dx%d in %dx%d", wr.right - wr.left, wr.bottom - wr.top, scr_w, scr_h);

    for (c = GetWindow(hwnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        RECT r;
        POINT pt;
        GetWindowRect(c, &r);
        pt.x = r.left; pt.y = r.top;
        ScreenToClient(hwnd, &pt);
        if (pt.x < -2 || pt.y < -2 ||
            pt.x + (r.right - r.left) > cr.right + 2 ||
            pt.y + (r.bottom - r.top) > cr.bottom + 2)
            inside = 0;
    }
    ST_CHECK0(inside, L"all-controls-inside-client");

    {
        LRESULT lim = SendMessageW(g_log, EM_GETLIMITTEXT, 0, 0);
        ST_CHECK(lim >= 4 * 1024 * 1024, L"log-text-limit", L"%d >= 4M chars", (int)lim);
    }

    dc = GetDC(hwnd);
    {
        HWND combos[5] = {g_cmb_fps, g_cmb_aspect, g_cmb_audio, g_cmb_subtrack, g_cmb_format};
        const wchar_t *cnames[5] = {L"fps", L"aspect", L"audio", L"subtrack", L"format"};
        int ci;
        for (ci = 0; ci < 5; ci++) {
            HWND cb = combos[ci];
            RECT br;
            int cnt = (int)SendMessageW(cb, CB_GETCOUNT, 0, 0);
            int dw = (int)SendMessageW(cb, CB_GETDROPPEDWIDTH, 0, 0);
            int need = 0, i2;
            int sel = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
            for (i2 = 0; i2 < cnt; i2++) {
                wchar_t item[256];
                int ext;
                SendMessageW(cb, CB_GETLBTEXT, i2, (LPARAM)item);
                ext = text_extent_w(dc, g_font, item);
                if (ext > need) need = ext;
            }
            GetWindowRect(cb, &br);
            ST_CHECK(dw >= need + 8, L"combo-dropdown-width", L"%s dropped %d >= text %d", cnames[ci], dw, need);
            if (sel >= 0) {
                wchar_t item[256];
                int ext;
                SendMessageW(cb, CB_GETLBTEXT, sel, (LPARAM)item);
                ext = text_extent_w(dc, g_font, item);
                ST_CHECK((br.right - br.left) - 24 >= ext, L"combo-closed-text-fits",
                         L"%s avail=%d text=%d", cnames[ci], (br.right - br.left) - 24, ext);
            }
            (void)ci;
        }
    }
    /* button/checkbox text fits */
    for (c = GetWindow(hwnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        wchar_t cls[64], txt[256];
        RECT br;
        int ext;
        if (!GetClassNameW(c, cls, 64) || wcscmp(cls, L"BUTTON") != 0) continue;
        GetWindowTextW(c, txt, 256);
        if (!txt[0]) continue;
        ext = text_extent_w(dc, g_font, txt);
        GetWindowRect(c, &br);
        {
            DWORD style = (DWORD)GetWindowLongPtrW(c, GWL_STYLE);
            int is_check = (style & BS_TYPEMASK) == BS_AUTOCHECKBOX ||
                           (style & BS_TYPEMASK) == BS_AUTO3STATE;
            int needw = ext + (is_check ? 24 : 16);
            ST_CHECK((br.right - br.left) >= needw, L"button-text-fits", L"'%s' w=%d need=%d", txt, br.right - br.left, needw);
        }
    }
    ReleaseDC(hwnd, dc);

    /* Boost Audio tick box -> volume multiplier 1.2 (unchecked = 1.0) */
    {
        AgvOptions bopt;
        double v_off, v_on;
        settings_to_options(&bopt);
        v_off = bopt.volume;
        if (bopt.out_dir) free(bopt.out_dir);
        SendMessageW(g_chk_boost, BM_CLICK, 0, 0);
        settings_to_options(&bopt);
        v_on = bopt.volume;
        if (bopt.out_dir) free(bopt.out_dir);
        SendMessageW(g_chk_boost, BM_CLICK, 0, 0); /* restore unchecked */
        ST_CHECK(v_off > 0.99 && v_off < 1.01 && v_on > 1.19 && v_on < 1.21,
                 L"boost-audio-volume", L"off=%.2f on=%.2f", v_off, v_on);
    }

    if (shot_path) {
        int sok;
        pump_messages_ms(300);
        sok = save_window_bmp(hwnd, shot_path);
        ST_CHECK0(sok, L"screenshot-saved");
    }

    /* GetOpenFileNameW buffer parsing (Windows format, synthetic):
     * multi: dir\0name1\0name2\0\0 ; single: fullpath\0\0 (zero-filled) */
    {
        wchar_t mbuf[4096];
        wchar_t *exp1, *exp2, **marr;
        int mn = 0, mok;
        size_t fl = wcslen(folder);
        memset(mbuf, 0, sizeof(mbuf));
        wcscpy(mbuf, folder);
        wcscpy(mbuf + fl + 1, L"clip.mp4");
        wcscpy(mbuf + fl + 1 + wcslen(L"clip.mp4") + 1, L"second clip.mp4");
        exp1 = path_join(folder, L"clip.mp4");
        exp2 = path_join(folder, L"second clip.mp4");
        marr = parse_ofn_paths(mbuf, 4096, &mn);
        mok = marr && mn == 2 && !wcscmp(marr[0], exp1) && !wcscmp(marr[1], exp2) &&
              path_is_video_ext(marr[0]) && path_is_video_ext(marr[1]);
        ST_CHECK(mok, L"dialog-multiselect-parse", L"n=%d first='%s'", mn,
                 marr && mn > 0 ? marr[0] : L"(none)");
        free_ofn_paths(marr, mn);
        free(exp1);
        free(exp2);
    }
    {
        wchar_t sbuf[4096];
        wchar_t *exp1, **sarr;
        int sn = 0, sok2;
        memset(sbuf, 0, sizeof(sbuf));
        exp1 = path_join(folder, L"clip.mp4");
        wcscpy(sbuf, exp1);
        sarr = parse_ofn_paths(sbuf, 4096, &sn);
        sok2 = sarr && sn == 1 && !wcscmp(sarr[0], exp1) && path_is_video_ext(sarr[0]);
        ST_CHECK(sok2, L"dialog-single-parse", L"n=%d first='%s'", sn,
                 sarr && sn > 0 ? sarr[0] : L"(none)");
        free_ofn_paths(sarr, sn);
        free(exp1);
    }

    /* queue videos from folder (non-recursive) */
    {
        wchar_t *inputs[1];
        wchar_t **vids;
        int nv = 0, i;
        inputs[0] = (wchar_t *)folder;
        vids = agv_collect_videos(inputs, 1, 0, &nv, NULL);
        if (nv) queue_add_paths(vids, nv);
        agv_free_paths(vids, nv);
        ST_CHECK(g_nitems >= 1, L"file-list-populated", L"count=%d", g_nitems);
        {
            /* list row must show the file name (blank row = refresh skipped) */
            wchar_t row[512];
            int has_name;
            row[0] = 0;
            if (g_nitems >= 1)
                SendMessageW(g_lst_queue, LB_GETTEXT, 0, (LPARAM)row);
            has_name = wcsstr(row, L"clip.mp4") != NULL;
            ST_CHECK(has_name, L"queue-list-text", L"row0='%s'", row);
        }
        (void)i;
    }

    /* set output to <folder>\selftest-out and encode */
    {
        wchar_t outdir[32768];
        _snwprintf(outdir, 32768, L"%s\\selftest-out", folder);
        mkdirs_w(outdir);
        SetWindowTextW(g_ed_outdir, outdir);
    }
    {
        int saw_encoding = 0;
        DWORD t_end;
        SendMessageW(g_btn_encode, BM_CLICK, 0, 0);
        t_end = GetTickCount() + 900000;
        while (g_encoding && GetTickCount() < t_end) {
            saw_encoding = 1;
            pump_messages_ms(200);
        }
        pump_messages_ms(400);
        ST_CHECK0(saw_encoding, L"encoding-started");
        ST_CHECK0(!g_encoding, L"encode-finished");
    }
    {
        int valid = 0;
        if (g_nitems > 0) {
            wchar_t outdir[32768];
            const wchar_t *bn, *dot;
            wchar_t *stem;
            WStr wp;
            HANDLE hf;
            _snwprintf(outdir, 32768, L"%s\\selftest-out", folder);
            bn = base_name_w(g_items[0].video);
            dot = wcsrchr(bn, L'.');
            stem = wcsdup_range(bn, dot ? (size_t)(dot - bn) : wcslen(bn));
            wstr_init(&wp);
            wstr_cat(&wp, outdir); wstr_cat(&wp, L"\\"); wstr_cat(&wp, stem); wstr_cat(&wp, L".agv");
            hf = CreateFileW(wp.buf, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf != INVALID_HANDLE_VALUE) {
                char magic[4] = {0};
                DWORD got = 0;
                LARGE_INTEGER sz = {0};
                GetFileSizeEx(hf, &sz);
                ReadFile(hf, magic, 4, &got, NULL);
                if (sz.QuadPart > 1024 && got == 4 && !memcmp(magic, "AGV1", 4)) valid = 1;
                CloseHandle(hf);
            }
            ST_CHECK(valid, L"output-agv-valid", L"%s", wp.buf);
            {
                int residue = count_residue(outdir);
                ST_CHECK(residue == 0, L"no-tmp-residue", L"count=%d", residue);
            }
            free(stem);
            free(wp.buf);
        } else {
            ST_CHECK0(0, L"output-agv-valid");
        }
    }

    /* cancel phase: overwrite on, start, cancel quickly */
    if (g_nitems > 0) {
        wchar_t outdir[32768];
        _snwprintf(outdir, 32768, L"%s\\selftest-out", folder);
        SendMessageW(g_chk_overwrite, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(g_btn_encode, BM_CLICK, 0, 0);
        pump_messages_ms(700);
        cancel_encode();
        {
            DWORD t_end = GetTickCount() + 120000;
            while (g_encoding && GetTickCount() < t_end) pump_messages_ms(200);
        }
        pump_messages_ms(400);
        {
            wchar_t stbuf[256];
            int residue;
            GetWindowTextW(g_status, stbuf, 256);
            ST_CHECK(wcsstr(stbuf, L"Cancelled") != NULL, L"cancel-status", L"%s", stbuf);
            residue = count_residue(outdir);
            ST_CHECK(residue == 0, L"cancel-no-residue", L"count=%d", residue);
        }
    }

    DestroyWindow(hwnd);
    pump_messages_ms(300);
    fclose(st_result);
    return st_fails ? 1 : 0;
}

/* ---------------- main ---------------- */

static void set_dpi_awareness(void)
{
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        typedef BOOL (WINAPI *PFN)(HANDLE);
        PFN f = (PFN)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (f && f((HANDLE)(INT_PTR)-4)) return;
        typedef BOOL (WINAPI *PFN2)(void);
        PFN2 f2 = (PFN2)GetProcAddress(u32, "SetProcessDPIAware");
        if (f2) f2();
    }
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE hprev, LPWSTR cmdline, int show)
{
    int argc = 0;
    wchar_t **argv = NULL;
    (void)hinst; (void)hprev; (void)cmdline; (void)show;
    set_dpi_awareness();
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) { static wchar_t *empty[] = {(wchar_t *)L""}; argv = empty; argc = 1; }

    if (argc >= 2 && !wcscmp(argv[1], L"--agv-encode"))
        return headless_main(argc - 1, argv + 1);
    if (argc >= 4 && !wcscmp(argv[1], L"--selftest"))
        return selftest_main(argv[2], argv[3], argc >= 5 ? argv[4] : NULL);

    {
        INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
        HWND hwnd;
        MSG msg;
        InitCommonControlsEx(&icc);
        hwnd = create_main_window();
        if (!hwnd) return 1;
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
        append_log_w(L"AGV Encoder ready. Add videos above, adjust settings, then Encode.\n");
        if (argc > 1) {
            wchar_t **paths = NULL;
            int npaths = 0, pcap = 0, i;
            for (i = 1; i < argc; i++) {
                DWORD at = GetFileAttributesW(argv[i]);
                if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) {
                    wchar_t *inputs[1];
                    wchar_t **vids;
                    int nv = 0, z;
                    AgvHooks hk;
                    memset(&hk, 0, sizeof(hk));
                    inputs[0] = argv[i];
                    vids = agv_collect_videos(inputs, 1, 1, &nv, &hk);
                    for (z = 0; z < nv; z++) {
                        if (npaths == pcap) { pcap = pcap ? pcap * 2 : 32; paths = (wchar_t **)realloc(paths, pcap * sizeof(wchar_t *)); }
                        paths[npaths++] = xstrdup(vids[z]);
                    }
                    agv_free_paths(vids, nv);
                } else if (path_is_video_ext(argv[i]) || path_is_sub_ext(argv[i])) {
                    if (npaths == pcap) { pcap = pcap ? pcap * 2 : 32; paths = (wchar_t **)realloc(paths, pcap * sizeof(wchar_t *)); }
                    paths[npaths++] = xstrdup(argv[i]);
                }
            }
            if (npaths) queue_add_paths(paths, npaths);
            {
                int z;
                for (z = 0; z < npaths; z++) free(paths[z]);
            }
            free(paths);
        }
        while (GetMessageW(&msg, NULL, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return 0;
    }
}
