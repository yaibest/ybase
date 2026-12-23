/* Translated from Winc (https://github.com/DEEIX-AI/Winc), crates/winc-preview/src/markdown/cells.rs, Apache-2.0. */
#include "text/mdcells.h"
#include "text/mdline.h"
#include <stdlib.h>
#include <string.h>

static bool sp(char c) { return c == ' ' || c == '\t' || c == '\r'; }

int yb_md_cells(const char *s, size_t n, yb_md_cell *out, int cap) {
    size_t lead = 0, trail = n;
    while (lead < n && sp(s[lead])) lead++;
    while (trail > lead && sp(s[trail - 1])) trail--;
    if (lead == trail) return 0;
    int k = 0;
    size_t at = s[lead] == '|' ? lead + 1 : lead;   /* (a row may begin and end without its bars) */
    bool esc = false;
    for (size_t i = at; i <= trail; i++) {
        bool bar = i < trail && s[i] == '|' && !esc;
        esc = i < trail && s[i] == '\\' && !esc;
        if (!bar && i < trail) continue;
        if (i == trail && at == trail && k) break;   /* the last bar was the row's end */
        if (k == cap) return cap + 1;
        yb_md_cell *c = &out[k++];
        *c = (yb_md_cell){ at, i, at, i };
        while (c->a < c->b && sp(s[c->a])) c->a++;
        while (c->b > c->a && sp(s[c->b - 1])) c->b--;
        if (c->a == c->b) c->a = c->b = at < i ? at + 1 : at;
        at = i + 1;
    }
    return k;
}

/* where a table's row begins in its line: after a quote's marks, an item's */
static size_t row_at(const char *s, size_t n) {
    yb_md_prefix p = yb_md_parse(s, n);
    size_t k = p.rest;
    while (k < n && sp(s[k])) k++;
    return k;
}

static bool dashes(const char *s, size_t n, int *cols) {
    yb_md_cell c[YB_MD_COLS];
    int k = yb_md_cells(s, n, c, YB_MD_COLS);
    if (k < 1 || k > YB_MD_COLS || !memchr(s, '|', n)) return false;
    for (int i = 0; i < k; i++) {
        size_t a = c[i].a, b = c[i].b;
        if (a < b && s[a] == ':') a++;
        if (b > a && s[b - 1] == ':') b--;
        if (a >= b) return false;
        while (a < b && s[a] == '-') a++;
        if (a < b) return false;
    }
    *cols = k;
    return true;
}

static int count_cells(const yb_text *t, size_t line) {
    size_t n;
    char *s = yb_md_line(t, line, &n);
    yb_md_cell c[YB_MD_COLS];
    size_t k = row_at(s, n);
    int got = yb_md_cells(s + k, n - k, c, YB_MD_COLS);
    free(s);
    return got;
}

static bool is_dashes(const yb_text *t, size_t line, int *cols) {
    char buf[YB_MD_HEAD * 4];
    size_t a = yb_text_line_start(t, line), n = yb_md_line_end(t, line) - a;
    if (n >= sizeof buf) return false;
    n = yb_text_read(t, a, n, buf);
    size_t k = row_at(buf, n);
    return dashes(buf + k, n - k, cols);
}

static bool row_ends(const char *s, size_t n) {   /* a line that begins another block: no row */
    size_t k = 0;
    while (k < n && k < 4 && s[k] == ' ') k++;
    if (k == n) return true;
    if (n - k >= 3 && (!memcmp(s + k, "```", 3) || !memcmp(s + k, "~~~", 3))) return true;
    yb_md_prefix p = yb_md_parse(s, n);
    return yb_md_heading(s + p.rest, n - p.rest, NULL) || p.bul;
}

bool yb_md_table_at(const yb_text *t, size_t from, size_t line, size_t *first, size_t *last) {
    size_t lines = yb_text_lines(t);
    if (line >= lines || yb_md_blank(t, line)) return false;
    int cols;
    char buf[YB_MD_HEAD];
    if (line + 1 < lines && is_dashes(t, line + 1, &cols) && count_cells(t, line) == cols) *first = line;   /* its head */
    else {
        size_t d = line, k = 0;
        for (;; d--, k++) {   /* the dashes at or above it */
            if (d <= from || k > YB_MD_TABLE_LINES) return false;
            size_t n = yb_md_head(t, d, buf);
            if (yb_md_space(buf, n)) return false;
            if (is_dashes(t, d, &cols)) break;
            if (row_ends(buf, n) || !memchr(buf, '|', n)) return false;
        }
        if (yb_md_blank(t, d - 1) || count_cells(t, d - 1) != cols) return false;
        *first = d - 1;
    }
    size_t l = *first + 2, depth = 0;
    yb_md_prefix p = yb_md_parse(buf, yb_md_head(t, *first, buf));
    depth = (size_t)yb_md_depth(buf, p.quote);
    for (; l < lines; l++) {
        size_t n = yb_md_head(t, l, buf);
        p = yb_md_parse(buf, n);
        if (yb_md_space(buf + p.rest, n - p.rest) || (size_t)yb_md_depth(buf, p.quote) != depth || row_ends(buf + p.quote, n - p.quote) || !memchr(buf, '|', n)) break;
        if (l - *first > YB_MD_TABLE_LINES) return false;
    }
    *last = l - 1;
    return line <= *last;
}

/* a line of a table taken apart; its cells' places in the text */
typedef struct { char *s; size_t n, start; yb_md_cell c[YB_MD_COLS]; int k; } row;
static bool row_get(const yb_text *t, size_t line, row *r) {
    r->s = yb_md_line(t, line, &r->n);
    r->start = yb_text_line_start(t, line);
    size_t o = row_at(r->s, r->n);
    r->k = yb_md_cells(r->s + o, r->n - o, r->c, YB_MD_COLS);
    if (r->k < 1 || r->k > YB_MD_COLS) { free(r->s); return false; }
    for (int i = 0; i < r->k; i++) { r->c[i].start += o; r->c[i].end += o; r->c[i].a += o; r->c[i].b += o; }
    return true;
}

bool yb_md_table_cell(const yb_text *t, size_t line, int col, size_t *a, size_t *b) {
    row r;
    if (!row_get(t, line, &r)) return false;
    int i = col < 0 ? r.k - 1 : col;
    bool ok = i < r.k;
    if (ok) { if (a) *a = r.start + r.c[i].a; if (b) *b = r.start + r.c[i].b; }
    free(r.s);
    return ok;
}

static int col_of(const row *r, size_t caret) {
    size_t at = caret > r->start ? caret - r->start : 0;
    for (int i = 0; i < r->k; i++) if (at <= r->c[i].end) return i;
    return r->k - 1;
}

/* a row with nothing in it, its marks before it as the line it is put by */
static void empty_row(yb_buf *b, const char *s, size_t n, int cols) {
    yb_md_prefix p = yb_md_parse(s, n);
    size_t k = row_at(s, n);
    yb_buf_append(b, s, p.quote);
    for (size_t i = p.quote; i < k; i++) yb_buf_puts(b, " ");
    yb_buf_puts(b, "|");
    for (int i = 0; i < cols; i++) yb_buf_puts(b, "  |");
}

static bool to_cell(const yb_text *t, size_t line, int col, yb_md_edit *e) {
    row r;
    if (!row_get(t, line, &r)) return false;
    if (col < 0 || col >= r.k) col = r.k - 1;
    yb_md_move(e, r.start + r.c[col].b);
    e->anchor = r.start + r.c[col].a;
    free(r.s);
    return true;
}

bool yb_md_step(const yb_text *t, size_t from, size_t caret, int step, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, caret), first, last;
    if (!yb_md_table_at(t, from, line, &first, &last) || line == first + 1) return false;
    row r;
    if (!row_get(t, line, &r)) return false;
    int col = col_of(&r, caret), cols = r.k;
    size_t down = line == first ? first + 2 : line + 1;
    bool ok = true;
    if (step == YB_MD_NEXT && col + 1 < cols) ok = to_cell(t, line, col + 1, e);
    else if (step == YB_MD_PREV) {
        if (col > 0) ok = to_cell(t, line, col - 1, e);
        else if (line > first) ok = to_cell(t, line == first + 2 ? first : line - 1, -1, e);
        else ok = to_cell(t, line, 0, e);
    } else {
        if (step == YB_MD_NEXT) col = 0;
        if (down <= last) ok = to_cell(t, down, col, e);
        else {   /* past the last row: a new one */
            size_t at = yb_md_line_end(t, last);
            yb_buf b = { 0 };
            yb_buf_puts(&b, yb_md_eol(t, last));
            empty_row(&b, r.s, r.n, cols);
            size_t k = b.len - (size_t)(cols - (col < cols ? col : cols - 1)) * 3 + 1;
            yb_md_set(e, at, 0, &b, k);
        }
    }
    free(r.s);
    return ok;
}

/* one line of the table with a column put in or taken out, or its dashes aligned, into b */
static void change_line(yb_buf *b, const row *r, int col, int change, bool dash) {
    const char *s = r->s, *fill = dash ? "---" : "  ";
    size_t n = r->n;
    if (change == YB_MD_COL_LEFT || change == YB_MD_COL_RIGHT) {
        int at = col + (change == YB_MD_COL_RIGHT);
        const yb_md_cell *lastc = &r->c[r->k - 1];
        bool bar = lastc->end < n && s[lastc->end] == '|';
        size_t k = at < r->k ? r->c[at].start : bar ? lastc->end + 1 : lastc->end;
        yb_buf_append(b, s, k);
        if (at == 0 && !(k && s[k - 1] == '|')) yb_buf_puts(b, "|");   /* (without its first bar it would join the one after) */
        if (at >= r->k && !bar) { yb_buf_puts(b, "|"); yb_buf_puts(b, fill); }
        else { yb_buf_puts(b, fill); yb_buf_puts(b, "|"); }
        yb_buf_append(b, s + k, n - k);
    } else if (change == YB_MD_DEL_COL && col < r->k) {
        size_t a = r->c[col].start, z = r->c[col].end;
        if (z < n && s[z] == '|') z++;
        else if (a) a--;
        yb_buf_append(b, s, a);
        yb_buf_append(b, s + z, n - z);
    } else if (dash && change >= YB_MD_ALIGN_NONE && col < r->k) {
        const yb_md_cell *c = &r->c[col];
        int d = 0;
        for (size_t i = c->a; i < c->b; i++) d += s[i] == '-';
        yb_buf_append(b, s, c->a);
        if (change == YB_MD_ALIGN_LEFT || change == YB_MD_ALIGN_CENTER) yb_buf_puts(b, ":");
        for (int i = 0; i < (d < 3 ? 3 : d); i++) yb_buf_puts(b, "-");
        if (change == YB_MD_ALIGN_RIGHT || change == YB_MD_ALIGN_CENTER) yb_buf_puts(b, ":");
        yb_buf_append(b, s + c->b, n - c->b);
    } else yb_buf_append(b, s, n);
}

bool yb_md_table_change(const yb_text *t, size_t from, size_t caret, int change, yb_md_edit *e) {
    size_t line = yb_text_line_of(t, caret), first, last;
    if (!yb_md_table_at(t, from, line, &first, &last)) return false;
    const char *eol = yb_md_eol(t, first);
    if (change == YB_MD_DEL_TABLE) {
        size_t a = yb_text_line_start(t, first), z = yb_text_line_end(t, last);
        yb_md_set(e, a, (z < yb_text_len(t) ? z + 1 : z) - a, NULL, 0);
        return true;
    }
    if (line == first + 1) return false;
    row r;
    if (!row_get(t, line, &r)) return false;
    int col = col_of(&r, caret), cols = count_cells(t, first + 1);
    yb_buf b = { 0 };
    bool ok = true;
    if (change == YB_MD_ROW_ABOVE || change == YB_MD_ROW_BELOW) {
        if (change == YB_MD_ROW_ABOVE && line == first) ok = false;
        else {
            size_t by = change == YB_MD_ROW_ABOVE ? line - 1 : line == first ? first + 1 : line, at = yb_md_line_end(t, by);
            if (r.k > cols) cols = r.k;
            yb_buf_puts(&b, eol);
            empty_row(&b, r.s, r.n, cols);
            size_t k = b.len - (size_t)(cols - (col < cols ? col : cols - 1)) * 3 + 1;
            yb_md_set(e, at, 0, &b, k);
        }
    } else if (change == YB_MD_DEL_ROW) {
        if (line == first) ok = false;
        else {   /* with the break before it: the last line may have none */
            size_t a = yb_md_line_end(t, line - 1), z = yb_md_line_end(t, line);
            size_t to = line < last ? line + 1 : line == first + 2 ? first : line - 1;
            yb_md_edit c = { 0 };
            ok = to_cell(t, to, col, &c);
            yb_md_set(e, a, z - a, NULL, 0);
            size_t gone = z - a;
            e->anchor = e->caret = c.anchor > a ? c.anchor - gone : c.anchor;
        }
    } else if (change == YB_MD_DEL_COL && r.k <= 1) ok = false;
    else {
        size_t a = yb_text_line_start(t, first), z = yb_md_line_end(t, last), new_line = 0;
        size_t la = first, lz = last;
        if (change >= YB_MD_ALIGN_NONE) { la = lz = first + 1; a = yb_text_line_start(t, la); z = yb_md_line_end(t, lz); }
        size_t end = a;
        for (size_t l = la; l <= lz; l++) {
            size_t ls = yb_text_line_start(t, l);
            char *mid = ls > end ? yb_text_dup(t, end, ls - end) : NULL;   /* its break as it was */
            if (mid) yb_buf_append(&b, mid, ls - end);
            free(mid);
            if (l == line) new_line = b.len;
            row q;
            if (row_get(t, l, &q)) { change_line(&b, &q, col, change, l == first + 1); end = ls + q.n; free(q.s); }
            else { size_t n; char *s = yb_md_line(t, l, &n); yb_buf_append(&b, s, n); end = ls + n; free(s); }
        }
        size_t was = b.len, at = 0;
        if (change < YB_MD_ALIGN_NONE) {   /* the caret: the new cell, or the one now in its place */
            const char *s = b.p + new_line, *nl = memchr(s, '\n', b.len - new_line);
            size_t n = nl ? (size_t)(nl - s) : b.len - new_line, o = row_at(s, n);
            yb_md_cell c[YB_MD_COLS];
            int k = yb_md_cells(s + o, n - o, c, YB_MD_COLS), want = change == YB_MD_COL_RIGHT ? col + 1 : col;
            if (k > YB_MD_COLS) k = YB_MD_COLS;
            at = new_line + (k > 0 ? o + c[want < k ? want : k - 1].a : 0);
        }
        yb_md_set(e, a, z - a, &b, at);
        if (change >= YB_MD_ALIGN_NONE) e->anchor = e->caret = caret >= z ? caret + was - (z - a) : caret;
    }
    if (!ok) yb_buf_free(&b);
    free(r.s);
    return ok;
}

char *yb_md_cell_text(const char *s, size_t n, size_t *out_n) {
    yb_buf b = { 0 };
    bool esc = false;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\r') continue;
        if (s[i] == '\n') yb_buf_puts(&b, " ");
        else if (s[i] == '|' && !esc) yb_buf_puts(&b, "\\|");
        else yb_buf_append(&b, s + i, 1);
        esc = s[i] == '\\' && !esc;
    }
    *out_n = b.len;
    return yb_buf_take(&b);
}

char *yb_md_from_tsv(const char *s, size_t n) {
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) n--;
    int cols = 0, rows = 0;
    for (size_t i = 0; i < n; rows++) {   /* as many cells in each row, its head all filled */
        const char *nl = memchr(s + i, '\n', n - i);
        size_t e = nl ? (size_t)(nl - s) : n, a = i;
        int k = 0;
        for (size_t j = i; j <= e; j++) {
            if (j < e && s[j] != '\t') continue;
            if (!rows && yb_md_space(s + a, j - a)) return NULL;
            a = j + 1;
            k++;
        }
        if (!rows) cols = k;
        if (k != cols || cols < 2 || cols > YB_MD_COLS) return NULL;
        i = e + 1;
    }
    if (rows < 2) return NULL;
    yb_buf b = { 0 };
    int r = 0;
    for (size_t i = 0; i < n; r++) {
        const char *nl = memchr(s + i, '\n', n - i);
        size_t e = nl ? (size_t)(nl - s) : n, a = i;
        yb_buf_puts(&b, "|");
        for (size_t j = i; j <= e; j++) {
            if (j < e && s[j] != '\t') continue;
            size_t x = a, y = j, cn;
            while (x < y && sp(s[x])) x++;
            while (y > x && sp(s[y - 1])) y--;
            char *c = yb_md_cell_text(s + x, y - x, &cn);
            yb_buf_puts(&b, " ");
            if (cn) yb_buf_append(&b, c, cn);
            yb_buf_puts(&b, " |");
            free(c);
            a = j + 1;
        }
        yb_buf_puts(&b, "\n");
        if (!r) {
            yb_buf_puts(&b, "|");
            for (int k = 0; k < cols; k++) yb_buf_puts(&b, " --- |");
            yb_buf_puts(&b, "\n");
        }
        i = e + 1;
    }
    return yb_buf_take(&b);
}
