/* Translated from Winc (https://github.com/DEEIX-AI/Winc), crates/winc-preview/src/markdown/format.rs, paragraph.rs and
 * crates/winc-app/src/app/preview/markdown/writing.rs, Apache-2.0. */
/* The commands of writing Markdown (mdedit.h): marks around words, lines made headings and items, blocks put in; and
 * Markdown as plain words. */
#include "text/mdline.h"
#include "text/mdcells.h"
#include <stdlib.h>
#include <string.h>

#define SELECT_BYTES (1u << 20)   /* a longer selection is not marked or changed by line */

static bool sp(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static bool ws(char c) { return sp(c) || c == '\n'; }

/* ---- marks around words ---- */

/* the lines [a, b) is in, as one run of words: false when they are more than one paragraph's (a mark does not go across) */
static char *words_of(const yb_text *t, size_t a, size_t b, size_t *start, size_t *n) {
    size_t l0 = yb_text_line_of(t, a), l1 = yb_text_line_of(t, b);
    if (b - a > SELECT_BYTES) return NULL;
    char buf[YB_MD_HEAD];
    for (size_t l = l0; l <= l1 && l1 > l0; l++) {
        size_t k = yb_md_head(t, l, buf);
        yb_md_prefix p = yb_md_parse(buf, k);
        if (yb_md_space(buf + p.rest, k - p.rest) || (l > l0 && (p.bul || p.quote)) || yb_md_heading(buf + p.rest, k - p.rest, NULL)) return NULL;
    }
    *start = yb_text_line_start(t, l0);
    *n = yb_md_line_end(t, l1) - *start;
    return yb_text_dup(t, *start, *n);
}

static size_t run_at(const char *s, size_t n, char c) { size_t k = 0; while (k < n && s[k] == c) k++; return k; }
static size_t run_before(const char *s, size_t n, char c) { size_t k = 0; while (k < n && s[n - 1 - k] == c) k++; return k; }
/* so many of a mark's character in a row hold it: "*" italic, "**" bold, "***" both */
static bool holds(size_t run, size_t mark) { return mark == 1 ? run % 2 == 1 : run >= mark; }

/* s[a, b) becomes *out, then s[*x, *y) is selected (in the new words). -1 taken off, 1 put on, 0 only the caret moves */
static int toggle(const char *s, size_t n, size_t a, size_t b, const char *mark, size_t *from, size_t *to, yb_buf *out, size_t *x, size_t *y) {
    char c = mark[0];
    size_t m = strlen(mark);
    bool before = holds(run_before(s, a, c), m), after = holds(run_at(s + b, n - b, c), m);
    if (a == b) {
        if (before && after) { *from = a - m; *to = b + m; *x = *y = a - m; return -1; }
        *from = *to = a;
        *x = *y = a + m;
        if (after) return 0;
        yb_buf_puts(out, mark);
        yb_buf_puts(out, mark);
        return 1;
    }
    size_t in = b - a;
    if (before && after) {
        *from = a - m; *to = b + m;
        yb_buf_append(out, s + a, in);
        *x = a - m; *y = b - m;
        return -1;
    }
    if (in >= 2 * m && holds(run_at(s + a, in, c), m) && holds(run_before(s + a, in, c), m)) {
        *from = a; *to = b;
        yb_buf_append(out, s + a + m, in - 2 * m);
        *x = a; *y = a + in - 2 * m;
        return -1;
    }
    size_t p = a, q = b;   /* the spaces at its ends stay outside: "** b **" is no bold */
    while (p < q && ws(s[p])) p++;
    while (q > p && ws(s[q - 1])) q--;
    if (p == q) { p = a; q = b; }
    *from = a; *to = b;
    yb_buf_append(out, s + a, p - a);
    yb_buf_puts(out, mark);
    yb_buf_append(out, s + p, q - p);
    yb_buf_puts(out, mark);
    yb_buf_append(out, s + q, b - q);
    *x = p + m; *y = q + m;
    return 1;
}

static bool code_there(const yb_text *t, size_t from, size_t at) {
    yb_md_block b;
    yb_md_block_at(t, from, yb_text_line_of(t, at), &b);
    return b.kind != YB_MD_PROSE && b.kind != YB_MD_TABLE;
}

bool yb_md_toggle(const yb_text *t, size_t from, size_t anchor, size_t caret, const char *mark, yb_md_edit *e) {
    size_t a = anchor < caret ? anchor : caret, b = anchor < caret ? caret : anchor, start, n;
    if (!mark[0] || code_there(t, from, a)) return false;
    char *s = words_of(t, a, b, &start, &n);
    if (!s) return false;
    yb_buf out = { 0 };
    size_t f, z, x, y;
    if (a - start > n) a = start + n;
    if (b - start > n) b = start + n;
    toggle(s, n, a - start, b - start, mark, &f, &z, &out, &x, &y);
    yb_md_set(e, start + f, z - f, &out, 0);
    e->anchor = start + (anchor <= caret ? x : y);
    e->caret = start + (anchor <= caret ? y : x);
    free(s);
    return true;
}

bool yb_md_marked(const yb_text *t, size_t a, size_t b, const char *mark) {
    size_t start, n, f, z, x, y;
    char *s = a < b && mark[0] ? words_of(t, a, b, &start, &n) : NULL;
    if (!s) return false;
    yb_buf out = { 0 };
    int r = b - start <= n ? toggle(s, n, a - start, b - start, mark, &f, &z, &out, &x, &y) : 1;
    yb_buf_free(&out);
    free(s);
    return r < 0;
}

bool yb_md_link(const yb_text *t, size_t from, size_t a, size_t b, const char *url, bool image, yb_md_edit *e) {
    size_t start, n;
    if (code_there(t, from, a)) return false;
    char *s = words_of(t, a, b, &start, &n);
    if (!s) return false;
    yb_buf o = { 0 };
    if (image) yb_buf_puts(&o, "!");
    yb_buf_puts(&o, "[");
    size_t in = o.len;
    if (a - start < n) yb_buf_append(&o, s + (a - start), (b - start > n ? n : b - start) - (a - start));
    bool words = o.len > in;
    yb_buf_puts(&o, "](");
    size_t u = o.len;
    if (url && *url) {
        bool wrap = strpbrk(url, "() ") != NULL;
        if (wrap) yb_buf_puts(&o, "<");
        yb_buf_puts(&o, url);
        if (wrap) yb_buf_puts(&o, ">");
    }
    bool have = o.len > u;
    yb_buf_puts(&o, ")");
    size_t k = have ? o.len : words ? u : in;
    yb_md_set(e, a, b - a, &o, k);
    free(s);
    return true;
}

/* ---- whole lines ---- */

static bool is_kind(const char *s, size_t n, int kind) {
    yb_md_prefix p = yb_md_parse(s, n);
    if (kind == YB_MD_QUOTE) return p.quote > 0;
    if (kind == YB_MD_TASK) return p.task;
    if (kind == YB_MD_BULLET) return p.bul == 1;
    if (kind == YB_MD_ORDERED) return p.bul > 1;
    return yb_md_heading(s + p.rest, n - p.rest, NULL) == kind;
}

/* a line made `kind`, or plain again (off), into b; *was, *now: where its words begin before and after */
static void change_line(yb_buf *b, const char *s, size_t n, int kind, bool off, int number, size_t *was, size_t *now) {
    yb_md_prefix p = yb_md_parse(s, n);
    size_t body = p.rest, at = b->len;
    while (body < n && sp(s[body])) body++;
    *was = body;
    if (kind <= 6) {
        size_t w;
        if (yb_md_heading(s + body, n - body, &w)) *was = body + w;
        yb_buf_append(b, s, body);
        if (!off) for (int i = 0; i < kind; i++) yb_buf_puts(b, "#");
        if (!off && kind) yb_buf_puts(b, " ");
    } else if (kind == YB_MD_QUOTE) {
        size_t skip = 0;
        if (off) {   /* its outermost level */
            while (s[skip] != '>') skip++;
            skip++;
            if (skip < n && sp(s[skip])) skip++;
        } else yb_buf_puts(b, "> ");
        yb_buf_append(b, s + skip, body - skip);
    } else {
        size_t lead = p.bul ? p.quote + p.ind : body;
        yb_buf_append(b, s, lead);
        if (kind == YB_MD_TASK) {
            if (p.bul) yb_buf_append(b, s + lead, p.bul + p.gap); else yb_buf_puts(b, "- ");
            if (!off) yb_buf_puts(b, p.checked ? "[x] " : "[ ] ");
        } else if (!off) {
            char num[16];
            yb_snprintf(num, sizeof num, "%d. ", number);
            yb_buf_puts(b, kind == YB_MD_ORDERED ? num : "- ");
            if (p.task) yb_buf_puts(b, p.checked ? "[x] " : "[ ] ");
        }
    }
    *now = b->len - at;
    yb_buf_append(b, s + *was, n - *was);
}

bool yb_md_lines(const yb_text *t, size_t from, size_t anchor, size_t caret, int kind, yb_md_edit *e) {
    size_t a = anchor < caret ? anchor : caret, b = anchor < caret ? caret : anchor;
    size_t l0 = yb_text_line_of(t, a), l1 = yb_text_line_of(t, b);
    if (l1 > l0 && b == yb_text_line_start(t, l1)) l1--;   /* (selected to a line's start: not that one) */
    if (b - a > SELECT_BYTES) return false;
    bool all = true, any = false;
    for (size_t l = l0; l <= l1; l++) {
        yb_md_block k;
        if (l1 - l0 < 64 || l == l0) { yb_md_block_at(t, from, l, &k); if (k.kind != YB_MD_PROSE) return false; }
        size_t n;
        char *s = yb_md_line(t, l, &n);
        if (!yb_md_space(s, n)) { any = true; all &= is_kind(s, n, kind); }
        free(s);
    }
    bool off = kind && any && all;
    yb_buf o = { 0 };
    size_t start = yb_text_line_start(t, l0), end = start, sel[2] = { anchor, caret };
    int number = 0;
    for (size_t l = l0; l <= l1; l++) {
        size_t n, was, now, ls = yb_text_line_start(t, l);
        char *s = yb_md_line(t, l, &n), *mid = ls > end ? yb_text_dup(t, end, ls - end) : NULL;
        if (mid) yb_buf_append(&o, mid, ls - end);
        free(mid);
        size_t at = o.len;
        if (any && yb_md_space(s, n)) { yb_buf_append(&o, s, n); was = now = n; }   /* blank lines among others stay */
        else change_line(&o, s, n, kind, off, ++number, &was, &now);
        for (int i = 0; i < 2; i++) {
            size_t v = i ? caret : anchor;
            if (v < ls || v > ls + n) continue;
            sel[i] = start + at + (v - ls < was ? now : v - ls - was + now);
        }
        end = ls + n;
        free(s);
    }
    size_t z = b > end ? start + o.len + (b - end) : 0;
    yb_md_set(e, start, end - start, &o, 0);
    if (z) sel[anchor < caret ? 1 : 0] = z;
    e->anchor = sel[0];
    e->caret = sel[1];
    return true;
}

bool yb_md_tick(const yb_text *t, size_t from, size_t anchor, size_t caret, yb_md_edit *e) {
    size_t a = anchor < caret ? anchor : caret, b = anchor < caret ? caret : anchor;
    size_t l0 = yb_text_line_of(t, a), l1 = yb_text_line_of(t, b);
    if (b - a > SELECT_BYTES || code_there(t, from, a)) return false;
    bool open = false;
    size_t first = 0, last = 0;
    int k = 0;
    char buf[YB_MD_HEAD];
    for (int pass = 0; pass < 2; pass++) {
        char *s = pass ? yb_text_dup(t, first, last - first) : NULL;
        for (size_t l = l0; l <= l1; l++) {
            size_t n = yb_md_head(t, l, buf);
            yb_md_prefix p = yb_md_parse(buf, n);
            if (!p.task) continue;
            size_t at = yb_text_line_start(t, l) + p.quote + p.ind + p.bul + p.gap + 1;
            if (!pass) { if (!k++) first = at; last = at + 1; open |= !p.checked; }
            else if (s && p.checked != open) s[at - first] = open ? 'x' : ' ';
        }
        if (!k) return false;
        if (!pass) continue;
        yb_buf o = { 0 };
        if (s) yb_buf_append(&o, s, last - first);
        free(s);
        yb_md_set(e, first, last - first, &o, 0);
        e->anchor = anchor;
        e->caret = caret;
    }
    return true;
}

/* the opening line of the fence `at` is in, into buf: its marks begin at *mark, the language is buf[*a, *b); false: in none */
static bool fence_info(const yb_text *t, size_t from, size_t at, yb_md_block *f, char *buf, size_t *mark, size_t *a, size_t *b, size_t *end) {
    yb_md_block_at(t, from, yb_text_line_of(t, at), f);
    if (f->kind != YB_MD_FENCED) return false;
    size_t n = yb_md_head(t, f->first, buf);
    while (n && (buf[n - 1] == '\r' || buf[n - 1] == ' ' || buf[n - 1] == '\t')) n--;
    yb_md_prefix p = yb_md_parse(buf, n);
    size_t i = p.rest;
    while (i < n && (buf[i] == ' ' || buf[i] == '\t')) i++;
    *mark = i;
    if (i >= n || (buf[i] != '`' && buf[i] != '~')) return false;
    while (i < n && buf[i] == buf[*mark]) i++;
    while (i < n && (buf[i] == ' ' || buf[i] == '\t')) i++;
    *a = i;
    while (i < n && buf[i] != ' ' && buf[i] != '\t') i++;
    *b = i;
    *end = n;
    return true;
}

bool yb_md_language(const yb_text *t, size_t from, size_t at, char *out, size_t cap) {
    yb_md_block f;
    char buf[YB_MD_HEAD];
    size_t mark, a, b, end;
    if (!fence_info(t, from, at, &f, buf, &mark, &a, &b, &end)) return false;
    yb_snprintf(out, cap, "%.*s", (int)(b - a), buf + a);
    return true;
}

bool yb_md_set_language(const yb_text *t, size_t from, size_t at, const char *lang, yb_md_edit *e) {
    yb_md_block f;
    char buf[YB_MD_HEAD];
    size_t mark, a, b, end, n = strlen(lang);
    for (size_t i = 0; i < n; i++) if ((unsigned char)lang[i] <= ' ' || lang[i] == '`' || lang[i] == 0x7F) return false;
    if (n >= YB_MD_HEAD / 4 || !fence_info(t, from, at, &f, buf, &mark, &a, &b, &end)) return false;
    if (n && lang[0] == buf[mark]) return false;   /* (it would be one more mark of the fence) */
    if (!n && end > b) { lang = "text"; n = 4; }
    size_t s = yb_text_line_start(t, f.first), to = s + b, caret = at;
    if (!n) { a = mark; while (buf[a] == buf[mark] && a < b) a++; }   /* and the spaces before it */
    if (yb_text_line_of(t, at) == f.first) {
        size_t last = f.closed ? f.last : f.last + 1;
        caret = yb_md_line_end(t, f.first);
        if (f.first + 1 < last) {   /* past what the code's lines have before them: a quote's marks, an item's indent */
            char l[YB_MD_HEAD];
            size_t k = 0, ln = yb_md_head(t, f.first + 1, l);
            while (k < mark && k < ln && (l[k] == ' ' || l[k] == '\t' || l[k] == '>')) k++;
            caret = yb_text_line_start(t, f.first + 1) + k;
        }
    }
    if (caret < to) caret = to;
    yb_buf o = { 0 };
    if (n) yb_buf_append(&o, lang, n);
    yb_md_set(e, s + a, b - a, &o, 0);
    e->anchor = e->caret = caret - (b - a) + n;
    return true;
}

bool yb_md_block_in(const yb_text *t, size_t from, size_t at, const char *block, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, at), lines = yb_text_lines(t);
    yb_md_block b;
    yb_md_block_at(t, from, line, &b);
    const char *eol = yb_md_eol(t, line);
    yb_buf o = { 0 };
    size_t a, z;
    if (yb_md_blank(t, line)) {   /* in its place */
        a = yb_text_line_start(t, line);
        z = yb_md_line_end(t, line);
        if (line && !yb_md_blank(t, line - 1)) yb_buf_puts(&o, eol);
    } else {
        size_t l = b.kind == YB_MD_PROSE ? line : b.last;   /* after the paragraph, the whole table or code */
        if (b.kind == YB_MD_PROSE) {
            char buf[YB_MD_HEAD];
            while (l + 1 < lines && !yb_md_blank(t, l + 1)) {
                size_t n = yb_md_head(t, l + 1, buf);
                yb_md_prefix p = yb_md_parse(buf, n);
                yb_md_block k;
                yb_md_block_at(t, from, l + 1, &k);
                if (p.bul || yb_md_heading(buf + p.rest, n - p.rest, NULL) || k.kind != YB_MD_PROSE) break;
                l++;
            }
        }
        line = l;
        a = z = yb_md_line_end(t, l);
        yb_buf_puts(&o, eol);
        yb_buf_puts(&o, eol);
    }
    const char *c = strchr(block, '\1');
    size_t bn = strlen(block), cn = c ? (size_t)(c - block) : bn;
    yb_md_put(&o, block, cn, eol);
    size_t caret = o.len;
    if (c) yb_md_put(&o, c + 1, bn - cn - 1, eol);
    if (line + 1 < lines && !yb_md_blank(t, line + 1)) yb_buf_puts(&o, eol);
    else if (line && line + 1 == lines && a == yb_text_len(t) && a == yb_text_line_start(t, line)) yb_buf_puts(&o, eol);   /* on the empty line after the text's last break: it ends with one again */
    yb_md_set(e, a, z - a, &o, caret);
    return true;
}

/* ---- plain words ---- */

static bool punct(char c) { return (c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') || (c >= '{' && c <= '~'); }
static bool word(char c) { return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || (unsigned char)c >= 0x80; }

#define LOOK 4096   /* how far on a line a mark's other end is looked for; past it the mark is a character */
static size_t look(size_t n, size_t i) { return n - i > LOOK ? i + LOOK : n; }

/* the "]" of the "[" before i, brackets in it counted; n when there is none on the line */
static size_t bracket_end(const char *s, size_t n, size_t i) {
    int d = 0;
    for (size_t z = look(n, i); i < z; i++) {
        if (s[i] == '\\') i++;
        else if (s[i] == '[') d++;
        else if (s[i] == ']' && !d--) return i;
    }
    return n;
}

static void plain_words(yb_buf *b, const char *s, size_t n, int depth) {
    static const char *const MARKS[] = { "***", "**", "~~", "==", "*", "___", "__", "_" };
    struct { char c; size_t n; } open[16];   /* deeper ones: their marks stay */
    int nopen = 0;
    for (size_t i = 0; i < n;) {
        char c = s[i];
        if (c == '\\' && i + 1 < n && punct(s[i + 1])) { yb_buf_append(b, s + i + 1, 1); i += 2; continue; }
        if (c == '`') {   /* code: as it is, to as many again */
            size_t k = run_at(s + i, n - i, '`'), j = i + k, far = look(n, j);
            while (j < far) {
                size_t m = run_at(s + j, n - j, '`');
                if (m == k) break;
                j += m ? m : 1;
            }
            if (j < far) {
                size_t a = i + k, z = j;
                if (z - a > 2 && s[a] == ' ' && s[z - 1] == ' ') { a++; z--; }
                yb_buf_append(b, s + a, z - a);
                i = j + k;
            } else { yb_buf_append(b, s + i, k); i += k; }
            continue;
        }
        if (c == '[' || (c == '!' && i + 1 < n && s[i + 1] == '[')) {   /* a link's words, a picture's alt text */
            size_t a = i + 1 + (c == '!'), e = bracket_end(s, n, a), z = n;
            if (e < n && e + 1 < n && s[e + 1] == '(') {
                int d = 0;
                for (size_t j = e + 1; j < look(n, e) && z == n; j++) {
                    if (s[j] == '\\') j++;
                    else if (s[j] == '(') d++;
                    else if (s[j] == ')' && !--d) z = j + 1;
                }
            } else if (e < n && e + 1 < n && s[e + 1] == '[') { size_t j = bracket_end(s, n, e + 2); if (j < n) z = j + 1; }
            if (z < n || (e < n && z == n && s[n - 1] == ')' && s[e + 1] == '(')) {
                if (depth < 4) plain_words(b, s + a, e - a, depth + 1); else yb_buf_append(b, s + a, e - a);
                i = z;
                continue;
            }
        }
        if (c == '<') {   /* <https://…>: the address; a tag: nothing */
            const char *gt = memchr(s + i, '>', look(n, i) - i);
            size_t z = gt ? (size_t)(gt - s) : n;
            if (gt && i + 1 < z && !ws(s[i + 1])) {
                bool link = memchr(s + i, ':', z - i) || memchr(s + i, '@', z - i);
                if (link && !memchr(s + i, ' ', z - i)) { yb_buf_append(b, s + i + 1, z - i - 1); i = z + 1; continue; }
                if (s[i + 1] == '/' || word(s[i + 1])) { i = z + 1; continue; }
            }
        }
        const char *m = NULL;
        for (size_t k = 0; k < sizeof MARKS / sizeof MARKS[0] && !m; k++) if (n - i >= strlen(MARKS[k]) && !memcmp(s + i, MARKS[k], strlen(MARKS[k]))) m = MARKS[k];
        if (m) {
            size_t k = strlen(m);
            char before = i ? s[i - 1] : ' ', after = i + k < n ? s[i + k] : ' ';
            bool closes = nopen && open[nopen - 1].c == c && open[nopen - 1].n == k && !ws(before) && (c != '_' || !word(after));
            bool opens = !ws(after) && (c != '_' || !word(before));
            if (closes) { nopen--; i += k; continue; }
            if (opens && nopen < 16) {   /* only when it closes later: "2 * 3 *x" keeps its star */
                size_t j = i + k;
                bool found = false;
                while (j + k <= look(n, i) && !found) {
                    if (s[j] == '\\') { j += 2; continue; }
                    if (!memcmp(s + j, m, k) && !ws(s[j - 1])) found = true;
                    j++;
                }
                if (found) { open[nopen].c = c; open[nopen++].n = k; i += k; continue; }
            }
            yb_buf_append(b, s + i, k);
            i += k;
            continue;
        }
        yb_buf_append(b, s + i, 1);
        i++;
    }
}

char *yb_md_plain(const char *s, size_t n) {
    yb_buf b = { 0 };
    char fence = 0;
    size_t marks = 0;
    for (size_t at = 0; at < n;) {
        const char *nl = memchr(s + at, '\n', n - at), *l = s + at;
        size_t ln = nl ? (size_t)(nl - l) : n - at, k = ln;
        at += ln + (nl != NULL);
        if (k && l[k - 1] == '\r') k--;
        yb_md_prefix p = yb_md_parse(l, k);
        size_t w = p.rest, m = 0;
        while (w < k && sp(l[w])) w++;
        if (w < k && (l[w] == '`' || l[w] == '~')) m = run_at(l + w, k - w, l[w]);
        if (fence) {
            if (m >= marks && l[w] == fence && yb_md_space(l + w + m, k - w - m)) { fence = 0; continue; }   /* a fence's lines are not words */
            yb_buf_append(&b, l, k);
        } else if (m >= 3 && !(l[w] == '`' && memchr(l + w + m, '`', k - w - m))) { fence = l[w]; marks = m; continue; }
        else {
            size_t h = 0;
            yb_md_cell c[YB_MD_COLS];
            int cells = w < k && l[w] == '|' ? yb_md_cells(l + w, k - w, c, YB_MD_COLS) : 0;
            if (p.bul) {   /* an item keeps its mark */
                yb_buf_append(&b, l + p.quote, p.ind);
                if (p.bul == 1) yb_buf_puts(&b, "- "); else { yb_buf_append(&b, l + p.quote + p.ind, p.bul); yb_buf_puts(&b, " "); }
            }
            if (yb_md_heading(l + p.rest, k - p.rest, &h)) {
                size_t z = k;
                while (z > p.rest + h && sp(l[z - 1])) z--;
                size_t x = z;
                while (x > p.rest + h && l[x - 1] == '#') x--;
                if (x < z && (x == p.rest + h || sp(l[x - 1]))) z = x;
                while (z > p.rest + h && sp(l[z - 1])) z--;
                plain_words(&b, l + p.rest + h, z - p.rest - h, 0);
            } else if (cells > 0 && cells <= YB_MD_COLS) {   /* a table's row: tabs between its cells; its dashes nothing */
                bool dash = true;
                for (int i = 0; i < cells; i++) for (size_t j = c[i].a; j < c[i].b; j++) dash &= l[w + j] == '-' || l[w + j] == ':';
                if (dash && k - w > 2 && memchr(l + w, '-', k - w)) continue;
                for (int i = 0; i < cells; i++) {
                    if (i) yb_buf_puts(&b, "\t");
                    plain_words(&b, l + w + c[i].a, c[i].b - c[i].a, 0);
                }
            } else {
                size_t z = k;
                if (z > w && l[z - 1] == '\\' && nl) z--;   /* a break's mark */
                else while (z > w && l[z - 1] == ' ') z--;
                plain_words(&b, l + p.rest, z > p.rest ? z - p.rest : 0, 0);
            }
        }
        if (nl) yb_buf_puts(&b, "\n");
    }
    return yb_buf_take(&b);
}
