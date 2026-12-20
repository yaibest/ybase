/* A text and its file changing on disk (an agent writing it): the change as one undoable step on the open text, the
 * selection kept; with unsaved edits, a three-way merge of what does not touch them (docsync.c, from ycode's editor). */
#ifndef YB_DOCSYNC_H
#define YB_DOCSYNC_H

#include "text/text.h"
#include <stdbool.h>
#include <stddef.h>

/* The edits that turn t into new_text as one undoable step from `origin`; the
 * selection moves with them; the lines that changed come back. False when
 * nothing changed. */
bool yb_sync_apply(yb_text *t, yb_history *h, const char *new_text, size_t n, long long origin, double now, size_t *anchor, size_t *caret,
                   size_t *first_line, size_t *last_line);
/* With unsaved edits: what changed from base to theirs, applied onto t when it
 * overlaps none of t's own changes from base. 1 merged, 0 nothing new, -1 a
 * conflict (t is left as it was). */
int yb_sync_merge(yb_text *t, yb_history *h, const char *base, size_t nb, const char *theirs, size_t nt, long long origin, double now,
                  size_t *anchor, size_t *caret);

#endif
