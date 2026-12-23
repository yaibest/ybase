/* Writing Markdown: what a key does to the text, worked out from the lines around the caret (mdedit.c), and the commands
 * that mark words and lines (mdformat.c). Pure: they read a yb_text and answer one change, which the editor makes as one
 * step of its undo. The source editor and an editable preview ask the same functions, so both behave alike.
 *
 * Offsets are bytes. Every function returns false when the key is an ordinary one there (the editor's own handling). A
 * change of nothing (del 0, n 0) only moves the caret. Texts with CRLF get CRLF. */
#ifndef YB_MDEDIT_H
#define YB_MDEDIT_H

#include "text/text.h"
#include "base/util.h"

typedef struct {
    size_t at, del;           /* text[at, at + del) */
    char *ins; size_t n;      /* becomes these bytes (malloc'd, NULL none) */
    size_t anchor, caret;     /* the selection after it, in the new text */
} yb_md_edit;
void yb_md_edit_free(yb_md_edit *e);

/* ---- the block a line is in ----
 * from: a line known to be outside of fenced code, at or above `line` (0 always is); the lines from it on are read. */
enum { YB_MD_PROSE, YB_MD_FENCED, YB_MD_TABLE, YB_MD_CODE, YB_MD_HTML };   /* paragraphs, headings, lists, quotes, blank lines; ``` ~~~; a table; indented code; HTML */
typedef struct {
    int kind;
    size_t first, last;       /* FENCED, TABLE: its lines (a fence's own included) */
    bool closed;              /* FENCED: it has its closing line (last) */
    bool bare, empty;         /* no language; nothing but blank lines in it */
} yb_md_block;
void yb_md_block_at(const yb_text *t, size_t from, size_t line, yb_md_block *out);

/* ---- keys ---- */
enum { YB_MD_PREVIEW, YB_MD_SOURCE };
/* Return over the selection [a, b). In the preview: a paragraph after a blank line, a list's next item (those after it
 * numbered again), a quote's next paragraph, an empty item or quote left; after an opening fence its closing one. In the
 * source: only lists and quotes (a quote goes on on the next line); false for the rest, and inside code */
bool yb_md_enter(const yb_text *t, size_t from, size_t a, size_t b, int how, yb_md_edit *e);
/* Shift+Return: a line's break in the same paragraph, item or quote */
bool yb_md_break(const yb_text *t, size_t from, size_t a, size_t b, yb_md_edit *e);
/* Backspace, Delete with no selection, for a view that hides the marks: the mark before the caret goes (a box, a list's, a
 * quote's, a heading's), else a block's start joins the block above; the next one joins at a block's end. Code keeps its fences */
bool yb_md_backspace(const yb_text *t, size_t from, size_t at, yb_md_edit *e);
bool yb_md_delete(const yb_text *t, size_t from, size_t at, yb_md_edit *e);
/* Tab, Shift+Tab in an item: it and what is under it one level in or out. The selection within one line */
bool yb_md_shift(const yb_text *t, size_t from, size_t anchor, size_t caret, bool out, yb_md_edit *e);
/* c typed: a space after "[]", or after a full-width mark at a line's start, makes the item; the third ` or ~ its closing line too */
bool yb_md_typed(const yb_text *t, size_t from, size_t at, char c, yb_md_edit *e);
/* out of a closed fence: a paragraph after it. And one at the text's end when its last block is no paragraph (Down past it) */
bool yb_md_leave(const yb_text *t, size_t from, size_t at, yb_md_edit *e);
bool yb_md_append(const yb_text *t, size_t from, yb_md_edit *e);

/* ---- commands (mdformat.c) ---- */
/* mark: "**", "*", "`", "~~" or "==": put around the selection or taken off; without one a pair with the caret in it, or
 * out of it. false: across paragraphs, or in code */
bool yb_md_toggle(const yb_text *t, size_t from, size_t anchor, size_t caret, const char *mark, yb_md_edit *e);
bool yb_md_marked(const yb_text *t, size_t a, size_t b, const char *mark);   /* toggling would take it off */
/* [selection](url): the caret goes where words are missing. url NULL: none yet */
bool yb_md_link(const yb_text *t, size_t from, size_t a, size_t b, const char *url, bool image, yb_md_edit *e);
/* the selection's lines made headings, quotes, items; all of them so already: back to plain */
enum { YB_MD_PLAIN = 0, /* 1..6 a heading's level */ YB_MD_QUOTE = 7, YB_MD_BULLET, YB_MD_ORDERED, YB_MD_TASK };
bool yb_md_lines(const yb_text *t, size_t from, size_t anchor, size_t caret, int kind, yb_md_edit *e);
/* the tasks of the selection's lines ticked, all of them ticked already: unticked. false: no task there */
bool yb_md_tick(const yb_text *t, size_t from, size_t anchor, size_t caret, yb_md_edit *e);
/* a block of its own put in at the caret's line (in its place when it is blank, below it otherwise), blank lines around it.
 * '\1' in block: where the caret goes (its end without one) */
bool yb_md_block_in(const yb_text *t, size_t from, size_t at, const char *block, yb_md_edit *e);
/* the fenced code `at` is in: the first word after its opening marks, its language, into out ("" none; cut to cap). false: in
 * none. And that word made lang (letters, digits, marks, no spaces or `; "" takes it off, and what else was there keeps a
 * "text" before it). The caret stays by its words; one on the opening line goes into the code */
bool yb_md_language(const yb_text *t, size_t from, size_t at, char *out, size_t cap);
bool yb_md_set_language(const yb_text *t, size_t from, size_t at, const char *lang, yb_md_edit *e);
/* Markdown (n bytes) as plain words: the marks gone, a link's words, a picture's alt text; code as it is. malloc'd */
char *yb_md_plain(const char *s, size_t n);

#endif
