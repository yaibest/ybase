/* Translated from Winc (https://github.com/DEEIX-AI/Winc), crates/winc-preview/src/markdown/from_html.rs, Apache-2.0.
 * Here in C with limits; differences: a mark inside the same mark is not written again, "1." at a paragraph's start becomes
 * "1\.", "$" is left as it is, an address with brackets or spaces is written in <>. */
#include "text/mdhtml.h"
#include "base/util.h"
#include <stdlib.h>
#include <string.h>

#define FRAMES 12          /* quotes and lists in one another; deeper ones add no level */
#define SPANS 32           /* bold, links... open at once; past them they are only words */
#define COLS 64            /* a table's columns; the cells past them are left out */
#define OUT_MAX (4u << 20) /* the Markdown written; past it the rest is left out */
#define NAME 16
#define ATTR 2048          /* an attribute's value (an address); longer: cut, and no link */

enum { F_QUOTE, F_UL, F_OL, F_ITEM };
typedef struct { int kind, n; } frame;                   /* n: F_OL the next number, F_ITEM its lines' indent */
enum { S_MARK, S_CODE, S_LINK, S_PLAIN };
typedef struct { int kind; const char *mark; char name[NAME]; char *href; size_t at; } span;

typedef struct {
    yb_buf out, in;          /* what is written; the words of the block being read */
    yb_buf pre, cells;       /* a <pre>'s words; a table's cells, CELL after each, ROW after a row */
    bool rich, in_pre, in_table, in_cell, after_item, has_marker;
    char lang[32], marker[16];
    frame f[FRAMES]; int nf, lost;   /* lost: levels past FRAMES that are open */
    span s[SPANS]; int ns;
    char last[FRAMES * 14 + 1];      /* the prefix of the last block's further lines */
    int heading, skip, nested;
    size_t cell;
} writer;
#define CELL '\x1f'
#define ROW '\x1e'

/* ---- reading ---- */

static bool alpha(char c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
static bool alnum(char c) { return alpha(c) || (c >= '0' && c <= '9'); }
static bool blank(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

static bool one_of(const char *name, const char *list) {   /* list: "h1 h2 p " , a blank after each */
    size_t n = strlen(name);
    for (const char *p = list; n && (p = strstr(p, name)); p += n) if ((p == list || p[-1] == ' ') && p[n] == ' ') return true;
    return false;
}
static bool is_block(const char *n) { return one_of(n, "h1 h2 h3 h4 h5 h6 p div section article header footer main figure figcaption dt dd address center nav aside blockquote ul ol li pre hr "); }
static bool is_box(const char *n) { return one_of(n, "p div section article header footer main figure figcaption dt dd address center nav aside "); }
static bool is_skipped(const char *n) { return one_of(n, "script style head title template "); }

static size_t put_utf8(char *o, unsigned long c) {
    if (c == 0 || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) c = 0xFFFD;
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 63)); o[2] = (char)(0x80 | (c & 63)); return 3; }
    o[0] = (char)(0xF0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 63)); o[2] = (char)(0x80 | (c >> 6 & 63)); o[3] = (char)(0x80 | (c & 63));
    return 4;
}

/* the entity at s ("&..."): its bytes in o (at most 4), how much of s it is; 0 none */
static size_t entity(const char *s, size_t n, char *o, size_t *on) {
    static const struct { const char *name; unsigned c; } E[] = {
        { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", ' ' }, { "hellip", 0x2026 }, { "mdash", 0x2014 },
        { "ndash", 0x2013 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "ldquo", 0x201C }, { "rdquo", 0x201D }, { "middot", 0xB7 }, { "bull", 0x2022 },
        { "copy", 0xA9 }, { "reg", 0xAE }, { "trade", 0x2122 }, { "times", 0xD7 }, { "laquo", 0xAB }, { "raquo", 0xBB }, { "deg", 0xB0 }, { "euro", 0x20AC },
        { "larr", 0x2190 }, { "rarr", 0x2192 }, { "ensp", ' ' }, { "emsp", ' ' }, { "thinsp", ' ' },
    };
    size_t e = 1;
    while (e < n && e < 12 && (alnum(s[e]) || s[e] == '#')) e++;
    if (e >= n || s[e] != ';' || e < 2) return 0;
    if (s[1] == '#') {
        bool hex = (s[2] | 32) == 'x';
        unsigned long v = 0;
        size_t i = hex ? 3 : 2;
        if (i >= e) return 0;
        for (; i < e; i++) {
            char c = low(s[i]);
            int d = c >= '0' && c <= '9' ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d < 0) return 0;
            v = v * (hex ? 16 : 10) + (unsigned long)d;
            if (v > 0x10FFFF) v = 0x110000;
        }
        *on = v == 0xA0 ? put_utf8(o, ' ') : put_utf8(o, v);
        return e + 1;
    }
    for (size_t k = 0; k < sizeof E / sizeof E[0]; k++)
        if (strlen(E[k].name) == e - 1 && !memcmp(E[k].name, s + 1, e - 1)) { *on = put_utf8(o, E[k].c); return e + 1; }
    return 0;
}

/* an attribute's value, its entities read, into out (cut at cap); false: it is not there */
static bool attr(const char *s, size_t n, const char *key, char *out, size_t cap) {
    size_t kn = strlen(key);
    out[0] = 0;
    for (size_t i = 0; i < n;) {
        while (i < n && (blank(s[i]) || s[i] == '/')) i++;
        size_t a = i;
        while (i < n && !blank(s[i]) && s[i] != '=' && s[i] != '/') i++;
        size_t an = i - a;
        if (!an) { i++; continue; }
        while (i < n && blank(s[i])) i++;
        const char *v = "";
        size_t vn = 0;
        if (i < n && s[i] == '=') {
            i++;
            while (i < n && blank(s[i])) i++;
            char q = i < n && (s[i] == '"' || s[i] == '\'') ? s[i++] : 0;
            v = s + i;
            while (i < n && (q ? s[i] != q : !blank(s[i]))) i++;
            vn = (size_t)(s + i - v);
            if (q && i < n) i++;
        }
        bool same = an == kn;
        for (size_t k = 0; k < kn && same; k++) same = low(s[a + k]) == key[k];
        if (!same) continue;
        size_t o = 0;
        for (size_t k = 0; k < vn;) {
            char e[4];
            size_t en = 1, took = v[k] == '&' ? entity(v + k, vn - k, e, &en) : 0;
            if (!took) { e[0] = v[k]; took = en = 1; }
            if (o + en >= cap) {   /* cut, at a character */
                while (o && ((unsigned char)out[o - 1] & 0xC0) == 0x80) o--;
                if (o && (unsigned char)out[o - 1] >= 0xC0) o--;
                break;
            }
            memcpy(out + o, e, en);
            o += en;
            k += took;
        }
        out[o] = 0;
        return true;
    }
    return false;
}

static bool ci_find(const char *s, const char *what) {
    size_t n = strlen(what);
    for (; *s; s++) { size_t k = 0; while (k < n && low(s[k]) == what[k]) k++; if (k == n) return true; }
    return false;
}

static bool absolute(const char *u) {   /* a whole address, on one line */
    size_t n = strlen(u);
    for (const char *p = u; *p; p++) if ((unsigned char)*p < 0x20) return false;
    return n + 1 < ATTR && (strstr(u, "://") || ci_find(u, "mailto:"));
}

/* ---- writing ---- */

static void put(yb_buf *b, const char *s, size_t n) { if (b->len + n <= OUT_MAX) yb_buf_append(b, s, n); }
static void puts_(yb_buf *b, const char *s) { put(b, s, strlen(s)); }

static size_t longest_run(const char *s, size_t n, char c) {
    size_t best = 0, run = 0;
    for (size_t i = 0; i < n; i++) { run = s[i] == c ? run + 1 : 0; if (run > best) best = run; }
    return best;
}

static void address(yb_buf *b, const char *u) {
    while (blank(*u)) u++;
    size_t n = strlen(u);
    while (n && blank(u[n - 1])) n--;
    bool wrap = false;
    for (size_t i = 0; i < n; i++) wrap |= blank(u[i]) || u[i] == '(' || u[i] == ')' || u[i] == '<' || u[i] == '>';
    if (wrap) puts_(b, "<");
    for (size_t i = 0; i < n; i++) { if (u[i] == '<') puts_(b, "%3C"); else if (u[i] == '>') puts_(b, "%3E"); else put(b, u + i, 1); }
    if (wrap) puts_(b, ">");
}

static void escaped(yb_buf *b, const char *s, size_t n) {   /* what would be read as a mark gets a backslash */
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        #define IN_WORD(x) (alnum(x) || (unsigned char)(x) >= 0x80)
        bool mark = c && strchr("\\*`[]<~", c);
        if (c == '_') mark = !(i && IN_WORD(s[i - 1]) && i + 1 < n && IN_WORD(s[i + 1]));
        if (mark) puts_(b, "\\");
        put(b, s + i, 1);
    }
}

static void emit(writer *w, const char *s, size_t n) {   /* a block, each line behind its quotes' and items' prefix */
    char first[sizeof w->last] = "", rest[sizeof w->last] = "";
    size_t a = 0, r = 0;
    int inner = -1;
    bool marker = w->has_marker;
    for (int i = 0; i < w->nf; i++) if (w->f[i].kind == F_ITEM) inner = i;
    for (int i = 0; i < w->nf; i++) {
        if (w->f[i].kind == F_QUOTE) { memcpy(first + a, "> ", 2); memcpy(rest + r, "> ", 2); a += 2; r += 2; }
        else if (w->f[i].kind == F_ITEM) {
            size_t k = (size_t)w->f[i].n;
            if (marker && i == inner) memcpy(first + a, w->marker, k); else memset(first + a, ' ', k);
            memset(rest + r, ' ', k);
            a += k; r += k;
        }
    }
    first[a] = rest[r] = 0;
    w->has_marker = false;
    if (w->out.len) {
        puts_(&w->out, "\n");
        if (!(marker && w->after_item)) {   /* the empty line between two blocks: the quotes both are in */
            size_t k = 0;
            while (w->last[k] && w->last[k] == rest[k]) k++;
            while (k && rest[k - 1] == ' ') k--;
            put(&w->out, rest, k);
            puts_(&w->out, "\n");
        }
    }
    for (size_t i = 0, line = 0; i <= n; line++) {
        const char *nl = i < n ? memchr(s + i, '\n', n - i) : NULL;
        size_t e = nl ? (size_t)(nl - s) : n;
        const char *pre = line ? rest : first;
        size_t pn = line ? r : a, k = e;
        while (k > i && blank(s[k - 1])) k--;
        if (k == i) while (pn && pre[pn - 1] == ' ') pn--;
        if (line) puts_(&w->out, "\n");
        put(&w->out, pre, pn);
        put(&w->out, s + i, k - i);
        i = e + 1;
        if (!nl) break;
    }
    if (marker) w->rich = true;
    w->after_item = inner >= 0;
    memcpy(w->last, rest, r + 1);
}

static void wrap(writer *w, const char *s, size_t n, const char *open, const char *close) {   /* the blanks at its ends stay outside */
    size_t a = 0, b = n;
    while (a < b && blank(s[a])) a++;
    while (b > a && blank(s[b - 1])) b--;
    put(&w->in, s, a);
    if (b > a) {
        puts_(&w->in, open);
        put(&w->in, s + a, b - a);
        puts_(&w->in, close);
        w->rich = true;
    }
    put(&w->in, s + b, n - b);
}

static void close_spans(writer *w, int from) {
    while (w->ns > from) {
        span *s = &w->s[--w->ns];
        size_t at = s->at < w->in.len ? s->at : w->in.len, n = w->in.len - at;
        if (s->kind != S_PLAIN && n) {
            char *inner = malloc(n + 1);
            if (!inner) abort();
            memcpy(inner, w->in.p + at, n);
            inner[n] = 0;
            w->in.len = at;
            if (s->kind == S_MARK) wrap(w, inner, n, s->mark, s->mark);
            else if (s->kind == S_CODE) {
                size_t run = longest_run(inner, n, '`') + 1, a = 0, b = n;
                while (a < b && blank(inner[a])) a++;
                while (b > a && blank(inner[b - 1])) b--;
                if (run > 32) run = 32;
                char t[40];
                size_t k = 0;
                bool pad = b > a && (inner[a] == '`' || inner[b - 1] == '`');
                while (k < run) t[k++] = '`';
                t[k] = 0;
                if (b > a) {
                    char o[44], c[44];
                    yb_snprintf(o, sizeof o, "%s%s", t, pad ? " " : "");
                    yb_snprintf(c, sizeof c, "%s%s", pad ? " " : "", t);
                    wrap(w, inner, n, o, c);
                }
            } else {
                yb_buf c = { 0 };
                yb_buf_puts(&c, "](");
                address(&c, s->href);
                yb_buf_append(&c, ")", 2);   /* (its NUL too) */
                wrap(w, inner, n, "[", c.p);
                yb_buf_free(&c);
            }
            free(inner);
        }
        free(s->href);
        s->href = NULL;
    }
}

static void open_span(writer *w, int kind, const char *name, const char *mark, const char *href) {
    if (w->ns == SPANS) return;
    for (int i = 0; i < w->ns; i++) {   /* the same mark, or anything in code: once is enough */
        if ((kind == S_MARK && w->s[i].kind == S_MARK && !strcmp(w->s[i].mark, mark)) || w->s[i].kind == S_CODE || (kind == S_LINK && w->s[i].kind == S_LINK)) kind = S_PLAIN;
    }
    span *s = &w->s[w->ns++];
    memset(s, 0, sizeof *s);
    s->kind = kind;
    s->mark = mark;
    s->at = w->in.len;
    s->href = kind == S_LINK ? yb_strdup(href) : NULL;
    yb_snprintf(s->name, sizeof s->name, "%s", name);
}

static void flush(writer *w) {   /* the words read so far, as a paragraph or a heading */
    close_spans(w, 0);
    const char *s = w->in.p;
    size_t a = 0, b = w->in.len;
    for (bool more = true; more;) {   /* blanks and line breaks at its ends */
        more = false;
        while (a < b && blank(s[a])) a++;
        while (b > a && blank(s[b - 1])) b--;
        if (b - a >= 2 && s[a] == '\\' && s[a + 1] == '\n') { a += 2; more = true; }
        size_t k = 0;
        while (k < b - a && s[b - 1 - k] == '\\') k++;
        if (k % 2) { b--; more = true; }
    }
    int h = w->heading;
    w->heading = 0;
    if (b > a) {
        yb_buf t = { 0 };
        if (h) {
            for (int i = 0; i < h; i++) yb_buf_puts(&t, "#");
            yb_buf_puts(&t, " ");
            for (size_t i = a; i < b; i++) {
                if (s[i] == '\\' && i + 1 < b && s[i + 1] == '\n') { yb_buf_puts(&t, " "); i++; }
                else yb_buf_append(&t, s + i, 1);
            }
            w->rich = true;
        } else {   /* its first words not read as a heading, a list, a quote */
            size_t d = a;
            while (d < b && s[d] >= '0' && s[d] <= '9') d++;
            if (d > a && d + 1 < b && (s[d] == '.' || s[d] == ')') && s[d + 1] == ' ') { yb_buf_append(&t, s + a, d - a); a = d; yb_buf_puts(&t, "\\"); }
            else if (s[a] == '#' || (a + 1 < b && strchr("-+>", s[a]) && s[a + 1] == ' ')) yb_buf_puts(&t, "\\");
            yb_buf_append(&t, s + a, b - a);
        }
        w->in.len = 0;
        emit(w, t.p, t.len);
        yb_buf_free(&t);
    }
    w->in.len = 0;
}

static void end_item(writer *w) {   /* the item the words are in (not a list's further in); one with nothing in it: its mark */
    int i = w->nf - 1;
    while (i >= 0 && w->f[i].kind != F_ITEM) { if (w->f[i].kind != F_QUOTE) return; i--; }
    if (i < 0) return;
    if (w->has_marker) emit(w, "", 0);
    w->nf = i;
}

static void push_frame(writer *w, int kind, int n) {
    if (w->nf == FRAMES) { w->lost++; return; }
    w->f[w->nf++] = (frame){ kind, n };
}

static void pop_frame(writer *w, bool quote) {
    if (w->lost) { w->lost--; return; }
    for (int i = w->nf - 1; i >= 0; i--)
        if (quote ? w->f[i].kind == F_QUOTE : w->f[i].kind == F_UL || w->f[i].kind == F_OL) { w->nf = i; return; }
}

static void code_lang(writer *w, const char *at, size_t an) {
    char c[256];
    if (!attr(at, an, "class", c, sizeof c)) return;
    for (char *p = c; *p; p++) {
        if (p != c && !blank(p[-1])) continue;
        size_t k = !strncmp(p, "language-", 9) ? 9 : !strncmp(p, "lang-", 5) ? 5 : 0, n = 0;
        if (!k) continue;
        while (p[k + n] && !blank(p[k + n]) && p[k + n] != '`') n++;
        yb_snprintf(w->lang, sizeof w->lang, "%.*s", (int)n, p + k);
        return;
    }
}

static void write_table(writer *w) {
    int cols = 0, rows = 0, c = 0;
    const char *s = w->cells.p;
    for (size_t i = 0; i < w->cells.len; i++) {
        if (s[i] == CELL && c < COLS) c++;
        if (s[i] == ROW) { if (c) rows++; if (c > cols) cols = c; c = 0; }
    }
    if (!rows) return;
    yb_buf t = { 0 };
    bool one = rows == 1 && cols == 1;   /* a page's frame, not a table */
    int row = 0;
    c = 0;
    for (size_t i = 0, a = 0; i < w->cells.len; i++) {
        if (s[i] == CELL) {
            if (c < COLS) { if (!one) yb_buf_puts(&t, c ? " " : "| "); yb_buf_append(&t, s + a, i - a); if (!one) yb_buf_puts(&t, " |"); c++; }
            a = i + 1;
        } else if (s[i] == ROW) {
            a = i + 1;
            if (!c) continue;
            for (; c < cols; c++) yb_buf_puts(&t, "  |");
            if (!row++ && !one) { yb_buf_puts(&t, "\n|"); for (int k = 0; k < cols; k++) yb_buf_puts(&t, " --- |"); }
            if (row < rows) yb_buf_puts(&t, "\n");
            c = 0;
        }
    }
    emit(w, t.p ? t.p : "", t.len);
    yb_buf_free(&t);
    if (!one) w->rich = true;
}

static void end_cell(writer *w) {
    close_spans(w, 0);
    size_t at = w->cell < w->in.len ? w->cell : w->in.len, b = w->in.len;
    const char *s = w->in.p;
    while (at < b && blank(s[at])) at++;
    while (b > at && blank(s[b - 1])) b--;
    for (size_t i = at; i < b; i++) {
        if (s[i] == '|') puts_(&w->cells, "\\|");
        else if (s[i] == '\n') puts_(&w->cells, " ");
        else put(&w->cells, s + i, 1);
    }
    yb_buf_append(&w->cells, &(char){ CELL }, 1);
    w->in.len = w->cell < w->in.len ? w->cell : w->in.len;
    w->in_cell = false;
}

static void end_table(writer *w) {
    if (w->in_cell) end_cell(w);
    yb_buf_append(&w->cells, &(char){ ROW }, 1);
    w->in_table = false;
    w->nested = 0;
    close_spans(w, 0);
    w->in.len = 0;
    write_table(w);
    w->cells.len = 0;
}

static void end_pre(writer *w) {
    const char *s = w->pre.p ? w->pre.p : "";
    size_t a = 0, b = w->pre.len;
    while (a < b && s[a] == '\n') a++;
    while (b > a && s[b - 1] == '\n') b--;
    size_t run = longest_run(s + a, b - a, '`');
    yb_buf t = { 0 };
    for (size_t i = 0; i < (run > 2 ? run + 1 : 3); i++) yb_buf_puts(&t, "`");
    size_t fence = t.len;
    yb_buf_puts(&t, w->lang);
    yb_buf_puts(&t, "\n");
    yb_buf_append(&t, s + a, b - a);
    yb_buf_puts(&t, "\n");
    for (size_t i = 0; i < fence; i++) yb_buf_puts(&t, "`");
    emit(w, t.p, t.len);
    yb_buf_free(&t);
    w->pre.len = 0;
    w->in_pre = false;
    w->rich = true;
}

static void on_open(writer *w, const char *name, const char *at, size_t an) {
    char v[ATTR];
    if (is_skipped(name)) { w->skip++; return; }
    if (w->skip) return;
    if (w->in_pre) {
        if (!strcmp(name, "br")) puts_(&w->pre, "\n");
        else if (!strcmp(name, "code") && !w->lang[0]) code_lang(w, at, an);
        return;
    }
    if (w->in_table) {
        if (!strcmp(name, "table")) w->nested++;
        else if (!w->nested && (!strcmp(name, "td") || !strcmp(name, "th"))) {
            if (w->in_cell) end_cell(w);   /* (one before it not closed) */
            w->in.len = 0;
            w->cell = 0;
            w->in_cell = true;
            return;
        } else if (!w->nested && !strcmp(name, "tr")) {
            if (w->in_cell) end_cell(w);
            yb_buf_append(&w->cells, &(char){ ROW }, 1);
            return;
        }
        if (!strcmp(name, "br")) { puts_(&w->in, "<br>"); return; }
        if (is_block(name) || !strcmp(name, "table") || !strcmp(name, "td") || !strcmp(name, "tr")) { puts_(&w->in, " "); return; }   /* a cell is one line */
    }
    if (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) { flush(w); w->heading = name[1] - '0'; }
    else if (is_box(name)) flush(w);
    else if (!strcmp(name, "blockquote")) { flush(w); push_frame(w, F_QUOTE, 0); }
    else if (!strcmp(name, "ul") || !strcmp(name, "ol")) {
        flush(w);
        long n = name[0] == 'o' && attr(at, an, "start", v, sizeof v) && strlen(v) < 10 ? strtol(v, NULL, 10) : 1;
        push_frame(w, name[0] == 'o' ? F_OL : F_UL, n < 0 || n > 999999999 ? 1 : (int)n);
    } else if (!strcmp(name, "li")) {
        flush(w);
        if (w->lost) return;
        end_item(w);
        int l = w->nf - 1;
        while (l >= 0 && w->f[l].kind != F_UL && w->f[l].kind != F_OL) l--;
        if (l >= 0 && w->f[l].kind == F_OL) { yb_snprintf(w->marker, sizeof w->marker, "%d. ", w->f[l].n); if (w->f[l].n < 999999999) w->f[l].n++; }
        else yb_snprintf(w->marker, sizeof w->marker, "- ");
        if (w->nf == FRAMES) return;   /* (no room for the item: its words go on as the list's) */
        push_frame(w, F_ITEM, (int)strlen(w->marker));
        w->has_marker = true;
    } else if (!strcmp(name, "pre")) { flush(w); w->in_pre = true; w->lang[0] = 0; code_lang(w, at, an); }
    else if (!strcmp(name, "table")) { flush(w); w->in_table = true; w->in_cell = false; w->nested = 0; w->cells.len = 0; }
    else if (!strcmp(name, "hr")) { flush(w); emit(w, "---", 3); w->rich = true; }
    else if (!strcmp(name, "br")) puts_(&w->in, "\\\n");
    else if (!strcmp(name, "img")) {
        char src[ATTR];
        bool ok = attr(at, an, "src", src, sizeof src) && absolute(src);
        attr(at, an, "alt", v, sizeof v);
        for (char *p = v; *p; p++) if (blank(*p)) *p = ' ';
        if (ok) puts_(&w->in, "![");
        escaped(&w->in, v, strlen(v));
        if (ok) { puts_(&w->in, "]("); address(&w->in, src); puts_(&w->in, ")"); w->rich = true; }
    } else if (!strcmp(name, "input")) {
        if (attr(at, an, "type", v, sizeof v) && ci_find(v, "checkbox")) puts_(&w->in, attr(at, an, "checked", v, sizeof v) ? "[x] " : "[ ] ");
    } else if (!strcmp(name, "a")) {
        bool ok = attr(at, an, "href", v, sizeof v) && absolute(v);
        open_span(w, ok ? S_LINK : S_PLAIN, name, NULL, v);
    } else if (one_of(name, "code kbd samp tt ")) open_span(w, S_CODE, name, NULL, NULL);
    else if (one_of(name, "strong b em i del s strike span ")) {
        const char *mark = one_of(name, "strong b ") ? "**" : one_of(name, "em i ") ? "*" : name[0] == 's' && name[1] == 'p' ? NULL : "~~";
        attr(at, an, "style", v, sizeof v);
        char *o = v;
        for (char *p = v; *p; p++) if (!blank(*p)) *o++ = low(*p);
        *o = 0;
        if (mark && !strcmp(mark, "**") && (strstr(v, "font-weight:normal") || strstr(v, "font-weight:400"))) mark = NULL;
        else if (!strcmp(name, "span")) mark = strstr(v, "font-weight:bold") || strstr(v, "font-weight:600") || strstr(v, "font-weight:700") ? "**" : strstr(v, "font-style:italic") ? "*" : NULL;
        open_span(w, mark ? S_MARK : S_PLAIN, name, mark, NULL);
    }
}

static void on_close(writer *w, const char *name) {
    if (w->skip) { if (is_skipped(name)) w->skip--; return; }
    if (w->in_pre) { if (!strcmp(name, "pre")) end_pre(w); return; }
    if (w->in_table) {
        if (!strcmp(name, "table")) { if (w->nested) w->nested--; else end_table(w); return; }
        if (!w->nested && (!strcmp(name, "td") || !strcmp(name, "th"))) { if (w->in_cell) end_cell(w); return; }
        if (!w->nested && !strcmp(name, "tr")) { if (w->in_cell) end_cell(w); yb_buf_append(&w->cells, &(char){ ROW }, 1); return; }
        if (is_block(name)) return;
    }
    if ((name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]) || is_box(name)) flush(w);
    else if (!strcmp(name, "blockquote")) { flush(w); if (!w->lost) end_item(w); pop_frame(w, true); w->rich = true; w->after_item = false; }
    else if (!strcmp(name, "ul") || !strcmp(name, "ol")) {
        flush(w);
        if (!w->lost) end_item(w);
        pop_frame(w, false);
        w->rich = true;
        w->after_item = false;
        for (int i = 0; i < w->nf; i++) w->after_item |= w->f[i].kind == F_ITEM;
    } else if (!strcmp(name, "li")) { flush(w); if (!w->lost) end_item(w); }
    else for (int i = w->ns - 1; i >= 0; i--) if (!strcmp(w->s[i].name, name)) { close_spans(w, i); break; }
}

static void on_text(writer *w, const char *s, size_t n) {
    if (w->skip || (w->in_table && !w->in_cell)) return;
    yb_buf t = { 0 };
    bool code = false;
    for (int i = 0; i < w->ns; i++) code |= w->s[i].kind == S_CODE;
    bool space = !w->in.len || blank(w->in.p[w->in.len - 1]);
    for (size_t i = 0; i < n;) {
        char e[4];
        size_t en = 1, took = s[i] == '&' ? entity(s + i, n - i, e, &en) : 0;
        if (!took) {
            took = 1;
            if ((unsigned char)s[i] == 0xC2 && i + 1 < n && (unsigned char)s[i + 1] == 0xA0) { e[0] = ' '; took = 2; }   /* a no-break space */
            else e[0] = s[i];
        }
        i += took;
        if (en == 1 && (unsigned char)e[0] < 0x20 && !blank(e[0])) continue;
        if (w->in_pre) { if (e[0] != '\r') yb_buf_append(&t, e, en); continue; }
        if (en == 1 && blank(e[0])) { if (!space) yb_buf_puts(&t, " "); space = true; continue; }
        yb_buf_append(&t, e, en);
        space = false;
    }
    if (t.len) {
        if (w->in_pre) put(&w->pre, t.p, t.len);
        else if (code) put(&w->in, t.p, t.len);
        else escaped(&w->in, t.p, t.len);
    }
    yb_buf_free(&t);
}

char *yb_md_from_html(const char *s, size_t n, bool *rich, size_t *out_n) {
    *rich = false;
    if (out_n) *out_n = 0;
    if (!s || n > YB_MDHTML_MAX) return NULL;
    writer *w = calloc(1, sizeof *w);
    if (!w) abort();
    for (size_t i = 0; i < n;) {
        const char *lt = memchr(s + i, '<', n - i);
        size_t at = lt ? (size_t)(lt - s) : n;
        if (at > i) { on_text(w, s + i, at - i); i = at; continue; }
        if (n - i >= 4 && !memcmp(s + i, "<!--", 4)) {
            size_t k = i + 4;
            while (k + 2 < n && memcmp(s + k, "-->", 3)) k++;
            i = k + 2 < n ? k + 3 : n;
            continue;
        }
        bool close = i + 1 < n && s[i + 1] == '/';
        size_t b = i + 1 + close;
        if (b < n && (s[b] == '!' || s[b] == '?')) { const char *gt = memchr(s + b, '>', n - b); i = gt ? (size_t)(gt - s) + 1 : n; continue; }
        if (b >= n || !alpha(s[b])) { on_text(w, "&lt;", 4); i++; continue; }
        size_t e = b, name_end;
        while (e < n && (alnum(s[e]) || s[e] == '-')) e++;
        name_end = e;
        char q = 0;
        for (; e < n && (q || s[e] != '>'); e++) { if (q) { if (s[e] == q) q = 0; } else if (s[e] == '"' || s[e] == '\'') q = s[e]; }
        char name[NAME] = "";
        if (name_end - b < sizeof name) for (size_t k = 0; k < name_end - b; k++) name[k] = low(s[b + k]);
        if (close) on_close(w, name); else on_open(w, name, s + name_end, e - name_end);
        i = e < n ? e + 1 : n;
    }
    if (w->in_pre) end_pre(w);
    if (w->in_table) end_table(w);
    flush(w);
    if (w->has_marker) emit(w, "", 0);
    char *out = NULL;
    if (w->out.len) {
        yb_buf_append(&w->out, "\n", 1);
        *rich = w->rich;
        if (out_n) *out_n = w->out.len;
        out = yb_buf_take(&w->out);
    }
    yb_buf_free(&w->out); yb_buf_free(&w->in); yb_buf_free(&w->pre); yb_buf_free(&w->cells);
    free(w);
    return out;
}
