/* agvtext.c: subtitle text processing for the AGV encoder.
 *
 * Ports convert_srt_to_ass + normalize_ass_for_gba_480x320 (+ helpers)
 * from gbavid/converter/agv_batch_encode.py v4.9f. Operates on UTF-8
 * bytes; Python-regex steps are hand-written scanners with the same
 * semantics for the patterns used. Exactness is defined on valid
 * UTF-8 text (what FFmpeg extraction and the SRT/VTT/ASS readers in
 * the original produce).
 */
#include "agvkern.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- growable byte buffer ---------- */
typedef struct { char *buf; size_t len, cap; } SB;

static void sb_grow(SB *b, size_t need)
{
    if (b->len + need + 1 > b->cap) {
        size_t nc = b->cap ? b->cap : 256;
        while (nc < b->len + need + 1) nc *= 2;
        b->buf = (char *)realloc(b->buf, nc);
        b->cap = nc;
    }
}
static void sb_putn(SB *b, const char *s, size_t n)
{
    sb_grow(b, n);
    memcpy(b->buf + b->len, s, n);
    b->len += n;
    b->buf[b->len] = 0;
}
static void sb_puts(SB *b, const char *s) { sb_putn(b, s, strlen(s)); }
static void sb_putc(SB *b, char c) { sb_putn(b, &c, 1); }
static void sb_printf(SB *b, const char *fmt, ...)
{
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    sb_puts(b, tmp);
}
static char *sb_done(SB *b, size_t *out_len)
{
    if (!b->buf) { b->buf = (char *)malloc(1); b->buf[0] = 0; }
    if (out_len) *out_len = b->len;
    return b->buf;
}

/* ---------- span helpers (views into a text buffer) ---------- */
typedef struct { const char *p; size_t len; } Span;

static int sp_isws(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}
static Span sp_trim(Span s)
{
    while (s.len && sp_isws(s.p[0])) { s.p++; s.len--; }
    while (s.len && sp_isws(s.p[s.len - 1])) s.len--;
    return s;
}
static int sp_ieq(Span a, Span b)
{
    size_t i;
    if (a.len != b.len) return 0;
    for (i = 0; i < a.len; i++)
        if (tolower((unsigned char)a.p[i]) != tolower((unsigned char)b.p[i])) return 0;
    return 1;
}
static int sp_contains_ci(Span hay, const char *needle)
{
    size_t nl = strlen(needle), i, j;
    if (nl > hay.len) return 0;
    for (i = 0; i + nl <= hay.len; i++) {
        int ok = 1;
        for (j = 0; j < nl; j++)
            if (tolower((unsigned char)hay.p[i + j]) != tolower((unsigned char)needle[j])) { ok = 0; break; }
        if (ok) return 1;
    }
    return 0;
}
static int sp_startswith_ci(Span s, const char *pre)
{
    size_t nl = strlen(pre), i;
    if (s.len < nl) return 0;
    for (i = 0; i < nl; i++)
        if (tolower((unsigned char)s.p[i]) != tolower((unsigned char)pre[i])) return 0;
    return 1;
}

/* split text (len) on '\n' into spans; always >= 1 span (Python semantics).
 * Caller frees the spans array (not the text). */
static Span *split_lines(const char *text, size_t len, size_t *out_n)
{
    size_t cap = 64, n = 0, i, start = 0;
    Span *arr = (Span *)malloc(cap * sizeof(Span));
    for (i = 0; i <= len; i++) {
        if (i == len || text[i] == '\n') {
            if (n == cap) { cap *= 2; arr = (Span *)realloc(arr, cap * sizeof(Span)); }
            arr[n].p = text + start;
            arr[n].len = i - start;
            n++;
            start = i + 1;
        }
    }
    *out_n = n;
    return arr;
}

static char *span_dup(Span s)
{
    char *r = (char *)malloc(s.len + 1);
    memcpy(r, s.p, s.len);
    r[s.len] = 0;
    return r;
}

/* replace all occurrences of needle (len nl) in text: single left-to-right
 * pass like Python str.replace. Returns malloc'd result. */
static char *str_replace_all(const char *text, size_t len,
                             const char *needle, size_t nl,
                             const char *repl, size_t rl, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    if (nl == 0) { sb_putn(&b, text, len); return sb_done(&b, out_len); }
    while (i < len) {
        if (i + nl <= len && memcmp(text + i, needle, nl) == 0) {
            sb_putn(&b, repl, rl);
            i += nl;
        } else {
            sb_putc(&b, text[i]);
            i++;
        }
    }
    return sb_done(&b, out_len);
}

/* ---------- timestamps ---------- */
double agv_parse_ts_sec(const char *s)
{
    char buf[64];
    size_t n = 0;
    const char *p;
    long parts[3];
    double fsec;
    int nparts = 0;

    /* strip + replace ',' with '.' (Python: ts_str.strip().replace(",", ".")) */
    while (s && sp_isws(*s)) s++;
    if (!s) return -1.0;
    for (p = s; *p && n < sizeof(buf) - 1; p++) buf[n++] = (*p == ',') ? '.' : *p;
    buf[n] = 0;
    while (n > 0 && sp_isws(buf[n - 1])) buf[--n] = 0;
    if (n == 0) return -1.0;

    /* split on ':' */
    {
        char *save = buf;
        char *tok;
        /* manual split */
        char work[64];
        char *fields[4];
        int nf = 0;
        char *q2;
        memcpy(work, buf, n + 1);
        fields[nf++] = work;
        for (q2 = work; *q2; q2++) {
            if (*q2 == ':') { *q2 = 0; if (nf < 4) fields[nf] = q2 + 1; nf++; }
        }
        nparts = nf;
        (void)save; (void)tok;
        if (nparts == 3) {
            char *e1 = NULL, *e2 = NULL, *e3 = NULL;
            long h = strtol(fields[0], &e1, 10);
            long m = strtol(fields[1], &e2, 10);
            fsec = strtod(fields[2], &e3);
            if (!e1 || *e1 || !e2 || *e2 || !e3 || *e3) return -1.0;
            parts[0] = h; parts[1] = m;
            return (double)parts[0] * 3600.0 + (double)parts[1] * 60.0 + fsec;
        } else if (nparts == 2) {
            char *e1 = NULL, *e2 = NULL;
            long m = strtol(fields[0], &e1, 10);
            fsec = strtod(fields[1], &e2);
            if (!e1 || *e1 || !e2 || *e2) return -1.0;
            return (double)m * 60.0 + fsec;
        }
    }
    return -1.0;
}

void agv_sec_to_ass_time(double sec, char out[32])
{
    double s = sec < 0.0 ? 0.0 : sec;
    long h = (long)(s / 3600.0);
    double rem = fmod(s, 3600.0);
    long m = (long)(rem / 60.0);
    double s2 = s - ((double)h * 3600.0 + (double)m * 60.0);
    snprintf(out, 32, "%ld:%02ld:%05.2f", h, m, s2);
}

/* ---------- SRT/VTT -> ASS ---------- */

typedef struct { double start, end; char *text; } Cue;

/* manual timestamp token parse at p (not NUL-terminated span):
 * matches ((\d{1,2}:)?\d{1,2}:\d{2}[,.]\d{1,3}) ; returns length or 0 */
static int parse_ts_token(const char *p, size_t len, size_t *used)
{
    size_t i = 0;
    int ndig, groups = 0;
    while (i < len) {
        ndig = 0;
        while (i < len && isdigit((unsigned char)p[i]) && ndig < 2) { i++; ndig++; }
        if (ndig == 0) return 0;
        if (i < len && p[i] == ':') {
            if (groups == 0) { groups++; i++; continue; }
            break;
        }
        break;
    }
    /* now expect \d{1,2}:\d{2}[,.]\d{1,3} remaining pattern restart:
     * simpler: validate full with a small state walk from scratch */
    i = 0;
    {
        int stage = 0;
        /* stage0: optional \d{1,2}: ; then \d{1,2}: ; then \d{2}[,.] ; then \d{1,3} */
        int c1 = 0;
        while (i < len && isdigit((unsigned char)p[i]) && c1 < 2) { i++; c1++; }
        if (c1 == 0) return 0;
        if (i < len && p[i] == ':') {
            /* could be the optional hours group or the required mm: — peek:
             * count digits after colon: if pattern continues as \d{1,2}: treat as hours */
            size_t j = i + 1, c2 = 0;
            while (j < len && isdigit((unsigned char)p[j]) && c2 < 2) { j++; c2++; }
            if (c2 > 0 && j < len && p[j] == ':') { stage = 1; i = j + 1; }
            else stage = 0;
        }
        if (stage == 0) {
            /* p[i] currently after first group digits (no colon consumed) —
             * need the mm: separator */
            if (!(i < len && p[i] == ':')) return 0;
            i++;
        }
        ndig = 0;
        while (i < len && isdigit((unsigned char)p[i]) && ndig < 2) { i++; ndig++; }
        if (ndig != 2) return 0;
        if (!(i < len && (p[i] == ',' || p[i] == '.'))) return 0;
        i++;
        ndig = 0;
        while (i < len && isdigit((unsigned char)p[i]) && ndig < 3) { i++; ndig++; }
        if (ndig == 0) return 0;
        /* regex would also stop at 4th digit (backtrack) — \d{1,3} greedy takes up to 3 */
        *used = i;
        return 1;
    }
}

/* ts_re match at line start (after leading ws in the line, caller trims):
 * returns 1 and fills g1/g2 spans (timestamps) */
static int ts_re_match(Span line, Span *g1, Span *g2)
{
    size_t i = 0, u1 = 0, u2 = 0;
    while (i < line.len && sp_isws(line.p[i])) i++;
    if (!parse_ts_token(line.p + i, line.len - i, &u1)) return 0;
    g1->p = line.p + i; g1->len = u1;
    i += u1;
    while (i < line.len && sp_isws(line.p[i])) i++;
    if (i + 3 > line.len || memcmp(line.p + i, "-->", 3) != 0) return 0;
    i += 3;
    while (i < line.len && sp_isws(line.p[i])) i++;
    if (!parse_ts_token(line.p + i, line.len - i, &u2)) return 0;
    g2->p = line.p + i; g2->len = u2;
    return 1;
}

static int all_digits(Span s)
{
    size_t i;
    if (!s.len) return 0;
    for (i = 0; i < s.len; i++)
        if (!isdigit((unsigned char)s.p[i])) return 0;
    return 1;
}

static char *span_strndup(Span s)
{
    char *r = (char *)malloc(s.len + 1);
    memcpy(r, s.p, s.len);
    r[s.len] = 0;
    return r;
}

/* strip <...> tags and {...} blocks and entities, per convert_srt_to_ass */
static char *clean_srt_line(Span line, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    char *tmp;
    size_t tlen;
    /* <[^>]+> and {[^}]*} removals in one scan (applied sequentially in
     * Python: first <...> then {...}; combined scan is equivalent here
     * because the patterns don't overlap in a way that changes result
     * for well-formed tags. To be exact we do two passes below.) */
    (void)b; (void)i;
    {
        SB b1 = {0};
        size_t j = 0;
        while (j < line.len) {
            if (line.p[j] == '<') {
                size_t k = j + 1;
                while (k < line.len && line.p[k] != '>') k++;
                if (k < line.len && k > j + 1) { j = k + 1; continue; }
            }
            sb_putc(&b1, line.p[j]);
            j++;
        }
        tmp = sb_done(&b1, &tlen);
    }
    {
        SB b2 = {0};
        size_t j = 0;
        while (j < tlen) {
            if (tmp[j] == '{') {
                size_t k = j + 1;
                while (k < tlen && tmp[k] != '}') k++;
                if (k < tlen) { j = k + 1; continue; }
            }
            sb_putc(&b2, tmp[j]);
            j++;
        }
        free(tmp);
        tmp = sb_done(&b2, &tlen);
    }
    {
        static const struct { const char *from, *to; } ents[] = {
            {"&nbsp;", " "}, {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"},
            {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}
        };
        size_t e;
        for (e = 0; e < sizeof(ents) / sizeof(ents[0]); e++) {
            char *nt;
            size_t nl2;
            nt = str_replace_all(tmp, tlen, ents[e].from, strlen(ents[e].from),
                                 ents[e].to, strlen(ents[e].to), &nl2);
            free(tmp);
            tmp = nt; tlen = nl2;
        }
    }
    {
        Span t = sp_trim((Span){tmp, tlen});
        char *r = span_dup(t);
        free(tmp);
        *out_len = t.len;
        return r;
    }
}

static void cues_dedup_rollup(Cue **pcues, size_t *pn)
{
    Cue *cues = *pcues;
    size_t n = *pn, i, outn = 0;
    if (n < 2) return;
    for (i = 0; i < n; i++) {
        double st = cues[i].start, et = cues[i].end;
        /* work on a mutable copy */
        char *work = span_dup(sp_trim((Span){cues[i].text, strlen(cues[i].text)}));
        if (!work[0] || (et - st) < 0.02) { free(work); continue; }
        /* lines split on literal \N */
        {
            /* collect non-empty trimmed lines */
            char **lines = NULL;
            size_t nl = 0, lcap = 0;
            const char *p = work;
            while (1) {
                const char *q = strstr(p, "\\N");
                Span seg;
                if (!q) { seg = sp_trim((Span){p, strlen(p)}); }
                else seg = sp_trim((Span){p, (size_t)(q - p)});
                if (seg.len) {
                    if (nl == lcap) { lcap = lcap ? lcap * 2 : 8; lines = (char **)realloc(lines, lcap * sizeof(char *)); }
                    lines[nl++] = span_dup(seg);
                }
                if (!q) break;
                p = q + 2;
            }
            if (nl >= 2 && strcmp(lines[0], lines[1]) == 0) {
                free(lines[0]);
                memmove(lines, lines + 1, (nl - 1) * sizeof(char *));
                nl--;
            }
            if (outn > 0) {
                Cue *prev = &cues[outn - 1];
                /* prev last line */
                const char *pp = prev->text;
                const char *last = pp;
                const char *q2;
                Span prevseg;
                char *prev_last;
                while ((q2 = strstr(last, "\\N")) != NULL) last = q2 + 2;
                {
                    Span pt = sp_trim((Span){last, strlen(last)});
                    prev_last = span_dup(pt);
                    (void)prevseg;
                }
                if (nl >= 2 && prev_last[0] && strcmp(lines[0], prev_last) == 0 &&
                    fabs(st - prev->end) < 1.5) {
                    free(lines[0]);
                    memmove(lines, lines + 1, (nl - 1) * sizeof(char *));
                    nl--;
                }
                free(prev_last);
                if (prev->end > st + 0.02 && prev->start < st) prev->end = st;
            }
            /* join with \N */
            {
                SB jb = {0};
                size_t k2;
                for (k2 = 0; k2 < nl; k2++) {
                    if (k2) sb_puts(&jb, "\\N");
                    sb_puts(&jb, lines[k2]);
                    free(lines[k2]);
                }
                free(lines);
                {
                    char *joined = sb_done(&jb, NULL);
                    Span jt = sp_trim((Span){joined, strlen(joined)});
                    if (!jt.len) { free(joined); free(work); continue; }
                    if (outn > 0) {
                        Cue *prev = &cues[outn - 1];
                        if (strcmp(prev->text, joined) == 0 && fabs(st - prev->end) < 0.15) {
                            if (et > prev->end) prev->end = et;
                            free(joined);
                            free(work);
                            continue;
                        }
                    }
                    cues[outn].start = st;
                    cues[outn].end = et;
                    free(cues[outn].text);
                    cues[outn].text = joined;
                    outn++;
                }
            }
        }
        free(work);
    }
    /* final filter */
    {
        size_t w2 = 0, r2;
        for (r2 = 0; r2 < outn; r2++) {
            if ((cues[r2].end - cues[r2].start) >= 0.04 && cues[r2].text[0]) {
                if (w2 != r2) cues[w2] = cues[r2];
                w2++;
            } else {
                free(cues[r2].text);
            }
        }
        *pn = w2;
    }
}

char *agv_convert_srt_to_ass(const char *text, size_t len, size_t *out_len)
{
    /* normalize newlines + strip BOM char (U+FEFF = EF BB BF) anywhere */
    char *norm;
    size_t nlen;
    {
        SB b = {0};
        size_t i = 0;
        while (i < len) {
            if (i + 2 < len && (unsigned char)text[i] == 0xEF &&
                (unsigned char)text[i + 1] == 0xBB && (unsigned char)text[i + 2] == 0xBF) {
                i += 3;
                continue;
            }
            if (text[i] == '\r') {
                sb_putc(&b, '\n');
                if (i + 1 < len && text[i + 1] == '\n') i++;
                i++;
                continue;
            }
            sb_putc(&b, text[i]);
            i++;
        }
        norm = sb_done(&b, &nlen);
    }
    {
        size_t nlines, i = 0;
        Span *lines = split_lines(norm, nlen, &nlines);
        Cue *cues = NULL;
        size_t ncues = 0, ccap = 0;
        while (i < nlines) {
            Span ln = sp_trim(lines[i]);
            Span g1, g2;
            int m;
            if (ln.len == 0 || sp_startswith_ci(ln, "WEBVTT") ||
                sp_startswith_ci(ln, "Kind:") || sp_startswith_ci(ln, "Language:")) {
                i++;
                continue;
            }
            if (sp_startswith_ci(ln, "NOTE") || sp_startswith_ci(ln, "STYLE") ||
                sp_startswith_ci(ln, "REGION")) {
                /* \b after keyword */
                size_t kw = sp_startswith_ci(ln, "NOTE") && !sp_startswith_ci(ln, "NOTES") ? 4 :
                            (sp_startswith_ci(ln, "STYLE") ? 5 : 6);
                if (ln.len == kw || (!isalnum((unsigned char)ln.p[kw]) && ln.p[kw] != '_')) {
                    i++;
                    while (i < nlines && sp_trim(lines[i]).len) i++;
                    continue;
                }
            }
            m = ts_re_match(lines[i], &g1, &g2);
            if (!m && i + 1 < nlines) {
                Span g1b, g2b;
                if (ts_re_match(lines[i + 1], &g1b, &g2b)) {
                    i++;
                    g1 = g1b; g2 = g2b;
                    m = 1;
                }
            }
            if (m) {
                char *s1 = span_strndup(g1), *s2 = span_strndup(g2);
                double st = agv_parse_ts_sec(s1), et = agv_parse_ts_sec(s2);
                SB tb = {0};
                int first = 1;
                free(s1); free(s2);
                i++;
                while (i < nlines) {
                    Span tln = sp_trim(lines[i]);
                    if (tln.len == 0) { i++; break; }
                    if (ts_re_match(lines[i], &g1, &g2)) break;
                    if (all_digits(tln) && i + 1 < nlines &&
                        ts_re_match(lines[i + 1], &g1, &g2)) break;
                    {
                        size_t clen;
                        char *clean = clean_srt_line(lines[i], &clen);
                        if (clen) {
                            if (!first) sb_puts(&tb, "\\N");
                            sb_putn(&tb, clean, clen);
                            first = 0;
                        }
                        free(clean);
                    }
                    i++;
                }
                if (tb.len && st >= 0 && et > st) {
                    if (ncues == ccap) {
                        ccap = ccap ? ccap * 2 : 16;
                        cues = (Cue *)realloc(cues, ccap * sizeof(Cue));
                    }
                    cues[ncues].start = st;
                    cues[ncues].end = et;
                    cues[ncues].text = sb_done(&tb, NULL);
                    ncues++;
                } else {
                    free(tb.buf);
                }
            } else {
                i++;
            }
        }
        free(lines);
        cues_dedup_rollup(&cues, &ncues);
        {
            static const char *header =
                "[Script Info]\n"
                "ScriptType: v4.00+\n"
                "PlayResX: 480\n"
                "PlayResY: 320\n"
                "ScaledBorderAndShadow: yes\n"
                "\n"
                "[V4+ Styles]\n"
                "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
                "Style: Default,Arial,27,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,-1,0,0,0,100,100,0,0,1,2.2,0,2,14,14,12,1\n"
                "\n"
                "[Events]\n"
                "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
            SB out = {0};
            size_t k;
            sb_puts(&out, header);
            for (k = 0; k < ncues; k++) {
                char t1[32], t2[32];
                if (k) sb_putc(&out, '\n');
                agv_sec_to_ass_time(cues[k].start, t1);
                agv_sec_to_ass_time(cues[k].end, t2);
                sb_printf(&out, "Dialogue: 0,%s,%s,Default,,0,0,0,,%s", t1, t2, cues[k].text);
                free(cues[k].text);
            }
            sb_putc(&out, '\n');
            free(cues);
            free(norm);
            return sb_done(&out, out_len);
        }
    }
}

/* ---------- normalize_ass_for_gba_480x320 ---------- */

static int sp_ieq_cstr(Span s, const char *z)
{
    size_t zl = strlen(z), i;
    if (s.len != zl) return 0;
    for (i = 0; i < zl; i++)
        if (tolower((unsigned char)s.p[i]) != tolower((unsigned char)z[i])) return 0;
    return 1;
}

/* case-insensitive substring search; returns offset or -1 */
static long sp_find_ci(Span hay, const char *needle)
{
    size_t nl = strlen(needle), i, j;
    if (nl > hay.len) return -1;
    for (i = 0; i + nl <= hay.len; i++) {
        int ok = 1;
        for (j = 0; j < nl; j++)
            if (tolower((unsigned char)hay.p[i + j]) != tolower((unsigned char)needle[j])) { ok = 0; break; }
        if (ok) return (long)i;
    }
    return -1;
}


/* split span on sep char with maxsplit (Python semantics): parts[0..n-1] */
static int sp_split_max(Span s, char sep, int maxsplit, Span *parts, int maxparts)
{
    int n = 0, splits = 0;
    size_t start = 0, i;
    for (i = 0; i <= s.len; i++) {
        if ((i == s.len || s.p[i] == sep) && (splits < maxsplit || i == s.len)) {
            if (n < maxparts) {
                parts[n].p = s.p + start;
                parts[n].len = i - start;
                n++;
            }
            if (i == s.len) break;
            splits++;
            start = i + 1;
        }
    }
    return n;
}

/* seen-events hash set of joined keys */
typedef struct {
    char **keys;
    size_t cap, count;
} SeenSet;

static uint64_t seen_hash(const char *s)
{
    uint64_t h = 1469598103934665603ULL;
    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211UL; }
    return h;
}
static void seen_init(SeenSet *ss) { ss->cap = 1024; ss->count = 0; ss->keys = (char **)calloc(ss->cap, sizeof(char *)); }
static void seen_grow(SeenSet *ss)
{
    size_t ncap = ss->cap * 2, i;
    char **nk = (char **)calloc(ncap, sizeof(char *));
    for (i = 0; i < ss->cap; i++) {
        if (ss->keys[i]) {
            size_t h = seen_hash(ss->keys[i]) & (ncap - 1);
            while (nk[h]) h = (h + 1) & (ncap - 1);
            nk[h] = ss->keys[i];
        }
    }
    free(ss->keys);
    ss->keys = nk;
    ss->cap = ncap;
}
static int seen_add(SeenSet *ss, const char *key)   /* 1 if newly added */
{
    size_t h;
    if (ss->count * 2 > ss->cap) seen_grow(ss);
    h = seen_hash(key) & (ss->cap - 1);
    while (ss->keys[h]) {
        if (strcmp(ss->keys[h], key) == 0) return 0;
        h = (h + 1) & (ss->cap - 1);
    }
    ss->keys[h] = span_dup((Span){key, strlen(key)});
    ss->count++;
    return 1;
}
static void seen_free(SeenSet *ss)
{
    size_t i;
    for (i = 0; i < ss->cap; i++) free(ss->keys[i]);
    free(ss->keys);
}

/* remove {...} override blocks; if closebrace==0 also trailing unclosed */
static char *strip_brace_blocks(const char *text, size_t len, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    while (i < len) {
        if (text[i] == '{') {
            size_t k = i + 1;
            while (k < len && text[k] != '}') k++;
            if (k < len) { i = k + 1; continue; }
            break; /* unclosed: drop rest */
        }
        sb_putc(&b, text[i]);
        i++;
    }
    return sb_done(&b, out_len);
}

/* remove supplementary-plane chars (4-byte UTF-8 sequences) */
static char *strip_supplementary(const char *text, size_t len, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    while (i < len) {
        unsigned char c = (unsigned char)text[i];
        if (c >= 0xF0 && c <= 0xF4 && i + 3 < len &&
            ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
            ((unsigned char)text[i + 2] & 0xC0) == 0x80 &&
            ((unsigned char)text[i + 3] & 0xC0) == 0x80) {
            i += 4;
            continue;
        }
        sb_putc(&b, text[i]);
        i++;
    }
    return sb_done(&b, out_len);
}

static int is_word_char(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

/* \\(?:1a|alpha)&H0*FF&?  (case-insensitive) search */
static int has_alpha_glow(Span t)
{
    size_t i;
    for (i = 0; i < t.len; i++) {
        size_t j;
        int ok = 0;
        if (t.p[i] != '\\') continue;
        j = i + 1;
        if (j + 1 < t.len && t.p[j] == '1' && tolower((unsigned char)t.p[j + 1]) == 'a') { j += 2; ok = 1; }
        else if (j + 5 <= t.len && sp_ieq_cstr((Span){t.p + j, 5}, "alpha")) { j += 5; ok = 1; }
        if (!ok) continue;
        if (j + 1 >= t.len || t.p[j] != '&') continue;
        j++;
        if (tolower((unsigned char)t.p[j]) != 'h') continue;
        j++;
        while (j < t.len && t.p[j] == '0') j++;
        if (j + 1 < t.len && toupper((unsigned char)t.p[j]) == 'F' &&
            toupper((unsigned char)t.p[j + 1]) == 'F')
            return 1;
    }
    return 0;
}

/* \{[^}]*\\p[1-9]\b[^}]*\}.*?(?:\{[^}]*\\p0\b[^}]*\}|$) removal.
 * Returns malloc'd result. */
static char *strip_drawing_polygons(Span t, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    while (i < t.len) {
        /* find '{' starting a \p[1-9] block */
        size_t start = (size_t)-1, ins = 0;
        size_t k;
        if (t.p[i] == '{') {
            size_t j = i + 1;
            int found = 0;
            while (j < t.len && t.p[j] != '}') {
                if (t.p[j] == '\\' && j + 2 < t.len && t.p[j + 1] == 'p' &&
                    t.p[j + 2] >= '1' && t.p[j + 2] <= '9' &&
                    (j + 3 >= t.len || !is_word_char(t.p[j + 3]))) {
                    found = 1;
                }
                j++;
            }
            if (found) { start = i; ins = (j < t.len && t.p[j] == '}') ? j + 1 : t.len; }
        }
        if (start == (size_t)-1) {
            sb_putc(&b, t.p[i]);
            i++;
            continue;
        }
        /* find closing {\p0...} block at/after ins */
        k = ins;
        {
            size_t endpos = t.len;
            while (k < t.len) {
                if (t.p[k] == '{') {
                    size_t j = k + 1;
                    int f0 = 0;
                    while (j < t.len && t.p[j] != '}') {
                        if (t.p[j] == '\\' && j + 2 < t.len && t.p[j + 1] == 'p' &&
                            t.p[j + 2] == '0' &&
                            (j + 3 >= t.len || !is_word_char(t.p[j + 3]))) {
                            f0 = 1;
                        }
                        j++;
                    }
                    if (f0) {
                        endpos = (j < t.len && t.p[j] == '}') ? j + 1 : t.len;
                        break;
                    }
                }
                k++;
            }
            i = endpos;
        }
    }
    return sb_done(&b, out_len);
}

/* drawing-coords test: ^m\s+[-\d.]+\s+[-\d.]+\s+l\s+[-\d.\s]+$ (ci) */
static int is_drawing_coords(Span s)
{
    size_t i = 0;
    /* s already trimmed */
    if (!s.len || (s.p[0] != 'm' && s.p[0] != 'M')) return 0;
    i = 1;
    for (;;) {
        /* \s+ number */
        size_t w = 0;
        if (i >= s.len || !sp_isws(s.p[i])) return 0;
        while (i < s.len && sp_isws(s.p[i])) { i++; w++; }
        (void)w;
        if (i >= s.len) return 0;
        {
            int neg = 0, digits = 0, dots = 0;
            if (s.p[i] == '-') { neg = 1; i++; }
            (void)neg;
            while (i < s.len && (isdigit((unsigned char)s.p[i]) || s.p[i] == '.')) {
                if (s.p[i] == '.') dots++;
                else digits++;
                i++;
            }
            if (!digits && !dots) return 0;
        }
        break;
    }
    /* second number */
    {
        int digits = 0;
        if (i >= s.len || !sp_isws(s.p[i])) return 0;
        while (i < s.len && sp_isws(s.p[i])) i++;
        if (i < s.len && s.p[i] == '-') i++;
        while (i < s.len && (isdigit((unsigned char)s.p[i]) || s.p[i] == '.')) { digits++; i++; }
        if (!digits) return 0;
    }
    if (i >= s.len || !sp_isws(s.p[i])) return 0;
    while (i < s.len && sp_isws(s.p[i])) i++;
    if (i >= s.len || (s.p[i] != 'l' && s.p[i] != 'L')) return 0;
    i++;
    /* [-\d.\s]+ to end */
    if (i >= s.len) return 0;
    {
        int any = 0;
        while (i < s.len) {
            char ch = s.p[i];
            if (!(isdigit((unsigned char)ch) || ch == '-' || ch == '.' || sp_isws(ch))) return 0;
            any = 1;
            i++;
        }
        return any;
    }
}

/* parse [-\d.]+ float token at p (len-limited); strtod semantics */
static int parse_num_token(const char *p, size_t len, double *out, size_t *used)
{
    char buf[64];
    size_t n = 0;
    char *end = NULL;
    double v;
    while (n < len && n < sizeof(buf) - 1 &&
           (isdigit((unsigned char)p[n]) || p[n] == '-' || p[n] == '.')) {
        buf[n] = p[n];
        n++;
    }
    buf[n] = 0;
    if (!n) return 0;
    v = strtod(buf, &end);
    if (!end || end == buf) return 0;
    *out = v;
    *used = n;
    return 1;
}

/* ---------- dynamic line list ---------- */
typedef struct { char **v; size_t n, cap; } StrList;
static void sl_push(StrList *l, char *s)
{
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 64; l->v = (char **)realloc(l->v, l->cap * sizeof(char *)); }
    l->v[l->n++] = s;
}
static void sl_free_all(StrList *l)
{
    size_t i;
    for (i = 0; i < l->n; i++) free(l->v[i]);
    free(l->v);
    l->v = NULL; l->n = l->cap = 0;
}

typedef struct { char *name; int align; } AlignEnt;
typedef struct { double s, e, x, y; char *txt; } FxWord;
typedef struct {
    double start, end, y, last_x;
    double *wx;
    char **wtxt;
    int n, cap;
} Phrase;

typedef struct {
    StrList *out_lines;
    SeenSet *seen;
    double src_res_y;
    FxWord *fx;
    size_t nfx, fxcap;
} NormCtx;

static void norm_flush_fx(NormCtx *ctx)
{
    Phrase *phrases = NULL;
    size_t nph = 0, pcap = 0, wi, pi;
    FxWord *merged = NULL;
    size_t nmerged = 0, mcap = 0;
    if (!ctx->nfx) return;
    /* step 1: coalesce */
    for (wi = 0; wi < ctx->nfx; wi++) {
        FxWord *w = &ctx->fx[wi];
        if (nmerged && strcmp(merged[nmerged - 1].txt, w->txt) == 0 &&
            fabs(merged[nmerged - 1].x - w->x) <= 2.0 &&
            fabs(merged[nmerged - 1].y - w->y) <= 2.0 &&
            w->s <= merged[nmerged - 1].e + 0.15) {
            FxWord *lw = &merged[nmerged - 1];
            if (w->s < lw->s) lw->s = w->s;
            if (w->e > lw->e) lw->e = w->e;
        } else {
            if (nmerged == mcap) { mcap = mcap ? mcap * 2 : 16; merged = (FxWord *)realloc(merged, mcap * sizeof(FxWord)); }
            merged[nmerged++] = *w;
        }
    }
    /* step 2: phrases */
    for (wi = 0; wi < nmerged; wi++) {
        FxWord *w = &merged[wi];
        int placed = 0;
        size_t startp = nph > 3 ? nph - 3 : 0;
        for (pi = nph; pi-- > startp;) {
            Phrase *p = &phrases[pi];
            if (w->s < p->end - 0.15 && w->e > p->start + 0.15 &&
                fabs(w->y - p->y) <= 24.0 && w->x > p->last_x - 10.0) {
                if (p->n == p->cap) {
                    p->cap = p->cap ? p->cap * 2 : 8;
                    p->wx = (double *)realloc(p->wx, p->cap * sizeof(double));
                    p->wtxt = (char **)realloc(p->wtxt, p->cap * sizeof(char *));
                }
                p->wx[p->n] = w->x;
                p->wtxt[p->n] = w->txt;
                p->n++;
                if (w->s < p->start) p->start = w->s;
                if (w->e > p->end) p->end = w->e;
                if (w->x > p->last_x) p->last_x = w->x;
                placed = 1;
                break;
            }
        }
        if (!placed) {
            if (nph == pcap) { pcap = pcap ? pcap * 2 : 16; phrases = (Phrase *)realloc(phrases, pcap * sizeof(Phrase)); }
            phrases[nph].start = w->s;
            phrases[nph].end = w->e;
            phrases[nph].y = w->y;
            phrases[nph].last_x = w->x;
            phrases[nph].wx = (double *)malloc(8 * sizeof(double));
            phrases[nph].wtxt = (char **)malloc(8 * sizeof(char *));
            phrases[nph].cap = 8;
            phrases[nph].wx[0] = w->x;
            phrases[nph].wtxt[0] = w->txt;
            phrases[nph].n = 1;
            nph++;
        }
    }
    for (pi = 0; pi + 1 < nph; pi++) {
        if (phrases[pi + 1].start < phrases[pi].end &&
            phrases[pi + 1].start > phrases[pi].start + 0.2)
            phrases[pi].end = phrases[pi + 1].start;
    }
    for (pi = 0; pi < nph; pi++) {
        Phrase *p = &phrases[pi];
        SB sent = {0};
        int a, b;
        double eff_h;
        const char *al_tag;
        char s_str[32], e_str[32];
        /* sort words by x (stable insertion on (x) — Python sorted is stable;
         * equal-x order = insertion order; insertion sort here is stable) */
        for (a = 1; a < p->n; a++) {
            double vx = p->wx[a];
            char *vt = p->wtxt[a];
            b = a - 1;
            while (b >= 0 && p->wx[b] > vx) { p->wx[b + 1] = p->wx[b]; p->wtxt[b + 1] = p->wtxt[b]; b--; }
            p->wx[b + 1] = vx; p->wtxt[b + 1] = vt;
        }
        for (a = 0; a < p->n; a++) {
            if (a) sb_putc(&sent, ' ');
            sb_puts(&sent, p->wtxt[a]);
        }
        {
            Span tr = sp_trim((Span){sent.buf ? sent.buf : "", sent.len});
            if (tr.len == 0) { free(sent.buf); continue; }
            eff_h = (p->y > ctx->src_res_y) ? (p->y > 720.0 ? 1080.0 : 720.0) : ctx->src_res_y;
            al_tag = (p->y / (eff_h > 1.0 ? eff_h : 1.0)) < 0.45 ? "{\\an8}" : "";
            agv_sec_to_ass_time(p->start, s_str);
            agv_sec_to_ass_time(p->end, e_str);
            {
                SB key = {0};
                sb_puts(&key, s_str); sb_putc(&key, 31);
                sb_puts(&key, e_str); sb_putc(&key, 31);
                sb_puts(&key, al_tag); sb_putc(&key, 31);
                sb_putn(&key, tr.p, tr.len);
                if (seen_add(ctx->seen, key.buf)) {
                    SB line = {0};
                    sb_puts(&line, "Dialogue: 0,");
                    sb_puts(&line, s_str); sb_putc(&line, ',');
                    sb_puts(&line, e_str);
                    sb_puts(&line, ",Default,,0,0,0,,");
                    sb_puts(&line, al_tag);
                    sb_putn(&line, tr.p, tr.len);
                    sl_push(ctx->out_lines, sb_done(&line, NULL));
                }
                free(key.buf);
                free(sent.buf);
            }
        }
    }
    for (pi = 0; pi < nph; pi++) { free(phrases[pi].wx); free(phrases[pi].wtxt); }
    free(phrases);
    free(merged);
    for (wi = 0; wi < ctx->nfx; wi++) free(ctx->fx[wi].txt);
    ctx->nfx = 0;
}

static int find_an_tag(Span t, int *out_val)
{
    size_t i;
    for (i = 0; i + 2 < t.len; i++) {
        if (t.p[i] == '\\' && t.p[i + 1] == 'a' && t.p[i + 2] == 'n') {
            size_t j = i + 3;
            if (j < t.len && t.p[j] >= '1' && t.p[j] <= '9' &&
                (j + 1 >= t.len || !is_word_char(t.p[j + 1]))) {
                *out_val = t.p[j] - '0';
                return 1;
            }
        }
    }
    return 0;
}

static int find_pos_tag(Span t, double *ox, double *oy, int is_move)
{
    const char *kw = is_move ? "\\move(" : "\\pos(";
    size_t kl = strlen(kw), i;
    for (i = 0; i + kl <= t.len; i++) {
        if (memcmp(t.p + i, kw, kl) == 0) {
            double x, y;
            size_t u1, u2, j;
            j = i + kl;
            while (j < t.len && (t.p[j] == ' ' || t.p[j] == '\t')) j++;
            if (!parse_num_token(t.p + j, t.len - j, &x, &u1)) continue;
            j += u1;
            while (j < t.len && (t.p[j] == ' ' || t.p[j] == '\t')) j++;
            if (j >= t.len || t.p[j] != ',') continue;
            j++;
            while (j < t.len && (t.p[j] == ' ' || t.p[j] == '\t')) j++;
            if (!parse_num_token(t.p + j, t.len - j, &y, &u2)) continue;
            *ox = x; *oy = y;
            return 1;
        }
    }
    return 0;
}

/* \c / \1c color extraction (plain_white==0 path) */
static char *extract_color_tag(Span t)
{
    size_t i;
    for (i = 0; i + 1 < t.len; i++) {
        size_t j;
        int hexok;
        char hex[16];
        if (t.p[i] != '\\') continue;
        j = i + 1;
        if (t.p[j] == '1' && j + 1 < t.len && t.p[j + 1] == 'c') j += 2;
        else if (t.p[j] == 'c') j += 1;
        else continue;
        if (j + 8 > t.len) continue;
        if (!(t.p[j] == '&' && (t.p[j + 1] == 'H' || t.p[j + 1] == 'h'))) continue;
        hexok = 1;
        {
            int q;
            for (q = 0; q < 6; q++) {
                char ch = t.p[j + 2 + q];
                if (!isxdigit((unsigned char)ch)) { hexok = 0; break; }
            }
        }
        if (!hexok) continue;
        memcpy(hex, t.p + j, 8);
        hex[8] = 0;
        {
            size_t hl = 8;
            int has_amp = (j + 8 < t.len && t.p[j + 8] == '&');
            char up[16];
            int q;
            for (q = 0; q < 8; q++) up[q] = (char)toupper((unsigned char)hex[q]);
            up[8] = 0;
            if (!strcmp(up, "&HFFFFFF") || !strcmp(up, "&H000000")) return NULL;
            if (has_amp) hl = 9;
            {
                SB b = {0};
                sb_puts(&b, "\\1c");
                sb_putn(&b, hex, 8);
                sb_putc(&b, '&');   /* Python: group includes it, else appended */
                (void)hl;
                return sb_done(&b, NULL);
            }
        }
    }
    return NULL;
}

static char *collapse_spaces(Span t, size_t *out_len)
{
    SB b = {0};
    size_t i = 0;
    while (i < t.len) {
        if (t.p[i] == ' ') {
            size_t j = i;
            while (j < t.len && t.p[j] == ' ') j++;
            if (j - i >= 2) { sb_putc(&b, ' '); i = j; continue; }
        }
        sb_putc(&b, t.p[i]);
        i++;
    }
    return sb_done(&b, out_len);
}

char *agv_normalize_ass(const char *text, size_t len, double sub_height_pct,
                        double sub_outline, int plain_white,
                        const char *font_name, size_t *out_len)
{
    const int target_res_x = 480, target_res_y = 320;
    int target_fontsize = (int)rint(target_res_y * (sub_height_pct / 100.0));
    char *norm;
    size_t nlen, nlines, li;
    Span *lines;
    double src_res_x = 1920.0, src_res_y = 1080.0;
    AlignEnt *amap = NULL;
    size_t namap = 0, amapcap = 0;
    int in_styles_parse = 0;
    char **style_fmt = NULL;
    size_t nfmt = 0;
    StrList out_lines = {0};
    SeenSet seen;
    NormCtx ctx;
    int in_script_info = 0, in_styles = 0;
    int wrote_px = 0, wrote_py = 0;
    SB gba_style = {0};
    char outline_buf[32];

    if (target_fontsize < 14) target_fontsize = 14;
    snprintf(outline_buf, sizeof outline_buf, "%.1f", sub_outline);

    /* replace "\r\n" with "\n" (lone \r kept, as in Python) */
    {
        SB b = {0};
        size_t i = 0;
        while (i < len) {
            if (text[i] == '\r' && i + 1 < len && text[i + 1] == '\n') { sb_putc(&b, '\n'); i += 2; }
            else { sb_putc(&b, text[i]); i++; }
        }
        norm = sb_done(&b, &nlen);
    }
    lines = split_lines(norm, nlen, &nlines);
    seen_init(&seen);
    memset(&ctx, 0, sizeof(ctx));
    ctx.out_lines = &out_lines;
    ctx.seen = &seen;
    ctx.src_res_y = src_res_y;

    /* pre-pass: PlayRes + style alignment map */
    for (li = 0; li < nlines; li++) {
        Span s_ln = sp_trim(lines[li]);
        if (s_ln.len >= 2 && s_ln.p[0] == '[' && s_ln.p[s_ln.len - 1] == ']') {
            in_styles_parse = sp_ieq_cstr(s_ln, "[V4+ Styles]") || sp_ieq_cstr(s_ln, "[V4 Styles]");
            continue;
        }
        if (sp_startswith_ci(s_ln, "playresx:")) {
            char *v = span_dup(sp_trim((Span){s_ln.p + 9, s_ln.len - 9}));
            char *e = NULL;
            double d = strtod(v, &e);
            if (e && e != v && (!*e)) src_res_x = d > 1.0 ? d : 1.0;
            free(v);
            src_res_x = src_res_x < 1.0 ? 1.0 : src_res_x;
        } else if (sp_startswith_ci(s_ln, "playresy:")) {
            char *v = span_dup(sp_trim((Span){s_ln.p + 9, s_ln.len - 9}));
            char *e = NULL;
            double d = strtod(v, &e);
            if (e && e != v && (!*e)) src_res_y = d > 1.0 ? d : 1.0;
            free(v);
            src_res_y = src_res_y < 1.0 ? 1.0 : src_res_y;
            ctx.src_res_y = src_res_y;
        } else if (in_styles_parse) {
            if (sp_startswith_ci(s_ln, "format:")) {
                Span parts[40];
                int np2, q;
                size_t f;
                for (f = 0; f < nfmt; f++) free(style_fmt[f]);
                free(style_fmt);
                style_fmt = NULL; nfmt = 0;
                np2 = sp_split_max((Span){s_ln.p + 7, s_ln.len - 7}, ',', 1000000, parts, 40);
                style_fmt = (char **)malloc(np2 * sizeof(char *));
                for (q = 0; q < np2; q++) {
                    Span t = sp_trim(parts[q]);
                    char *lc = span_dup(t);
                    size_t z;
                    for (z = 0; lc[z]; z++) lc[z] = (char)tolower((unsigned char)lc[z]);
                    style_fmt[nfmt++] = lc;
                }
            } else if (sp_startswith_ci(s_ln, "style:")) {
                Span parts[40];
                int np2 = sp_split_max((Span){s_ln.p + 6, s_ln.len - 6}, ',', 1000000, parts, 40);
                int idx_name = 0, idx_align = -1, q;
                for (q = 0; q < (int)nfmt; q++) {
                    if (!strcmp(style_fmt[q], "name")) idx_name = q;
                    if (!strcmp(style_fmt[q], "alignment")) idx_align = q;
                }
                if (idx_align < 0 && np2 > 18) idx_align = 18;
                if (idx_name >= 0 && idx_name < np2 && idx_align >= 0 && idx_align < np2) {
                    Span nm = sp_trim(parts[idx_name]);
                    Span av = sp_trim(parts[idx_align]);
                    char *avc = span_dup(av);
                    char *e = NULL;
                    long al = strtol(avc, &e, 10);
                    if (e && (!*e) && al >= 1 && al <= 9) {
                        char *lc = span_dup(nm);
                        size_t z;
                        for (z = 0; lc[z]; z++) lc[z] = (char)tolower((unsigned char)lc[z]);
                        if (namap == amapcap) {
                            amapcap = amapcap ? amapcap * 2 : 16;
                            amap = (AlignEnt *)realloc(amap, amapcap * sizeof(AlignEnt));
                        }
                        /* dict semantics: overwrite existing */
                        {
                            size_t ex = 0;
                            int found = 0;
                            for (ex = 0; ex < namap; ex++)
                                if (!strcmp(amap[ex].name, lc)) { found = 1; break; }
                            if (found) { amap[ex].align = (int)al; free(lc); }
                            else { amap[namap].name = lc; amap[namap].align = (int)al; namap++; }
                        }
                    }
                    free(avc);
                }
            }
        }
    }
    ctx.src_res_y = src_res_y;

    sb_printf(&gba_style,
              "Style: Default,%s,%d,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,"
              "-1,0,0,0,100,100,0,0,1,%s,0,2,14,14,12,1",
              font_name, target_fontsize, outline_buf);

    /* main pass */
    for (li = 0; li < nlines; li++) {
        Span line = lines[li];
        Span stripped = sp_trim(line);
        if (stripped.len >= 1 && stripped.p[0] == '[' && stripped.len >= 2 &&
            stripped.p[stripped.len - 1] == ']') {
            if (in_script_info) {
                if (!wrote_px) sl_push(&out_lines, span_dup((Span){"PlayResX: 480", 13}));
                if (!wrote_py) sl_push(&out_lines, span_dup((Span){"PlayResY: 320", 13}));
            }
            in_script_info = sp_ieq_cstr(stripped, "[Script Info]");
            in_styles = sp_ieq_cstr(stripped, "[V4+ Styles]") || sp_ieq_cstr(stripped, "[V4 Styles]");
            sl_push(&out_lines, span_dup(line));
            continue;
        }
        if (in_script_info) {
            if (sp_startswith_ci(stripped, "playresx:")) {
                sl_push(&out_lines, span_dup((Span){"PlayResX: 480", 13}));
                wrote_px = 1;
                continue;
            } else if (sp_startswith_ci(stripped, "playresy:")) {
                sl_push(&out_lines, span_dup((Span){"PlayResY: 320", 13}));
                wrote_py = 1;
                continue;
            }
        }
        if (in_styles && sp_startswith_ci(stripped, "style:")) {
            Span parts[40];
            int np2 = sp_split_max((Span){stripped.p + 6, stripped.len - 6}, ',', 1000000, parts, 40);
            Span nm = np2 ? sp_trim(parts[0]) : (Span){"Default", 7};
            int st_align = 2;
            size_t q;
            SB nb = {0};
            for (q = 0; q < namap; q++) {
                Span en = {amap[q].name, strlen(amap[q].name)};
                if (sp_ieq(en, nm)) { st_align = amap[q].align; break; }
            }
            sb_puts(&nb, "Style: ");
            sb_putn(&nb, nm.p, nm.len);
            sb_printf(&nb, ",%s,%d,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,"
                           "-1,0,0,0,100,100,0,0,1,%s,0,%d,14,14,12,1",
                      font_name, target_fontsize, outline_buf, st_align);
            sl_push(&out_lines, sb_done(&nb, NULL));
            continue;
        }
        if (sp_startswith_ci(stripped, "dialogue:")) {
            Span dparts[12];
            int nd = sp_split_max(line, ',', 9, dparts, 10);
            if (nd == 10) {
                Span orig_style_s = sp_trim(dparts[3]);
                Span orig_effect_s = sp_trim(dparts[8]);
                char *orig_style = span_dup(orig_style_s);
                char *orig_effect = span_dup(orig_effect_s);
                char *txt = span_dup(dparts[9]);
                size_t txtlen = strlen(txt);
                char *pos_prefix = NULL;
                int an_val = -1;
                double rx = 0, ry = 0;
                int has_an = 0, has_pos = 0, has_move = 0;
                char *color_tag = NULL;
                size_t z;
                for (z = 0; orig_style[z]; z++) orig_style[z] = (char)tolower((unsigned char)orig_style[z]);
                for (z = 0; orig_effect[z]; z++) orig_effect[z] = (char)tolower((unsigned char)orig_effect[z]);

                if (has_alpha_glow((Span){txt, txtlen})) { free(orig_style); free(orig_effect); free(txt); continue; }
                {
                    size_t nl2;
                    char *nt = strip_drawing_polygons((Span){txt, txtlen}, &nl2);
                    free(txt); txt = nt; txtlen = nl2;
                }
                {
                    size_t cl2;
                    char *clean = strip_brace_blocks(txt, txtlen, &cl2);
                    Span cs = sp_trim((Span){clean, cl2});
                    int skip_ev = (cs.len == 0) || is_drawing_coords(cs);
                    free(clean);
                    if (skip_ev) { free(orig_style); free(orig_effect); free(txt); continue; }
                }
                {
                    double px, py;
                    has_an = find_an_tag((Span){txt, txtlen}, &an_val);
                    has_pos = find_pos_tag((Span){txt, txtlen}, &px, &py, 0);
                    if (has_pos) { rx = px; ry = py; }
                    else {
                        has_move = find_pos_tag((Span){txt, txtlen}, &px, &py, 1);
                        if (has_move) { rx = px; ry = py; }
                    }
                }
                if (!plain_white) color_tag = extract_color_tag((Span){txt, txtlen});
                {
                    size_t nl2;
                    char *nt = strip_brace_blocks(txt, txtlen, &nl2);
                    free(txt); txt = nt; txtlen = nl2;
                    nt = strip_supplementary(txt, txtlen, &nl2);
                    free(txt); txt = nt; txtlen = nl2;
                    nt = collapse_spaces((Span){txt, txtlen}, &nl2);
                    free(txt); txt = nt; txtlen = nl2;
                    {
                        Span tr = sp_trim((Span){txt, txtlen});
                        if (tr.p != txt || tr.len != txtlen) {
                            char *nt2 = span_dup(tr);
                            free(txt); txt = nt2; txtlen = tr.len;
                        }
                    }
                }
                if (!txtlen) { free(orig_style); free(orig_effect); free(txt); free(color_tag); continue; }
                {
                    char *s1 = span_dup(sp_trim(dparts[1]));
                    char *s2 = span_dup(sp_trim(dparts[2]));
                    double s_sec = agv_parse_ts_sec(s1);
                    double e_sec = agv_parse_ts_sec(s2);
                    int is_fx = !strcmp(orig_effect, "fx") && (has_pos || has_move);
                    if (is_fx) {
                        if (ctx.nfx == ctx.fxcap) {
                            ctx.fxcap = ctx.fxcap ? ctx.fxcap * 2 : 32;
                            ctx.fx = (FxWord *)realloc(ctx.fx, ctx.fxcap * sizeof(FxWord));
                        }
                        ctx.fx[ctx.nfx].s = s_sec;
                        ctx.fx[ctx.nfx].e = e_sec;
                        ctx.fx[ctx.nfx].x = rx;
                        ctx.fx[ctx.nfx].y = ry;
                        ctx.fx[ctx.nfx].txt = span_dup((Span){txt, txtlen});
                        ctx.nfx++;
                        free(s1); free(s2);
                        free(orig_style); free(orig_effect); free(txt); free(color_tag);
                        continue;
                    }
                    norm_flush_fx(&ctx);
                    if (has_pos || has_move) {
                        double eff_w = (rx > src_res_x) ? (rx > 1280.0 ? 1920.0 : 1280.0) : src_res_x;
                        double eff_h = (ry > src_res_y) ? (ry > 720.0 ? 1080.0 : 720.0) : src_res_y;
                        double nxr = rx / eff_w;
                        double nyr = ry / eff_h;
                        int nx, ny;
                        SB pb = {0};
                        if (nxr < 0.14) nxr = 0.14;
                        if (nxr > 0.86) nxr = 0.86;
                        if (nyr < 0.09) nyr = 0.09;
                        if (nyr > 0.75) nyr = 0.75;
                        nx = (int)rint(nxr * (double)target_res_x);
                        ny = (int)rint(nyr * (double)target_res_y);
                        sb_printf(&pb, "{\\" "an%d\\" "pos(%d,%d)", has_an ? an_val : 8, nx, ny);
                        if (color_tag) sb_puts(&pb, color_tag);
                        sb_putc(&pb, '}');
                        pos_prefix = sb_done(&pb, NULL);
                    } else if (has_an && an_val != 2) {
                        SB pb = {0};
                        sb_printf(&pb, "{\\" "an%d", an_val);
                        if (color_tag) sb_puts(&pb, color_tag);
                        sb_putc(&pb, '}');
                        pos_prefix = sb_done(&pb, NULL);
                    } else if (color_tag) {
                        SB pb = {0};
                        sb_putc(&pb, '{');
                        sb_puts(&pb, color_tag);
                        sb_putc(&pb, '}');
                        pos_prefix = sb_done(&pb, NULL);
                    }
                    {
                        SB key = {0};
                        int added;
                        sb_putn(&key, s1, strlen(s1)); sb_putc(&key, 31);
                        sb_putn(&key, s2, strlen(s2)); sb_putc(&key, 31);
                        sb_puts(&key, pos_prefix ? pos_prefix : ""); sb_putc(&key, 31);
                        {
                            Span tt = sp_trim((Span){txt, txtlen});
                            sb_putn(&key, tt.p, tt.len);
                        }
                        added = seen_add(&seen, key.buf ? key.buf : "");
                        free(key.buf);
                        if (added) {
                            SB nb = {0};
                            Span tt = sp_trim((Span){txt, txtlen});
                            sb_puts(&nb, "Dialogue: 0,");
                            sb_putn(&nb, s1, strlen(s1)); sb_putc(&nb, ',');
                            sb_putn(&nb, s2, strlen(s2));
                            sb_puts(&nb, ",Default,,0,0,0,,");
                            if (pos_prefix) sb_puts(&nb, pos_prefix);
                            sb_putn(&nb, tt.p, tt.len);
                            sl_push(&out_lines, sb_done(&nb, NULL));
                        }
                    }
                    free(s1); free(s2);
                }
                free(orig_style); free(orig_effect); free(txt); free(color_tag); free(pos_prefix);
                continue;
            }
        }
        sl_push(&out_lines, span_dup(line));
    }
    norm_flush_fx(&ctx);
    free(ctx.fx);

    /* post-pass: coalesce motion-tracked sign spans + dock low-Y signs */
    {
        typedef struct {
            double s, e, dur;
            char *parts[10];
            char *clean;
            int has_pos;
        } Diag;
        Diag *diags = NULL, *coal = NULL;
        size_t ndiag = 0, dcap = 0, uncoal = 0, ucap = 0, qi;
        StrList others = {0};
        for (li = 0; li < out_lines.n; li++) {
            char *ln2 = out_lines.v[li];
            if (!strncmp(ln2, "Dialogue:", 9)) {
                Span parts[12];
                int nd = sp_split_max((Span){ln2, strlen(ln2)}, ',', 9, parts, 10);
                if (nd == 10) {
                    Diag *d;
                    char *s1 = span_dup(sp_trim(parts[1]));
                    char *s2 = span_dup(sp_trim(parts[2]));
                    size_t cl2;
                    char *clean0 = strip_brace_blocks(parts[9].p, parts[9].len, &cl2);
                    Span cs = sp_trim((Span){clean0, cl2});
                    int hp = sp_contains_ci((Span){parts[9].p, parts[9].len}, "\\pos(") ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an4") >= 0 ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an5") >= 0 ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an6") >= 0 ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an7") >= 0 ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an8") >= 0 ||
                             sp_find_ci((Span){parts[9].p, parts[9].len}, "\\an9") >= 0;
                    if (ndiag == dcap) { dcap = dcap ? dcap * 2 : 64; diags = (Diag *)realloc(diags, dcap * sizeof(Diag)); }
                    d = &diags[ndiag++];
                    memset(d, 0, sizeof(*d));
                    d->s = agv_parse_ts_sec(s1);
                    d->e = agv_parse_ts_sec(s2);
                    free(s1); free(s2);
                    d->dur = (d->e - d->s) > 0.001 ? (d->e - d->s) : 0.001;
                    for (qi = 0; qi < 10; qi++) d->parts[qi] = span_dup(parts[qi]);
                    d->clean = span_dup(cs);
                    free(clean0);
                    d->has_pos = hp;
                    continue;
                }
            }
            sl_push(&others, ln2);
            out_lines.v[li] = NULL;
        }
        for (qi = 0; qi < ndiag; qi++) {
            Diag *d = &diags[qi];
            int merged = 0;
            if (d->has_pos && d->clean[0]) {
                size_t back, startb = uncoal > 6 ? uncoal - 6 : 0;
                for (back = uncoal; back-- > startb;) {
                    Diag *pv = &coal[back];
                    if (pv->has_pos && !strcasecmp(pv->clean, d->clean) &&
                        d->s <= pv->e + 0.16 && d->e >= pv->s) {
                        char tbuf[32];
                        if (d->s < pv->s) pv->s = d->s;
                        if (d->e > pv->e) pv->e = d->e;
                        if (d->dur >= pv->dur) {
                            free(pv->parts[9]);
                            pv->parts[9] = span_dup((Span){d->parts[9], strlen(d->parts[9])});
                            pv->dur = d->dur;
                        }
                        agv_sec_to_ass_time(pv->s, tbuf);
                        free(pv->parts[1]); pv->parts[1] = span_dup((Span){tbuf, strlen(tbuf)});
                        agv_sec_to_ass_time(pv->e, tbuf);
                        free(pv->parts[2]); pv->parts[2] = span_dup((Span){tbuf, strlen(tbuf)});
                        merged = 1;
                        break;
                    }
                }
            }
            if (!merged && d->e > d->s + 0.005) {
                size_t q2;
                if (uncoal == ucap) { ucap = ucap ? ucap * 2 : 64; coal = (Diag *)realloc(coal, ucap * sizeof(Diag)); }
                coal[uncoal++] = *d;   /* ownership of parts/clean moves to coal */
                for (q2 = 0; q2 < 10; q2++) d->parts[q2] = NULL;
                d->clean = NULL;
            } else {
                /* merged away or dropped: free its strings */
                size_t q2;
                for (q2 = 0; q2 < 10; q2++) { free(d->parts[q2]); d->parts[q2] = NULL; }
                free(d->clean);
                d->clean = NULL;
            }
        }
        /* dock low-Y signs to top-center when bottom dialogue overlaps */
        for (qi = 0; qi < uncoal; qi++) {
            Diag *d = &coal[qi];
            if (!d->has_pos) continue;
            {
                double px, py;
                if (find_pos_tag((Span){d->parts[9], strlen(d->parts[9])}, &px, &py, 0) && py >= 195.0) {
                    size_t q2;
                    int dock = 0;
                    for (q2 = 0; q2 < uncoal; q2++) {
                        Diag *b = &coal[q2];
                        if (b->has_pos) continue;
                        if (d->s < b->e - 0.02 && d->e > b->s + 0.02) { dock = 1; break; }
                    }
                    if (dock) {
                        /* replace \an[1-9]\pos(...) with \an8 (all occurrences) */
                        char *t = d->parts[9];
                        size_t tl = strlen(t), ii = 0;
                        SB nb = {0};
                        while (ii < tl) {
                            if (t[ii] == '\\' && ii + 3 < tl && t[ii + 1] == 'a' && t[ii + 2] == 'n' &&
                                t[ii + 3] >= '1' && t[ii + 3] <= '9') {
                                size_t j = ii + 4;
                                if (j + 4 < tl && !memcmp(t + j, "\\pos(", 5)) {
                                    size_t k = j + 5;
                                    while (k < tl && t[k] != ')') k++;
                                    if (k < tl) {
                                        sb_puts(&nb, "\\an8");
                                        ii = k + 1;
                                        continue;
                                    }
                                }
                            }
                            sb_putc(&nb, t[ii]);
                            ii++;
                        }
                        free(t);
                        d->parts[9] = sb_done(&nb, NULL);
                    }
                }
            }
        }
        {
            StrList final_lines = {0};
            int has_v4 = 0;
            size_t q2;
            for (q2 = 0; q2 < others.n; q2++) {
                if (strstr(others.v[q2], "[V4+ Styles]")) has_v4 = 1;
                sl_push(&final_lines, others.v[q2]);
            }
            for (qi = 0; qi < uncoal; qi++) {
                Diag *d = &coal[qi];
                SB nb = {0};
                int q3;
                for (q3 = 0; q3 < 10; q3++) {
                    if (q3) sb_putc(&nb, ',');
                    sb_puts(&nb, d->parts[q3]);
                }
                {
                    char *joined = sb_done(&nb, NULL);
                    if (!has_v4 && strstr(joined, "[V4+ Styles]")) has_v4 = 1;
                    sl_push(&final_lines, joined);
                }
                for (q3 = 0; q3 < 10; q3++) free(d->parts[q3]);
                free(d->clean);
            }
            if (!has_v4) {
                /* insert gba style at index 0 */
                char *gs = span_dup((Span){gba_style.buf, gba_style.len});
                if (final_lines.n == final_lines.cap) {
                    final_lines.cap = final_lines.cap ? final_lines.cap * 2 : 64;
                    final_lines.v = (char **)realloc(final_lines.v, final_lines.cap * sizeof(char *));
                }
                memmove(final_lines.v + 1, final_lines.v, final_lines.n * sizeof(char *));
                final_lines.v[0] = gs;
                final_lines.n++;
            }
            {
                SB out = {0};
                for (q2 = 0; q2 < final_lines.n; q2++) {
                    if (q2) sb_putc(&out, '\n');
                    sb_puts(&out, final_lines.v[q2]);
                }
                /* free everything */
                sl_free_all(&final_lines);
                free(others.v);
                for (qi = 0; qi < ndiag; qi++) {
                    /* parts of merged-away diags were moved into coal (shared);
                     * frees handled: coal parts freed above; remaining diags
                     * not in coal have their own parts (dropped ones freed in
                     * loop; survivors' parts pointers were copied into coal
                     * structs and freed there — Diag structs in diags[] for
                     * survivors share parts pointers with coal entries, so
                     * only free clean for those). */
                    free(diags[qi].clean);
                }
                free(diags);
                free(coal);
                sl_free_all(&out_lines);
                for (li = 0; li < namap; li++) free(amap[li].name);
                free(amap);
                {
                    size_t q3;
                    for (q3 = 0; q3 < nfmt; q3++) free(style_fmt[q3]);
                }
                free(style_fmt);
                seen_free(&seen);
                free(lines);
                free(gba_style.buf);
                {
                    char *res = sb_done(&out, out_len);
                    free(norm);
                    return res;
                }
            }
        }
    }
}
