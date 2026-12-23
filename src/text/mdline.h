/* How a line of Markdown begins, and lines read out of a text: what mdedit.c, mdformat.c and mdcells.c share. Not for
 * programs (theirs is mdedit.h). */
#ifndef YB_MDLINE_H
#define YB_MDLINE_H

#include "text/mdedit.h"
#include "base/util.h"

#define YB_MD_LOOKBACK 200      /* lines looked at above for a list's other items; further up there are none */
#define YB_MD_HEAD 512          /* bytes of a line read to tell what it is; the rest is words */

/* a line's block marks: s[0, quote) the ">"s with their spaces, s[quote, quote + ind) an item's indent, then its marker (bul
 * bytes, 0: no item) and the spaces after it, a task's box; the words from s[rest] (without an item: from the quote on) */
typedef struct { size_t quote, ind, bul, gap, rest; bool task, checked; } yb_md_prefix;
yb_md_prefix yb_md_parse(const char *s, size_t n);
int yb_md_depth(const char *s, size_t quote);                 /* how many ">" */
int yb_md_heading(const char *s, size_t n, size_t *words);    /* s (after the marks above) an ATX heading: its level and where its words are; else 0 and 0 */

bool yb_md_space(const char *s, size_t n);                    /* nothing but spaces, tabs, a '\r' */

/* the text's lines. end: before its line break (and a '\r') */
size_t yb_md_line_end(const yb_text *t, size_t line);
char *yb_md_line(const yb_text *t, size_t line, size_t *n);   /* whole, malloc'd */
size_t yb_md_head(const yb_text *t, size_t line, char *buf);  /* its first YB_MD_HEAD - 1 bytes; how many */
bool yb_md_blank(const yb_text *t, size_t line);
const char *yb_md_eol(const yb_text *t, size_t line);         /* the break new lines get there: the text's own */
void yb_md_put(yb_buf *b, const char *s, size_t n, const char *eol);   /* s with its "\n" as eol */

/* text[at, at + del) becomes b's bytes (taken), the caret at_ins bytes into them */
void yb_md_set(yb_md_edit *e, size_t at, size_t del, yb_buf *b, size_t at_ins);
void yb_md_move(yb_md_edit *e, size_t at);

#endif
