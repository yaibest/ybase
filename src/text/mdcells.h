/* A Markdown table edited cell by cell (mdcells.c): the steps of Tab and Return, rows and columns put in and taken out,
 * a column's alignment. Only the bytes that change are touched: the other cells keep the spaces they were written with, so
 * a diff shows the lines that were edited. Pure, as text/mdedit.h, whose changes these are. */
#ifndef YB_MDCELLS_H
#define YB_MDCELLS_H

#include "text/mdedit.h"

#define YB_MD_COLS 128         /* a table with more columns is text: no steps in it */
#define YB_MD_TABLE_LINES 4000 /* and one with more lines */

/* the table a line is in: its lines (its head, the dashes, its rows). from: as yb_md_block_at's; the line is in no fence */
bool yb_md_table_at(const yb_text *t, size_t from, size_t line, size_t *first, size_t *last);
/* a row's cell's words, without the spaces around (an empty one: where they go). col -1: the last. false: no such cell */
bool yb_md_table_cell(const yb_text *t, size_t line, int col, size_t *a, size_t *b);
/* the cells of a line: s[start, end) between two bars, s[a, b) its words. Returns how many (cap at most) */
typedef struct { size_t start, end, a, b; } yb_md_cell;
int yb_md_cells(const char *s, size_t n, yb_md_cell *out, int cap);

/* the caret in a table: to another cell, its words selected; past the last row a new one. false: in no table, or on its dashes */
enum { YB_MD_NEXT, YB_MD_PREV, YB_MD_DOWN };
bool yb_md_step(const yb_text *t, size_t from, size_t caret, int step, yb_md_edit *e);
enum { YB_MD_ROW_ABOVE, YB_MD_ROW_BELOW, YB_MD_COL_LEFT, YB_MD_COL_RIGHT, YB_MD_DEL_ROW, YB_MD_DEL_COL, YB_MD_DEL_TABLE,
       YB_MD_ALIGN_NONE, YB_MD_ALIGN_LEFT, YB_MD_ALIGN_CENTER, YB_MD_ALIGN_RIGHT };
bool yb_md_table_change(const yb_text *t, size_t from, size_t caret, int change, yb_md_edit *e);
/* words typed or pasted into a cell: a "|" that would end it as "\|", a line's break as a space. malloc'd */
char *yb_md_cell_text(const char *s, size_t n, size_t *out_n);
/* rows of cells with tabs between (a spreadsheet's) as a table; NULL: they are none (one row or column, uneven rows) */
char *yb_md_from_tsv(const char *s, size_t n);

#endif
