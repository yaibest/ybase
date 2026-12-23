/* Writing Markdown (text/mdedit.h, mdcells.h): any text, a caret anywhere, every key and command. A change stays inside the
 * text, cuts no character where the text and the caret were whole, leaves its selection inside; the same keys again and again stop. */
#include "text/mdcells.h"
#include "base/util.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static bool inside(const yb_text *t, size_t at) { return at < yb_text_len(t) && (yb_text_byte(t, at) & 0xC0) == 0x80; }   /* within a character */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4 || size > 1 << 14) return 0;
    const char *s = (const char *)data + 4;
    size_t len = size - 4;
    bool valid = yb_utf8_valid(s, len);
    yb_text *t = yb_text_new(s, len, false);
    size_t caret = len ? (data[1] | (size_t)data[2] << 8) % (len + 1) : 0, anchor = data[3] & 1 && len ? (caret + data[3]) % (len + 1) : caret;
    while (valid && inside(t, caret)) caret--;
    while (valid && inside(t, anchor)) anchor--;
    static const char *const MARK[] = { "**", "*", "`", "~~", "==" };
    static const char TYPED[] = " `~x";
    for (int k = 0; k < 6; k++) {
        int op = (data[0] + k * 7) % 48;
        size_t a = anchor < caret ? anchor : caret, b = anchor < caret ? caret : anchor;
        yb_md_edit e = { 0 };
        bool ok = false;
        if (op < 2) ok = yb_md_enter(t, 0, a, b, op, &e);
        else if (op == 2) ok = yb_md_break(t, 0, a, b, &e);
        else if (op == 3) ok = yb_md_backspace(t, 0, caret, &e);
        else if (op == 4) ok = yb_md_delete(t, 0, caret, &e);
        else if (op < 7) ok = yb_md_shift(t, 0, anchor, caret, op == 5, &e);
        else if (op < 11) ok = yb_md_typed(t, 0, caret, TYPED[op - 7], &e);
        else if (op == 11) ok = yb_md_leave(t, 0, caret, &e);
        else if (op == 12) ok = yb_md_append(t, 0, &e);
        else if (op < 18) { yb_md_marked(t, a, b, MARK[op - 13]); ok = yb_md_toggle(t, 0, anchor, caret, MARK[op - 13], &e); }
        else if (op == 18) ok = yb_md_link(t, 0, a, b, data[3] & 2 ? "http://a b" : NULL, data[3] & 4, &e);
        else if (op < 30) ok = yb_md_lines(t, 0, anchor, caret, op - 19, &e);
        else if (op == 30) ok = yb_md_tick(t, 0, anchor, caret, &e);
        else if (op == 31) ok = yb_md_block_in(t, 0, caret, "```\1\n```", &e);
        else if (op < 35) ok = yb_md_step(t, 0, caret, op - 32, &e);
        else if (op < 46) ok = yb_md_table_change(t, 0, caret, op - 35, &e);
        else { static const char *const L[] = { "", "c++" }; char w[16]; ok = yb_md_language(t, 0, caret, w, sizeof w) && yb_md_set_language(t, 0, caret, L[op & 1], &e); }
        if (!ok) continue;
        size_t n = yb_text_len(t);
        if (e.at > n || e.del > n - e.at || (e.n && !e.ins)) abort();
        if (valid && (inside(t, e.at) || inside(t, e.at + e.del))) abort();
        yb_text_replace(t, e.at, e.del, e.ins, e.n);
        n = yb_text_len(t);
        if (e.anchor > n || e.caret > n) abort();
        if (valid && (inside(t, e.anchor) || inside(t, e.caret))) abort();
        anchor = e.anchor;
        caret = e.caret;
        yb_md_edit_free(&e);
        if (n > 1 << 18) break;
    }
    yb_text_free(t);
    free(yb_md_plain(s, len));
    size_t n;
    free(yb_md_cell_text(s, len, &n));
    free(yb_md_from_tsv(s, len));
    return 0;
}
