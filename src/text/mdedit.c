/* Translated from Winc (https://github.com/DEEIX-AI/Winc), crates/winc-preview/src/markdown/enter.rs and
 * crates/winc-app/src/app/preview/markdown/live.rs, Apache-2.0. */
/* The keys of writing Markdown (mdedit.h). Only the lines around the caret are read, not a parsed text: what is typed
 * faster than the view is laid out is right too. */
#include "text/mdline.h"
#include "text/mdcells.h"
#include <stdlib.h>
#include <string.h>

#define RENUMBER_LINES 2000     /* lines of a list numbered again after a new item; the ones after keep their numbers */

/* ---- lines ---- */

static bool sp(char c) { return c == ' ' || c == '\t'; }
bool yb_md_space(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) if (!sp(s[i]) && s[i] != '\r') return false;
    return true;
}

int yb_md_depth(const char *s, size_t quote) {
    int d = 0;
    for (size_t i = 0; i < quote; i++) d += s[i] == '>';
    return d;
}

static bool is_rule(const char *s, size_t n) {   /* "- - -", "***" */
    char c = 0;
    int k = 0;
    for (size_t i = 0; i < n; i++) {
        if (sp(s[i]) || s[i] == '\r') continue;
        if (!c && s[i] != '-' && s[i] != '*' && s[i] != '_') return false;
        if (!c) c = s[i];
        else if (s[i] != c) return false;
        k++;
    }
    return k >= 3;
}

yb_md_prefix yb_md_parse(const char *s, size_t n) {
    yb_md_prefix p = { 0 };
    size_t at = 0;
    for (;;) {   /* a quote's level: up to 3 spaces, ">", a space of its own */
        size_t k = at;
        while (k < n && s[k] == ' ') k++;
        if (k - at > 3 || k >= n || s[k] != '>') break;
        at = k + 1;
        if (at < n && sp(s[at])) at++;
    }
    p.quote = p.rest = at;
    size_t i = at;
    while (i < n && sp(s[i])) i++;
    size_t b = i;
    if (b < n && (s[b] == '-' || s[b] == '*' || s[b] == '+')) b++;
    else {
        while (b < n && b - i < 9 && s[b] >= '0' && s[b] <= '9') b++;
        if (b == i || b >= n || (s[b] != '.' && s[b] != ')')) return p;
        b++;
    }
    size_t g = b;
    while (g < n && sp(s[g])) g++;
    if (g == b || is_rule(s + i, n - i)) return p;
    p.ind = i - at;
    p.bul = b - i;
    p.gap = g - b;
    p.rest = g;
    if (n - g >= 3 && s[g] == '[' && s[g + 2] == ']' && (s[g + 1] == ' ' || s[g + 1] == 'x' || s[g + 1] == 'X') && (n - g == 3 || s[g + 3] == ' ')) {
        p.task = true;
        p.checked = s[g + 1] != ' ';
        p.rest = n - g == 3 ? n : g + 4;
    }
    return p;
}

int yb_md_heading(const char *s, size_t n, size_t *words) {
    size_t k = 0, m;
    if (words) *words = 0;
    while (k < n && s[k] == ' ' && k < 4) k++;
    for (m = k; m < n && s[m] == '#';) m++;
    if (k > 3 || m == k || m - k > 6 || (m < n && !sp(s[m]))) return 0;
    int level = (int)(m - k);
    while (m < n && sp(s[m])) m++;
    if (words) *words = m;
    return level;
}

size_t yb_md_line_end(const yb_text *t, size_t line) {
    size_t a = yb_text_line_start(t, line), e = yb_text_line_end(t, line);
    return e > a && yb_text_byte(t, e - 1) == '\r' ? e - 1 : e;
}
char *yb_md_line(const yb_text *t, size_t line, size_t *n) {
    size_t a = yb_text_line_start(t, line), e = yb_md_line_end(t, line);
    *n = e - a;
    char *s = yb_text_dup(t, a, e - a);
    return s ? s : yb_calloc(1, 1);
}
size_t yb_md_head(const yb_text *t, size_t line, char *buf) {
    size_t a = yb_text_line_start(t, line), n = yb_md_line_end(t, line) - a;
    n = yb_text_read(t, a, n < YB_MD_HEAD - 1 ? n : YB_MD_HEAD - 1, buf);
    buf[n] = 0;
    return n;
}
bool yb_md_blank(const yb_text *t, size_t line) {
    size_t e = yb_md_line_end(t, line);
    for (size_t i = yb_text_line_start(t, line); i < e; i++) if (!sp((char)yb_text_byte(t, i))) return false;
    return true;
}
const char *yb_md_eol(const yb_text *t, size_t line) {
    size_t e = yb_text_line_end(t, line);
    if (e >= yb_text_len(t) && line) e = yb_text_line_end(t, line - 1);   /* (the last line has none: the one above's) */
    return e && e < yb_text_len(t) && yb_text_byte(t, e - 1) == '\r' ? "\r\n" : "\n";
}
void yb_md_put(yb_buf *b, const char *s, size_t n, const char *eol) {
    for (size_t i = 0; i < n;) {
        const char *nl = memchr(s + i, '\n', n - i);
        size_t k = nl ? (size_t)(nl - s) - i : n - i;
        yb_buf_append(b, s + i, k);
        if (nl) yb_buf_puts(b, eol);
        i += k + (nl != NULL);
    }
}

void yb_md_edit_free(yb_md_edit *e) { free(e->ins); e->ins = NULL; e->n = 0; }
void yb_md_set(yb_md_edit *e, size_t at, size_t del, yb_buf *b, size_t at_ins) {
    size_t n = b ? b->len : 0;
    *e = (yb_md_edit){ .at = at, .del = del, .n = n, .anchor = at + at_ins, .caret = at + at_ins };
    if (n) e->ins = yb_buf_take(b);
    else if (b) yb_buf_free(b);
}
void yb_md_move(yb_md_edit *e, size_t at) { yb_md_set(e, at, 0, NULL, 0); }

/* ---- the block a line is in ---- */

/* the lines in order, their first bytes: a scan of a long text costs no lookup per line */
typedef struct { const yb_text *t; size_t at, len, line; char buf[4096]; size_t base, have; } scan;
static void scan_start(scan *s, const yb_text *t, size_t line) {
    s->t = t; s->line = line; s->at = yb_text_line_start(t, line); s->len = yb_text_len(t); s->base = s->at; s->have = 0;
}
static bool scan_next(scan *s, const char **p, size_t *n) {   /* a line longer than the buffer: its beginning */
    if (s->at > s->len) return false;
    for (int pass = 0;; pass++) {
        size_t off = s->at - s->base;
        const char *nl = off < s->have ? memchr(s->buf + off, '\n', s->have - off) : NULL;
        bool end = s->base + s->have >= s->len;
        if (nl || end || pass) {
            *p = s->buf + off;
            *n = nl ? (size_t)(nl - *p) : s->have - off;
            if (nl) { s->at += *n + 1; }
            else s->at = end ? s->len + 1 : yb_text_line_end(s->t, s->line) + 1;
            if (*n && (*p)[*n - 1] == '\r') --*n;
            s->line++;
            return true;
        }
        s->base = s->at;
        s->have = yb_text_read(s->t, s->at, sizeof s->buf, s->buf);
    }
}

/* a fence's line: its character and how many, *info whether words follow; 0 not one */
static size_t fence_marks(const char *s, size_t n, char *c, bool *info) {
    yb_md_prefix p = yb_md_parse(s, n);
    size_t k = p.rest, k0 = k;
    while (k < n && s[k] == ' ') k++;
    if ((k - k0 > 3 && !p.quote && !p.bul) || k >= n || (s[k] != '`' && s[k] != '~')) return 0;
    size_t m = k;
    while (m < n && s[m] == s[k]) m++;
    if (m - k < 3 || (s[k] == '`' && memchr(s + m, '`', n - m))) return 0;
    *c = s[k];
    *info = !yb_md_space(s + m, n - m);
    return m - k;
}
/* a closing line may be indented by its item: only the marks count */
static bool fence_closes(const char *s, size_t n, char c, size_t len) {
    size_t k = 0;
    while (k < n && (sp(s[k]) || s[k] == '>')) k++;
    size_t m = k;
    while (m < n && s[m] == c) m++;
    return m - k >= len && yb_md_space(s + m, n - m);
}

static bool in_list_above(const yb_text *t, size_t line) {   /* an indented line: under an item, not code */
    char buf[YB_MD_HEAD];
    for (size_t k = 0; line-- && k < YB_MD_LOOKBACK; k++) {
        size_t n = yb_md_head(t, line, buf);
        if (yb_md_space(buf, n)) continue;
        yb_md_prefix p = yb_md_parse(buf, n);
        if (p.bul) return true;
        if (p.rest >= n || !sp(buf[p.rest])) return false;
    }
    return false;
}

void yb_md_block_at(const yb_text *t, size_t from, size_t line, yb_md_block *out) {
    size_t lines = yb_text_lines(t);
    if (line >= lines) line = lines - 1;
    *out = (yb_md_block){ YB_MD_PROSE, line, line, false, false, false };
    if (from > line) from = 0;
    scan s;
    scan_start(&s, t, from);
    const char *p;
    size_t n, len = 0;
    char c = 0;
    while (s.line <= line && scan_next(&s, &p, &n)) {
        size_t here = s.line - 1;
        char k = 0;
        bool info = false;
        if (len) {
            if (fence_closes(p, n, c, len)) {
                if (here == line) { out->kind = YB_MD_FENCED; out->last = line; out->closed = true; return; }
                len = 0;
            } else out->empty &= yb_md_space(p, n);
        } else if ((len = fence_marks(p, n, &k, &info))) { c = k; out->first = here; out->bare = !info; out->empty = true; }
    }
    if (len) {
        out->kind = YB_MD_FENCED;
        out->last = lines - 1;
        while (scan_next(&s, &p, &n)) {
            if (fence_closes(p, n, c, len)) { out->last = s.line - 1; out->closed = true; return; }
            out->empty &= yb_md_space(p, n);
        }
        return;
    }
    *out = (yb_md_block){ YB_MD_PROSE, line, line, false, false, false };
    if (yb_md_table_at(t, from, line, &out->first, &out->last)) { out->kind = YB_MD_TABLE; return; }
    char buf[YB_MD_HEAD];
    n = yb_md_head(t, line, buf);
    if (yb_md_space(buf, n)) return;
    yb_md_prefix q = yb_md_parse(buf, n);
    size_t col = 0;
    for (size_t i = q.quote; i < n && sp(buf[i]); i++) col = buf[i] == '\t' ? (col / 4 + 1) * 4 : col + 1;
    if (col >= 4 && (!line || yb_md_blank(t, line - 1)) && !in_list_above(t, line)) { out->kind = YB_MD_CODE; return; }
    /* HTML: from a line that begins with a tag of its own to the blank line after it */
    for (size_t l = line, k = 0; k < YB_MD_LOOKBACK; l--, k++) {
        n = yb_md_head(t, l, buf);
        if (yb_md_space(buf, n)) break;
        size_t i = 0;
        while (i < n && buf[i] == ' ' && i < 3) i++;
        if (i + 1 < n && buf[i] == '<' && (buf[i + 1] == '!' || buf[i + 1] == '/' || (buf[i + 1] | 32) >= 'a') && (buf[i + 1] | 32) <= 'z') {
            const char *gt = memchr(buf + i, '>', n - i), *colon = memchr(buf + i, ':', n - i), *at = memchr(buf + i, '@', n - i);
            if (gt && ((colon && colon < gt && !memchr(buf + i, ' ', (size_t)(colon - buf) - i)) || (at && at < gt && !memchr(buf + i, ' ', (size_t)(at - buf) - i)))) break;   /* <https://…>, <a@b.c>: words */
            out->kind = YB_MD_HTML;
            return;
        }
        if (l <= from) break;
    }
}

static bool prose_line(const yb_text *t, size_t from, size_t line) {
    yb_md_block b;
    yb_md_block_at(t, from, line, &b);
    return b.kind == YB_MD_PROSE;
}

/* ---- Return ---- */

static void put_next(yb_buf *b, const char *s, const yb_md_prefix *p) {   /* the next item's marker: a number one more, a box not ticked */
    const char *m = s + p->quote + p->ind;
    if (p->bul > 1) {
        unsigned long v = 0;
        for (size_t i = 0; i + 1 < p->bul; i++) v = v * 10 + (unsigned long)(m[i] - '0');
        char num[24];
        if (v < 999999999) v++;
        yb_snprintf(num, sizeof num, "%lu%c", v, m[p->bul - 1]);
        yb_buf_puts(b, num);
    } else yb_buf_append(b, m, p->bul);
    yb_buf_append(b, m + p->bul, p->gap);
    if (p->task) yb_buf_puts(b, "[ ] ");
}

/* s[0, quote) without its innermost level; how many bytes */
static size_t outer_quote(const char *s, size_t quote) {
    size_t e = quote;
    while (e && s[e - 1] != '>') e--;
    if (e) e--;
    while (e && sp(s[e - 1])) e--;
    return e;
}
static size_t trim_end(const char *s, size_t n) { while (n && sp(s[n - 1])) n--; return n; }

/* the numbers of the items after a new one (item, its line as it will be), from line `below` on: appended to b with what is
 * between; returns where in the text the last change ends (from, when none) */
static size_t renumber(const yb_text *t, const char *item, size_t in, size_t below, yb_buf *b, size_t from) {
    yb_md_prefix p = yb_md_parse(item, in);
    if (p.bul < 2) return from;
    unsigned long next = strtoul(item + p.quote + p.ind, NULL, 10);
    size_t lines = yb_text_lines(t), done = from;
    int depth = yb_md_depth(item, p.quote);
    char buf[YB_MD_HEAD];
    for (size_t l = below, k = 0; l < lines && k < RENUMBER_LINES; l++, k++) {
        size_t n = yb_md_head(t, l, buf);
        if (yb_md_space(buf, n)) continue;
        yb_md_prefix q = yb_md_parse(buf, n);
        if (yb_md_depth(buf, q.quote) != depth) break;
        size_t ind = q.ind;
        if (!q.bul) while (q.rest + ind < n && sp(buf[q.rest + ind])) ind++;
        if (ind > p.ind) continue;
        if (q.bul < 2 || ind < p.ind) break;
        const char *m = buf + q.quote + q.ind;
        if (++next > 999999999 || strtoul(m, NULL, 10) == next) break;
        size_t at = yb_text_line_start(t, l) + q.quote + q.ind;
        char *mid = yb_text_dup(t, done, at - done), num[24];
        if (mid) yb_buf_append(b, mid, at - done);
        free(mid);
        yb_snprintf(num, sizeof num, "%lu", next);
        yb_buf_puts(b, num);
        done = at + q.bul - 1;
    }
    return done;
}

static bool mark_only(const char *s, size_t n) {   /* a heading's marks and nothing after them */
    size_t w;
    return yb_md_heading(s, n, &w) && w == n && n && sp(s[n - 1]);
}

/* an opening fence at the caret's end of line, without its closing one: *len marks of c to close it with */
static bool fence_open(const yb_text *t, const char *s, size_t n, size_t line, char *c, size_t *len) {
    bool info;
    if (!(*len = fence_marks(s, n, c, &info))) return false;
    scan sc;
    scan_start(&sc, t, line + 1);
    const char *p;
    size_t k;
    while (sc.line < yb_text_lines(t) && scan_next(&sc, &p, &k)) {   /* the first fence below closes it, or opens another */
        size_t i = 0;
        while (i < k && (sp(p[i]) || p[i] == '>')) i++;
        if (k - i >= 3 && p[i] == *c && p[i + 1] == *c && p[i + 2] == *c) return !fence_closes(p, k, *c, *len);
    }
    return true;
}

static void put_break(yb_buf *b, const char *s, const yb_md_prefix *p, const char *eol) {   /* a line's break, and what the next one begins with to go on */
    yb_buf_puts(b, eol);
    yb_buf_append(b, s, p->quote);
    if (!p->bul) return;
    yb_buf_append(b, s + p->quote, p->ind);
    for (size_t i = p->quote + p->ind; i < p->rest; i++) yb_buf_puts(b, " ");
}

/* an item's empty line: the nearest one above it is under */
static bool parent_item(const yb_text *t, size_t line, int depth, size_t ind, bool same, char *buf, yb_md_prefix *out, size_t *at) {
    for (size_t k = 0; line-- && k < YB_MD_LOOKBACK; k++) {
        size_t n = yb_md_head(t, line, buf);
        *out = yb_md_parse(buf, n);
        if (out->bul && yb_md_depth(buf, out->quote) == depth && (same ? out->ind <= ind : out->ind < ind)) { if (at) *at = line; return true; }
        if (!out->bul && !yb_md_space(buf, n) && out->rest < n && !sp(buf[out->rest]) && line && yb_md_blank(t, line - 1)) return false;   /* a paragraph of its own between */
    }
    return false;
}

static bool quote_gap(const yb_text *t, size_t line, int depth) {   /* the line above: the empty line of the same quote */
    char buf[YB_MD_HEAD];
    if (!line) return false;
    size_t n = yb_md_head(t, line - 1, buf);
    yb_md_prefix q = yb_md_parse(buf, n);
    return !q.bul && yb_md_space(buf + q.rest, n - q.rest) && q.quote && yb_md_depth(buf, q.quote) == depth;
}

bool yb_md_enter(const yb_text *t, size_t from, size_t a, size_t b, int how, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, a), last = yb_text_line_of(t, b), start = yb_text_line_start(t, line), end = yb_md_line_end(t, last), n;
    if (a > end && line == last) a = b = end;   /* (between '\r' and '\n') */
    if (b > end) b = end;
    char *s = yb_md_line(t, line, &n);
    size_t col = a - start;
    if (col > n) col = n;
    yb_md_prefix p = yb_md_parse(s, col);
    const char *eol = yb_md_eol(t, line);
    bool source = how == YB_MD_SOURCE;
    if (source && !p.bul && !p.quote) { free(s); return false; }
    yb_md_block blk;
    yb_md_block_at(t, from, line, &blk);
    yb_buf out = { 0 };
    if (!source && a == b && blk.kind != YB_MD_TABLE && (blk.kind != YB_MD_FENCED || blk.first == line) && yb_md_space(s + col, n - col)) {
        char c = 0;
        size_t len = 0;
        if (fence_open(t, s, col, line, &c, &len)) {   /* its closing line, the caret between */
            put_break(&out, s, &p, eol);
            size_t at = out.len;
            put_break(&out, s, &p, eol);
            while (len--) yb_buf_append(&out, &c, 1);
            yb_md_set(e, a, 0, &out, at);
            free(s);
            return true;
        }
    }
    if (blk.kind != YB_MD_PROSE) { free(s); return false; }
    bool empty = yb_md_space(s + p.rest, col - p.rest);
    for (size_t i = b; i < end && empty; i++) empty = sp((char)yb_text_byte(t, i));
    size_t before = 0, after = 0, tail = end - b;   /* bytes taken before a and after b */
    size_t item = 0;                                /* where in out the new line begins, for the numbers after it */
    bool renum = false;
    int depth = yb_md_depth(s, p.quote);
    if (p.bul && empty) {
        char buf[YB_MD_HEAD];
        yb_md_prefix q;
        before = col;
        after = tail;
        yb_buf_append(&out, s, p.quote);
        if (p.ind) {   /* an empty nested item: one level out, numbered after the one it was under */
            if (parent_item(t, line, depth, p.ind, false, buf, &q, NULL)) { yb_buf_append(&out, buf + q.quote, q.ind); put_next(&out, buf, &q); }
            else put_next(&out, s, &p);
            renum = true;
        } else {   /* the list ends: a paragraph */
            out.len = trim_end(s, p.quote);
            if (source || !line || yb_md_blank(t, line - 1)) out.len = 0;   /* (a blank line is there already; the source: the line is left empty, as it is seen) */
            else yb_buf_puts(&out, eol);
            yb_buf_append(&out, s, p.quote);
        }
    } else if (p.bul) {
        yb_buf_puts(&out, eol);
        item = out.len;
        yb_buf_append(&out, s, p.quote + p.ind);
        put_next(&out, s, &p);
        renum = true;
    } else if (p.quote && empty) {   /* an empty quote: one level out, and the empty line above it goes */
        size_t o = outer_quote(s, p.quote);
        before = col;
        after = tail;
        if (quote_gap(t, line, depth)) before += start - yb_text_line_start(t, line - 1);
        yb_buf_append(&out, s, o);
        yb_buf_puts(&out, eol);
        yb_buf_append(&out, s, o);
        if (o) yb_buf_puts(&out, " ");
    } else if (p.quote) {
        yb_buf_puts(&out, eol);
        if (!source) { yb_buf_append(&out, s, trim_end(s, p.quote)); yb_buf_puts(&out, eol); }
        yb_buf_append(&out, s, p.quote);
    } else if (empty || !col) yb_buf_puts(&out, eol);   /* a blank line; a line's start: the line goes down with the caret */
    else if (mark_only(s, col)) {
        before = col;
        yb_buf_puts(&out, eol);
        yb_buf_append(&out, s, col);
    } else {   /* a paragraph: at its line's end the break there is part of it (the next line begins the new one), but the text's last one stays last */
        yb_buf_puts(&out, eol);
        yb_buf_puts(&out, eol);
        if (b == end && last + 1 < yb_text_lines(t) && yb_text_line_end(t, last) + 1 < yb_text_len(t)) after = yb_text_line_end(t, last) + 1 - b;
    }
    size_t caret = out.len, done = b + after;
    if (renum) {
        char *it = yb_strndup(out.p + item, out.len - item);
        size_t in = out.len - item, keep = out.len;
        size_t to = renumber(t, it, in, last + 1, &out, done);
        if (out.len > keep) done = to;
        free(it);
    }
    yb_md_set(e, a - before, done - (a - before), &out, caret);
    free(s);
    return true;
}

bool yb_md_break(const yb_text *t, size_t from, size_t a, size_t b, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, a), start = yb_text_line_start(t, line), n;
    if (!prose_line(t, from, line)) return false;
    char *s = yb_md_line(t, line, &n);
    size_t col = a - start > n ? n : a - start;
    yb_md_prefix p = yb_md_parse(s, col);
    yb_buf out = { 0 };
    size_t w, had = 0;
    /* two spaces: a break that shows. Not in a heading or on an empty line, where there is none */
    if (!yb_md_heading(s + p.rest, n - p.rest, &w) && !yb_md_space(s + p.rest, col - p.rest)) {
        while (had < col - p.rest && s[col - 1 - had] == ' ') had++;
        yb_buf_puts(&out, "  ");
    }
    put_break(&out, s, &p, yb_md_eol(t, line));
    while (b < yb_text_len(t) && yb_text_byte(t, b) == ' ') b++;   /* (spaces at the next line's start would be its indent) */
    yb_md_set(e, start + col - had, b - (start + col - had), &out, out.len);
    free(s);
    return true;
}

/* ---- Backspace, Delete ---- */

static size_t block_end(const yb_text *t, size_t from, size_t line) {   /* where a caret stands at the end of the block that line ends */
    yb_md_block b;
    yb_md_block_at(t, from, line, &b);
    if (b.kind == YB_MD_FENCED && b.closed && b.last > b.first + 1) return yb_md_line_end(t, b.last - 1);
    if (b.kind == YB_MD_TABLE) { size_t x; if (yb_md_table_cell(t, line, -1, NULL, &x)) return x; }
    return yb_md_line_end(t, line);
}

/* the bytes at a line's start that a view does not show: its marks */
static size_t hidden(const char *s, size_t n) {
    yb_md_prefix p = yb_md_parse(s, n);
    size_t w = 0, k = p.rest;
    if (yb_md_heading(s + p.rest, n - p.rest, &w)) return p.rest + w;
    while (k < n && sp(s[k])) k++;
    return k;
}

static bool fenced_backspace(const yb_text *t, const yb_md_block *b, size_t line, size_t at, yb_md_edit *e) {
    size_t col = at - yb_text_line_start(t, line), a = yb_text_line_start(t, b->first), z = yb_md_line_end(t, b->last);
    bool on_close = b->closed && line == b->last, on_open = line == b->first && b->bare && col > 0, first = line == b->first + 1 && !col;
    if (line == b->first && !col) return false;
    if (!on_close && !on_open && !first) return false;
    if (b->empty) { yb_md_set(e, a, z - a, NULL, 0); return true; }   /* all of it */
    if (on_close) { yb_md_move(e, yb_md_line_end(t, b->last - 1)); return true; }
    if (first) { yb_md_move(e, at); return true; }
    yb_buf out = { 0 };   /* on its opening line: both fences go, what is in it stays */
    size_t i = yb_text_line_start(t, b->first + 1), j = b->closed ? yb_md_line_end(t, b->last - 1) : z;
    char *in = j > i ? yb_text_dup(t, i, j - i) : NULL;
    if (in) yb_buf_append(&out, in, j - i);
    free(in);
    yb_md_set(e, a, z - a, &out, 0);
    return true;
}

bool yb_md_backspace(const yb_text *t, size_t from, size_t at, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, at), start = yb_text_line_start(t, line), col = at - start, n;
    if (!at) return false;
    yb_md_block blk;
    yb_md_block_at(t, from, line, &blk);
    if (blk.kind == YB_MD_FENCED && fenced_backspace(t, &blk, line, at, e)) return true;
    if (blk.kind == YB_MD_TABLE || blk.kind == YB_MD_CODE || (blk.kind == YB_MD_FENCED && line > blk.first)) return false;
    char *s = yb_md_line(t, line, &n);
    if (col > n) col = n;
    bool done = false;
    yb_md_prefix p = yb_md_parse(s, col);
    size_t w = 0;
    int depth = yb_md_depth(s, p.quote);
    yb_buf out = { 0 };
    if (blk.kind == YB_MD_PROSE && mark_only(s + p.rest, col - p.rest)) {
        yb_md_set(e, start + p.rest, col - p.rest, NULL, 0);
        done = true;
    } else if (blk.kind == YB_MD_PROSE && p.rest == col && p.task) {
        size_t box = p.quote + p.ind + p.bul + p.gap;
        yb_md_set(e, start + box, col - box, NULL, 0);
        done = true;
    } else if (blk.kind == YB_MD_PROSE && p.rest == col && p.bul) {   /* an item: a paragraph of the item above; with nothing in it gone */
        char buf[YB_MD_HEAD];
        yb_md_prefix q;
        size_t up;
        bool under = parent_item(t, line, depth, p.ind, true, buf, &q, &up);
        if (under && yb_md_space(s + col, n - col)) {
            size_t to = line - 1;
            while (to > up && yb_md_blank(t, to)) to--;
            to = yb_md_line_end(t, to);
            yb_md_set(e, to, start + n - to, NULL, 0);
        } else {
            yb_buf_append(&out, s, p.quote);
            if (under) {
                if (!yb_md_blank(t, line - 1)) {   /* a blank line, so it is not the words above going on */
                    out.len = trim_end(s, p.quote);
                    yb_buf_puts(&out, yb_md_eol(t, line));
                    yb_buf_append(&out, s, p.quote);
                }
                for (size_t i = 0; i < q.ind + q.bul + q.gap; i++) yb_buf_puts(&out, " ");
            }
            size_t k = out.len;
            yb_md_set(e, start, col, &out, k);
        }
        done = true;
    } else if (blk.kind == YB_MD_PROSE && p.quote && yb_md_space(s + p.rest, col - p.rest)) {
        bool empty = yb_md_space(s + col, n - col);
        if (empty && quote_gap(t, line, depth)) done = yb_md_enter(t, from, at, at, YB_MD_PREVIEW, e);
        else {
            size_t o = outer_quote(s, p.quote);
            char buf[YB_MD_HEAD];
            size_t k = line ? yb_md_head(t, line - 1, buf) : 0;
            yb_md_prefix q = yb_md_parse(buf, k);
            /* the quote goes on above: its own words, or this line would still be in it (a lazy line) */
            if (line && yb_md_depth(buf, q.quote) >= depth && !yb_md_space(buf + q.rest, k - q.rest)) { yb_buf_append(&out, s, o); yb_buf_puts(&out, yb_md_eol(t, line)); }
            yb_buf_append(&out, s, o);
            if (o) yb_buf_puts(&out, " ");
            k = out.len;
            yb_md_set(e, start, col, &out, k);
        }
        done = true;
    } else if (line && yb_md_space(s, col)) {   /* a line's start: joined with what is above */
        bool here = yb_md_space(s, n);
        if (!yb_md_blank(t, line - 1)) {
            if (blk.kind != YB_MD_PROSE || !prose_line(t, from, line - 1)) { if (!here) { yb_md_move(e, block_end(t, from, line - 1)); done = true; } }
            else if (col) { size_t to = yb_md_line_end(t, line - 1); yb_md_set(e, to, at - to, NULL, 0); done = true; }
        } else {
            size_t up = line - 1;
            while (up && yb_md_blank(t, up)) up--;
            size_t to = yb_md_line_end(t, up);
            if (yb_md_blank(t, up)) done = false;                /* nothing above but blank lines: one of them */
            else if (here) {                                     /* an empty line: it goes, the caret to the block above */
                size_t z = yb_text_line_end(t, line), a = yb_text_line_end(t, line - 1);
                yb_md_set(e, a, z - a, NULL, 0);
                e->anchor = e->caret = prose_line(t, from, up) ? to : block_end(t, from, up);
                done = true;
            } else if (blk.kind == YB_MD_PROSE && prose_line(t, from, up)) { yb_md_set(e, to, at - to, NULL, 0); done = true; }
            else { yb_md_move(e, block_end(t, from, up)); done = true; }
        }
    }
    (void)w;
    free(s);
    return done;
}

bool yb_md_delete(const yb_text *t, size_t from, size_t at, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, at), lines = yb_text_lines(t);
    if (at < yb_md_line_end(t, line)) return false;
    yb_md_block blk;
    yb_md_block_at(t, from, line, &blk);
    if (blk.kind == YB_MD_FENCED) {   /* the fences stay lines of their own */
        if (line == blk.first || (blk.closed && line + 1 == blk.last)) { yb_md_move(e, at); return true; }
        if (!(blk.closed && line == blk.last)) return false;
    }
    if (line + 1 >= lines || blk.kind == YB_MD_CODE || blk.kind == YB_MD_HTML) return false;
    if (yb_md_blank(t, line)) return false;
    size_t next = line + 1;
    if (blk.kind == YB_MD_TABLE && next <= blk.last) { yb_md_move(e, at); return true; }
    while (next < lines && yb_md_blank(t, next)) next++;
    if (next == lines) return false;
    size_t n;
    char *s = yb_md_line(t, next, &n);
    size_t to = yb_text_line_start(t, next), h = hidden(s, n);
    free(s);
    if (blk.kind != YB_MD_PROSE || !prose_line(t, from, next)) { yb_md_move(e, to); return true; }
    if (next == line + 1 && !h) return false;
    yb_md_set(e, at, to + h - at, NULL, 0);
    return true;
}

/* ---- Tab ---- */

bool yb_md_shift(const yb_text *t, size_t from, size_t anchor, size_t caret, bool out, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, caret), start = yb_text_line_start(t, line), n;
    if (yb_text_line_of(t, anchor) != line || !prose_line(t, from, line)) return false;
    char *s = yb_md_line(t, line, &n);
    yb_md_prefix p = yb_md_parse(s, n);
    if (!p.bul) { free(s); return false; }
    int depth = yb_md_depth(s, p.quote);
    /* where it goes: under the item above it, or after the item it is under; and its number there */
    char buf[YB_MD_HEAD], ind[YB_MD_HEAD];
    size_t ni = p.ind < sizeof ind ? p.ind : sizeof ind - 1, up = line;
    memcpy(ind, s + p.quote, ni);
    unsigned long num = 0;
    yb_md_prefix q;
    bool moved = false;
    if (parent_item(t, line, depth, p.ind, !out, buf, &q, &up)) {
        const char *m = buf + q.quote + q.ind;
        if (out) {
            ni = q.ind;
            memcpy(ind, buf + q.quote, ni);
            num = q.bul > 1 ? strtoul(m, NULL, 10) + 1 : 1;
            moved = true;
        } else if (q.ind == p.ind) {
            size_t w = q.bul + q.gap;
            memcpy(ind, buf + q.quote, q.ind);
            if (q.ind + w < sizeof ind) { memset(ind + q.ind, ' ', w); ni = q.ind + w; }
            num = 1;
            char b2[YB_MD_HEAD];
            yb_md_prefix r;
            size_t at;
            if (parent_item(t, line, depth, ni, true, b2, &r, &at) && at > up && r.ind == ni && r.bul > 1) num = strtoul(b2 + r.quote + r.ind, NULL, 10) + 1;
            moved = true;
        }
    } else if (out && p.ind) { ni = 0; moved = true; num = p.bul > 1 ? strtoul(s + p.quote + p.ind, NULL, 10) : 0; }
    if (!moved) { yb_md_move(e, caret); e->anchor = anchor; free(s); return true; }   /* nothing to go under, or out already */
    char number[24] = "";
    if (p.bul > 1) yb_snprintf(number, sizeof number, "%lu", num > 999999999 ? 999999999 : num ? num : 1);
    size_t digits = p.bul > 1 ? p.bul - 1 : 0, nn = strlen(number);
    yb_buf o = { 0 };
    yb_buf_append(&o, ind, ni);
    yb_buf_append(&o, number, nn);
    size_t rest = p.quote + p.ind + digits, delta_from = ni + nn;
    yb_buf_append(&o, s + rest, n - rest);
    /* what is under it goes along */
    size_t end = start + n, blanks = 0, lines = yb_text_lines(t), k = 0;
    for (size_t l = line + 1; l < lines && k < RENUMBER_LINES; l++, k++) {
        size_t cn;
        if (yb_md_blank(t, l)) { blanks++; continue; }
        char *c = yb_md_line(t, l, &cn);
        yb_md_prefix r = yb_md_parse(c, cn);
        size_t ci = r.ind;
        if (!r.bul) while (r.rest + ci < cn && sp(c[r.rest + ci])) ci++;
        bool under = yb_md_depth(c, r.quote) == depth && ci > p.ind;
        if (under) {
            size_t at = yb_text_line_start(t, l) + r.quote;
            char *mid = yb_text_dup(t, end, at - end);   /* the breaks, blank lines and the quote's marks as they are */
            if (mid) yb_buf_append(&o, mid, at - end);
            free(mid);
            size_t skip = 0;
            if (ni >= p.ind) for (size_t i = p.ind; i < ni; i++) yb_buf_puts(&o, " ");
            else skip = p.ind - ni < ci ? p.ind - ni : ci;
            yb_buf_append(&o, c + r.quote + skip, cn - r.quote - skip);
            end = yb_text_line_start(t, l) + cn;
        }
        free(c);
        if (!under) break;
        blanks = 0;
    }
    (void)blanks;
    size_t base = start + p.quote;
    yb_md_set(e, base, end - base, &o, 0);
    size_t *sel[2] = { &e->anchor, &e->caret }, was[2] = { anchor, caret };
    for (int i = 0; i < 2; i++) *sel[i] = was[i] < start + rest ? base + ni : was[i] - (start + rest) + base + delta_from;
    free(s);
    return true;
}

/* ---- typed ---- */

static size_t has(const char *s, size_t n, const char *w) { size_t k = strlen(w); return n >= k && !memcmp(s, w, k) ? k : 0; }

static bool shorthand(const char *s, size_t col, size_t n, size_t *take, size_t *after, char *put, size_t cap) {
    yb_md_prefix p = yb_md_parse(s, col);
    if (p.task) return false;
    size_t i = p.rest;
    while (!p.bul && i < col && sp(s[i])) i++;
    const char *b = s + i;
    size_t k = col - i;
    char bullet[4] = "";
    size_t glued = 0;
    if (!p.bul) {
        yb_snprintf(bullet, sizeof bullet, "- ");
        if (k > 1 && strchr("-*+", b[0])) { bullet[0] = b[0]; glued = 1; }
    }
    const char *x = b + glued;
    size_t xn = k - glued, close = 0;
    if (has(s + col, n - col, "]")) close = 1;
    else if (has(s + col, n - col, "\xE3\x80\x91")) close = 3;   /* 】 */
    int box = 0;   /* 1 a box, 2 a ticked one */
    #define IS(w) (xn == sizeof(w) - 1 && !memcmp(x, w, xn))
    if (IS("[]") || IS("\xE3\x80\x90\xE3\x80\x91") || IS("\xE3\x80\x90 \xE3\x80\x91") || (IS("[ ]") && !p.bul)) { box = 1; close = 0; }   /* 【】 【 】 */
    else if (IS("[x]") || IS("[X]")) { box = p.bul ? 0 : 2; close = 0; }
    else if (close && (IS("[") || IS("\xE3\x80\x90"))) box = 1;
    else if (close && (IS("[x") || IS("[X"))) box = 2;
    #undef IS
    if (box) {
        const char *z = s + col + close;
        size_t zn = n - col - close;
        if (zn && (z[0] == '(' || z[0] == '[' || z[0] == ':')) return false;   /* a link, a definition */
        *take = k;
        *after = close;
        yb_snprintf(put, cap, "%s%s", bullet, box == 2 ? "[x] " : "[ ] ");
        return true;
    }
    if (p.bul) return false;
    *take = k;
    *after = 0;
    size_t q = 0, j = 0;
    while (j < k && has(b + j, k - j, "\xE3\x80\x8B")) { j += 3; q++; }   /* 》 */
    if (q && j == k && q < 16) {
        for (size_t v = 0; v < q; v++) yb_snprintf(put + v, cap - v, ">");
        yb_snprintf(put + q, cap - q, " ");
        return true;
    }
    size_t d = 0;
    while (d < k && b[d] >= '0' && b[d] <= '9') d++;
    char delim = has(b + d, k - d, "\xE3\x80\x82") || has(b + d, k - d, "\xEF\xBC\x8E") ? '.' : has(b + d, k - d, "\xEF\xBC\x89") ? ')' : 0;   /* 。 ． ） */
    if (!d || d > 9 || !delim || k != d + 3) return false;
    yb_snprintf(put, cap, "%.*s%c ", (int)d, b, delim);
    return true;
}

bool yb_md_typed(const yb_text *t, size_t from, size_t at, char c, yb_md_edit *e) {
    if (c != ' ' && c != '`' && c != '~') return false;
    size_t line = yb_text_line_of(t, at), start = yb_text_line_start(t, line), n;
    char *s = yb_md_line(t, line, &n);
    size_t col = at - start > n ? n : at - start;
    bool done = false;
    yb_buf out = { 0 };
    if (c == ' ') {
        size_t take, after;
        char put[32];
        if (col < 64 && shorthand(s, col, n, &take, &after, put, sizeof put) && prose_line(t, from, line)) {
            yb_buf_puts(&out, put);
            size_t k = out.len;
            yb_md_set(e, at - take, take + after, &out, k);
            done = true;
        }
    } else if (col >= 2 && s[col - 1] == c && s[col - 2] == c && (col == 2 || s[col - 3] != c) && yb_md_space(s + col, n - col)) {
        size_t len;   /* the third one: the closing line now, or all that follows would be code until it is typed */
        char k;
        char *typed = yb_malloc(col + 1);
        memcpy(typed, s, col);
        typed[col] = c;
        if (prose_line(t, from, line) && fence_open(t, typed, col + 1, line, &k, &len)) {
            yb_md_prefix p = yb_md_parse(s, col);
            yb_buf_append(&out, &c, 1);
            put_break(&out, s, &p, yb_md_eol(t, line));
            for (int i = 0; i < 3; i++) yb_buf_append(&out, &c, 1);
            yb_md_set(e, at, 0, &out, 1);
            done = true;
        }
        free(typed);
    }
    free(s);
    return done;
}

bool yb_md_leave(const yb_text *t, size_t from, size_t at, yb_md_edit *e) {
    yb_md_block b;
    yb_md_block_at(t, from, yb_text_line_of(t, at), &b);
    if (b.kind != YB_MD_FENCED || !b.closed) return false;
    const char *eol = yb_md_eol(t, b.first);
    yb_buf out = { 0 };
    yb_buf_puts(&out, eol);
    yb_buf_puts(&out, eol);
    size_t k = out.len;
    yb_md_set(e, yb_md_line_end(t, b.last), 0, &out, k);
    return true;
}

bool yb_md_append(const yb_text *t, size_t from, yb_md_edit *e) {
    size_t line = yb_text_lines(t) - 1, up = line, len = yb_text_len(t);
    if (!len) return false;
    while (up && yb_md_blank(t, up)) up--;
    if (line > up + 1) return false;   /* a blank line and an empty one are there */
    yb_md_block b;
    yb_md_block_at(t, from <= up ? from : 0, up, &b);
    if (b.kind == YB_MD_PROSE || (b.kind == YB_MD_FENCED && !b.closed)) return false;
    yb_buf out = { 0 };
    for (size_t k = line; k < up + 2; k++) yb_buf_puts(&out, yb_md_eol(t, up));
    size_t k = out.len;
    if (line > up) yb_buf_puts(&out, yb_md_eol(t, up));   /* the text ended with a line break: it does again */
    yb_md_set(e, len, 0, &out, k);
    return true;
}
