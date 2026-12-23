/* HTML from the clipboard as Markdown: what its elements mean, no style sheet (a bold or an italic style of a <b> or a
 * <span> is read). Outside input: tags not closed, attributes without quotes, broken entities and bytes are all taken. */
#ifndef YB_MDHTML_H
#define YB_MDHTML_H

#include <stdbool.h>
#include <stddef.h>

#define YB_MDHTML_MAX (512u << 10)   /* more HTML is not read: NULL (the caller pastes the words) */

/* The Markdown (malloc'd, NUL ended, *out_n bytes), ending with a line break. *rich: it has more than words (a heading, a list, a
 * link, bold...). Scripts and styles are left out, a link or a picture whose address is not whole keeps its words. NULL:
 * over YB_MDHTML_MAX, or nothing in it */
char *yb_md_from_html(const char *html, size_t n, bool *rich, size_t *out_n);

#endif
