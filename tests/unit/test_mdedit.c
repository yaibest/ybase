/* Writing Markdown (text/mdedit.h, mdcells.h): a key or a command at a caret, and the text and the caret after it. "‸" is
 * the caret, "«" the selection's other end. Many cases are Winc's (https://github.com/DEEIX-AI/Winc,
 * crates/winc-preview/src/markdown/{enter,format,paragraph,cells}/tests.rs, Apache-2.0). */
#include "unit.h"
#include "text/mdcells.h"
#include <string.h>

enum { ENTER, SOURCE, BREAK, BACK, DEL, TAB, UNTAB, TYPED, LEAVE, APPEND, MARK, LINK, LINES, TICK, BLOCK, STEP, TABLE, LANG };
typedef struct { int line, op; const char *text, *want; int k; const char *s; } md_case;   /* want NULL: an ordinary key there */
#define C(op, ...) { __LINE__, op, __VA_ARGS__ }

static const md_case CASES[] = {
    /* Return: paragraphs, headings */
    C(ENTER, "一段‸文字", "一段\n\n‸文字"), C(ENTER, "# 标题‸", "# 标题\n\n‸"), C(ENTER, "第一行‸\n第二行", "第一行\n\n‸第二行"),
    C(ENTER, "a\n‸\nb", "a\n\n‸\nb"), C(ENTER, "# ‸标题", "\n# ‸标题"), C(ENTER, "‸段落", "\n‸段落"), C(ENTER, "甲\n‸乙", "甲\n\n‸乙"),
    C(ENTER, "甲‸\n\n乙", "甲\n\n‸\n乙"), C(ENTER, "**粗**‸", "**粗**\n\n‸"), C(ENTER, "a «big‸ b", "a \n\n‸ b"), C(ENTER, "* * *‸", "* * *\n\n‸"),
    C(ENTER, "甲‸\n", "甲\n\n‸\n"), C(ENTER, "甲\n\n乙‸\r\n", "甲\n\n乙\r\n\r\n‸\r\n"), C(BLOCK, "a\n‸", "a\n\nX‸\n", 0, "X"),
    C(ENTER, "a‸b\r\nc\r\n", "a\r\n\r\n‸b\r\nc\r\n"), C(ENTER, "a‸\r\nb\r\n", "a\r\n\r\n‸b\r\n"),
    /* lists */
    C(ENTER, "- 一‸", "- 一\n- ‸"), C(ENTER, "* 一‸二", "* 一\n* ‸二"), C(ENTER, "9. 九‸", "9. 九\n10. ‸"), C(ENTER, "1) 一‸", "1) 一\n2) ‸"),
    C(ENTER, "- [x] 做完‸", "- [x] 做完\n- [ ] ‸"), C(ENTER, "- 一\n- ‸", "- 一\n\n‸"), C(ENTER, "- 一\n- [ ] ‸", "- 一\n\n‸"), C(ENTER, "- ‸", "‸"),
    C(ENTER, "1. 一\n   - 甲\n   - ‸", "1. 一\n   - 甲\n2. ‸"), C(ENTER, "- 一\n  - 甲\n    - 子\n    - ‸", "- 一\n  - 甲\n    - 子\n  - ‸"),
    C(ENTER, "1. 甲‸\n2. 乙\n   - 子项\n\n3. 丙\n\n后文\n4. 丁", "1. 甲\n2. ‸\n3. 乙\n   - 子项\n\n4. 丙\n\n后文\n4. 丁"),
    C(ENTER, "1. 甲\n2. ‸乙\n4. 丙", "1. 甲\n2. \n3. ‸乙\n4. 丙"), C(ENTER, "1. a‸\r\n2. b\r\n", "1. a\r\n2. ‸\r\n3. b\r\n"),
    /* quotes */
    C(ENTER, "> 引用‸", "> 引用\n>\n> ‸"), C(ENTER, "> 引用\n> ‸", "> 引用\n\n‸"), C(ENTER, "> 引用\n>\n> ‸", "> 引用\n\n‸"),
    C(ENTER, "> > 两层\n> > ‸", "> > 两层\n>\n> ‸"), C(ENTER, "> - 一‸", "> - 一\n> - ‸"), C(ENTER, "> - 一\n> - ‸", "> - 一\n>\n> ‸"),
    /* fences */
    C(ENTER, "```rust‸", "```rust\n‸\n```"), C(ENTER, "> ~~~~‸\n后文", "> ~~~~\n> ‸\n> ~~~~\n后文"), C(ENTER, "```‸\n文字\n```js\nx\n```", "```\n‸\n```\n文字\n```js\nx\n```"),
    C(ENTER, "```rust‸\nx\n```", NULL), C(ENTER, "`` `a` ``‸", "`` `a` ``\n\n‸"), C(ENTER, "```c\nint x;‸\n```", NULL), C(ENTER, "- ```‸", "- ```\n  ‸\n  ```"),
    /* a fence's language */
    C(LANG, "```\nint‸ x;\n```", "```c\nint‸ x;\n```", 0, "c"), C(LANG, "```js title\nx‸\n```", "```rust title\nx‸\n```", 0, "rust"), C(LANG, "```js title\nx‸\n```", "```text title\nx‸\n```", 0, ""),
    C(LANG, "``` js\nx‸\n```", "```\nx‸\n```", 0, ""), C(LANG, "```js\n‸\n```", "```\n‸\n```", 0, ""), C(LANG, "```j‸s\nx\n```", "```c++\n‸x\n```", 0, "c++"), C(LANG, "```‸\n```", "```go‸\n```", 0, "go"),
    C(LANG, "- ~~~‸\n  x\n  ~~~", "- ~~~py\n  ‸x\n  ~~~", 0, "py"), C(LANG, "> ```\n> a‸\n> ```", "> ```c\n> a‸\n> ```", 0, "c"), C(LANG, "> ```‸\n> a\n> ```", "> ```c\n> ‸a\n> ```", 0, "c"),
    C(LANG, "```\r\na‸\r\n```\r\n", "```c\r\na‸\r\n```\r\n", 0, "c"), C(LANG, "word‸s", NULL, 0, "c"), C(LANG, "```\n‸\n```", NULL, 0, "a b"), C(LANG, "~~~\n‸\n~~~", NULL, 0, "~a"), C(LANG, "```\n‸x", "```c\n‸x", 0, "c"),
    C(ENTER, "    code‸", NULL), C(ENTER, "<div>\nx‸\n</div>", NULL), C(ENTER, "<https://a.b> x‸", "<https://a.b> x\n\n‸"),
    /* the source: lists and quotes only */
    C(SOURCE, "> 引用‸", "> 引用\n> ‸"), C(SOURCE, "- 一‸", "- 一\n- ‸"), C(SOURCE, "段落‸", NULL), C(SOURCE, "- 一\n- ‸\n", "- 一\n‸\n"), C(SOURCE, "> 引用\n> ‸", "> 引用\n\n‸"),
    C(SOURCE, "```\n- a‸\n```", NULL), C(SOURCE, "1. a‸\n2. b", "1. a\n2. ‸\n3. b"),
    /* Shift+Return */
    C(BREAK, "一段‸", "一段  \n‸"), C(BREAK, "- 一‸二", "- 一  \n  ‸二"), C(BREAK, "  1. 一‸", "  1. 一  \n     ‸"), C(BREAK, "> - [ ] 一‸", "> - [ ] 一  \n>       ‸"),
    C(BREAK, "> 引用‸", "> 引用  \n> ‸"), C(BREAK, "a ‸ b", "a  \n‸b"), C(BREAK, "```\na‸\n```", NULL),
    /* Backspace: marks */
    C(BACK, "- [ ] ‸", "- ‸"), C(BACK, "- [x] ‸a", "- ‸a"), C(BACK, "- ‸甲", "‸甲"), C(BACK, "- 甲\n- ‸乙", "- 甲\n\n  ‸乙"), C(BACK, "- 甲\n\n- ‸乙", "- 甲\n\n  ‸乙"),
    C(BACK, "- 甲\n- ‸", "- 甲‸"), C(BACK, "- 甲\n- ‸\n- 丙", "- 甲‸\n- 丙"), C(BACK, "1. 甲\n   - ‸乙", "1. 甲\n\n   ‸乙"),
    C(BACK, "> ‸引", "‸引"), C(BACK, "> > ‸引", "> ‸引"), C(BACK, "> 引\n> ‸用", "> 引\n\n‸用"), C(BACK, "## ‸标", "‸标"), C(BACK, "> # ‸标", "> ‸标"), C(BACK, "- ### ‸标", "- ‸标"),
    C(BACK, "#‸", NULL), C(BACK, "####### ‸", NULL), C(BACK, "# 标‸", NULL), C(BACK, "- 甲‸", NULL), C(BACK, "‸", NULL), C(BACK, "**‸", NULL),
    /* and a block's start joins the one above */
    C(BACK, "甲\n\n‸乙", "甲‸乙"), C(BACK, "甲\n\n\n‸乙", "甲‸乙"), C(BACK, "甲\n\n‸", "甲‸\n"), C(BACK, "甲\n\n‸\n乙", "甲‸\n\n乙"), C(BACK, "# T\n\n‸x", "# T‸x"),
    C(BACK, "甲\n‸乙", NULL), C(BACK, "- 甲\n\n  ‸乙", "- 甲‸乙"), C(BACK, "```\nx\n```\n\n‸乙", "```\nx‸\n```\n\n乙"), C(BACK, "| a |\n|---|\n| b |\n\n‸乙", "| a |\n|---|\n| b‸ |\n\n乙"),
    C(BACK, "甲\n\n‸```\nx\n```", "甲‸\n\n```\nx\n```"), C(BACK, "甲\r\n\r\n‸乙", "甲‸乙"),
    C(BACK, "```\n‸\n```", "‸"), C(BACK, "a\n\n```c\n‸x\n```", "a\n\n```c\n‸x\n```"), C(BACK, "```‸\nx\ny\n```", "‸x\ny"), C(BACK, "```\nx\n```‸", "```\nx‸\n```"), C(BACK, "```c‸\nx\n```", NULL), C(BACK, "```\nab‸\n```", NULL),
    /* Delete */
    C(DEL, "甲‸\n\n乙", "甲‸乙"), C(DEL, "甲‸\n\n- 乙", "甲‸乙"), C(DEL, "- 甲‸\n- 乙", "- 甲‸乙"), C(DEL, "甲‸\n乙", NULL), C(DEL, "甲‸乙", NULL), C(DEL, "甲‸\n\n```\nx\n```", "甲\n\n‸```\nx\n```"),
    C(DEL, "```‸\nx\n```", "```‸\nx\n```"), C(DEL, "```\nx‸\n```", "```\nx‸\n```"), C(DEL, "```\nx‸\ny\n```", NULL), C(DEL, "甲‸", NULL), C(DEL, "甲\n‸\n乙", NULL),
    /* Tab */
    C(TAB, "- 一\n- 二‸", "- 一\n  - 二‸"), C(TAB, "1. 一\n2. ‸二", "1. 一\n   1. ‸二"), C(TAB, "1. 一\n   1. 甲\n2. 乙‸", "1. 一\n   1. 甲\n   2. 乙‸"),
    C(TAB, "- 一\n  - 甲\n  - 乙‸", "- 一\n  - 甲\n    - 乙‸"), C(TAB, "段落\n- 一‸", "段落\n- 一‸"), C(TAB, "- 一\n  - 甲‸", "- 一\n  - 甲‸"), C(TAB, "> - 一\n> - 二‸", "> - 一\n>   - 二‸"),
    C(TAB, "- 一\n段落‸", NULL), C(TAB, "- 一\n- ‸二\n  - 子\n\n    续\n- 三", "- 一\n  - ‸二\n    - 子\n\n      续\n- 三"),
    C(UNTAB, "- 一\n  - 甲\n    - 子‸", "- 一\n  - 甲\n  - 子‸"), C(UNTAB, "1. 一\n   - 甲‸", "1. 一\n- 甲‸"), C(UNTAB, "1. 一\n2. 二\n   1. 甲\n   2. 乙‸", "1. 一\n2. 二\n   1. 甲\n3. 乙‸"),
    C(UNTAB, "- 一‸", "- 一‸"), C(UNTAB, "- 一\n  - ‸甲\n    - 子", "- 一\n- ‸甲\n  - 子"),
    /* typed */
    C(TYPED, "[]‸", "- [ ] ‸", ' '), C(TYPED, "-[]‸", "- [ ] ‸", ' '), C(TYPED, "- []‸", "- [ ] ‸", ' '), C(TYPED, "1. []‸ 文字", "1. [ ] ‸ 文字", ' '), C(TYPED, "- [ ]‸", NULL, ' '),
    C(TYPED, "> 【】‸", "> - [ ] ‸", ' '), C(TYPED, "- [‸]", "- [ ] ‸", ' '), C(TYPED, "  *[‸]后", "  * [ ] ‸后", ' '), C(TYPED, "文字 []‸", NULL, ' '), C(TYPED, "[x]‸(网址)", NULL, ' '), C(TYPED, "[x]‸", "- [x] ‸", ' '),
    C(TYPED, "》‸", "> ‸", ' '), C(TYPED, "》》‸", ">> ‸", ' '), C(TYPED, "1。‸", "1. ‸", ' '), C(TYPED, "> 12．‸", "> 12. ‸", ' '), C(TYPED, "3）‸", "3) ‸", ' '), C(TYPED, "文字》‸", NULL, ' '), C(TYPED, "- 1。‸", NULL, ' '),
    C(TYPED, "``‸", "```‸\n```", '`'), C(TYPED, "a ``‸", NULL, '`'), C(TYPED, "``‸\nx\n```", NULL, '`'), C(TYPED, "- ~~‸", "- ~~~‸\n  ~~~", '~'), C(TYPED, "`‸", NULL, '`'),
    /* out of code; after the last block */
    C(LEAVE, "```\nx‸\n```\n后", "```\nx\n```\n\n‸\n后"), C(LEAVE, "x‸", NULL), C(APPEND, "```\nx\n```‸", "```\nx\n```\n\n‸"), C(APPEND, "| a |\n|---|\n‸", "| a |\n|---|\n\n‸\n"), C(APPEND, "x\n‸", NULL),
    /* marks */
    C(MARK, "甲«乙‸丙", "甲**«乙‸**丙", 0, "**"), C(MARK, "甲**«乙‸**丙", "甲«乙‸丙", 0, "**"), C(MARK, "甲«**乙**‸丙", "甲«乙‸丙", 0, "**"), C(MARK, "a «code‸ b", "a `«code‸` b", 0, "`"),
    C(MARK, "a ‸code« b", "a `‸code«` b", 0, "`"), C(MARK, "甲« 乙 ‸丙", "甲 **«乙‸** 丙", 0, "**"), C(MARK, "**«乙‸**", "***«乙‸***", 0, "*"), C(MARK, "***«乙‸***", "**«乙‸**", 0, "*"),
    C(MARK, "***«乙‸***", "*«乙‸*", 0, "**"), C(MARK, "甲‸乙", "甲**‸**乙", 0, "**"), C(MARK, "甲**‸**乙", "甲‸乙", 0, "**"), C(MARK, "**粗‸**后", "**粗**‸后", 0, "**"), C(MARK, "甲==«乙‸==丙", "甲«乙‸丙", 0, "=="),
    C(MARK, "a «b\nc‸ d", "a **«b\nc‸** d", 0, "**"), C(MARK, "a «b\n\nc‸ d", NULL, 0, "**"), C(MARK, "```\n«x‸\n```", NULL, 0, "**"),
    C(LINK, "‸", "[‸]()"), C(LINK, "«文字‸", "[文字](‸)"), C(LINK, "«图‸", "![图](<a b.png>)‸", 1, "a b.png"), C(LINK, "a «b‸ c", "a [b](https://x.y)‸ c", 0, "https://x.y"),
    /* lines */
    C(LINES, "标‸题", "## 标‸题", 2), C(LINES, "### 标题‸", "# 标题‸", 1), C(LINES, "## 标题‸", "标题‸", 2), C(LINES, "##‸ 标题", "‸标题", 0), C(LINES, "> - 一项‸", "> - ### 一项‸", 3), C(LINES, "#tag‸", "# #tag‸", 1), C(LINES, "‸", "# ‸", 1),
    C(LINES, "«一\n\n二‸", "> «一\n\n> 二‸", YB_MD_QUOTE), C(LINES, "«> 一\n>> 二‸", "«一\n> 二‸", YB_MD_QUOTE), C(LINES, "«一\n二‸", "1. «一\n2. 二‸", YB_MD_ORDERED), C(LINES, "- 一\n* 二‸", "- 一\n1. 二‸", YB_MD_ORDERED),
    C(LINES, "«1. 一\n2. 二‸", "«一\n二‸", YB_MD_ORDERED), C(LINES, "1. [x] 做完‸", "- [x] 做完‸", YB_MD_BULLET), C(LINES, "- [ ] 待办‸", "待办‸", YB_MD_BULLET), C(LINES, ">   二‸", ">   - 二‸", YB_MD_BULLET),
    C(LINES, "文字‸", "- [ ] 文字‸", YB_MD_TASK), C(LINES, "2. 序‸", "2. [ ] 序‸", YB_MD_TASK), C(LINES, "- [x] 完‸", "- 完‸", YB_MD_TASK), C(LINES, "«一\r\n二‸\r\n", "- «一\r\n- 二‸\r\n", YB_MD_BULLET),
    C(TICK, "«- [ ] a\n- [x] b‸", "«- [x] a\n- [x] b‸"), C(TICK, "«- [x] a\n- [x] b‸", "«- [ ] a\n- [ ] b‸"), C(TICK, "- a‸", NULL),
    C(BLOCK, "‸", "---\n\n‸", 0, "---\n\n\1"), C(BLOCK, "a‸b\nc\nd", "ab\nc\nd\n\n```‸\n```", 0, "```\1\n```"), C(BLOCK, "a\n‸\nb", "a\n\nX‸\n\nb", 0, "X"),
    /* tables */
    C(STEP, "| a | b |\n|---|---|\n| c‸ | d |\n| e | f |", "| a | b |\n|---|---|\n| c | «d‸ |\n| e | f |", YB_MD_NEXT),
    C(STEP, "| a | b |\n|---|---|\n| c‸ | d |\n| e | f |", "| a | «b‸ |\n|---|---|\n| c | d |\n| e | f |", YB_MD_PREV),
    C(STEP, "| a | b |\n|---|---|\n| c‸ | d |\n| e | f |", "| a | b |\n|---|---|\n| c | d |\n| «e‸ | f |", YB_MD_DOWN),
    C(STEP, "| a | b‸ |\n|---|---|\n| c | d |", "| a | b |\n|---|---|\n| «c‸ | d |", YB_MD_NEXT), C(STEP, "| a | b |\n|---|---|\n| c | d‸ |\n", "| a | b |\n|---|---|\n| c | d |\n| ‸ |  |\n", YB_MD_NEXT),
    C(STEP, "| a | b |\n|---|---|\n| c | d‸ |\n", "| a | b |\n|---|---|\n| c | d |\n|  | ‸ |\n", YB_MD_DOWN), C(STEP, "| a |\n|--‸-|\n| b |", NULL, YB_MD_NEXT), C(STEP, "a‸ | b\n--- | ---", "a | b\n--- | ---\n| ‸ |  |", YB_MD_DOWN),
    C(STEP, "> | a | b‸ |\n> |---|---|", "> | a | b |\n> |---|---|\n> | ‸ |  |", YB_MD_NEXT), C(STEP, "a | b‸\n\nc", NULL, YB_MD_NEXT), C(STEP, "| a\\|x‸ | b |\n|--|--|", "| a\\|x | «b‸ |\n|--|--|", YB_MD_NEXT),
    C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| a | b |\n|---|---|\n| c | d |\n| ‸ |  |\n\n后文", YB_MD_ROW_BELOW), C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| a | b |\n|---|---|\n| ‸ |  |\n| c | d |\n\n后文", YB_MD_ROW_ABOVE),
    C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| a |  | b |\n|---|---|---|\n| c | ‸ | d |\n\n后文", YB_MD_COL_RIGHT), C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "|  | a | b |\n|---|---|---|\n| ‸ | c | d |\n\n后文", YB_MD_COL_LEFT),
    C(TABLE, "| a | b |\n|---|---|\n| c | d‸ |", "| a | b |  |\n|---|---|---|\n| c | d | ‸ |", YB_MD_COL_RIGHT),
    C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| b |\n|---|\n| ‸d |\n\n后文", YB_MD_DEL_COL), C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| ‸a | b |\n|---|---|\n\n后文", YB_MD_DEL_ROW),
    C(TABLE, "| a |\n|---|\n| b‸ |\n| c |", "| a |\n|---|\n| ‸c |", YB_MD_DEL_ROW),
    C(TABLE, "| a | b |\n|---|---|\n| c‸ | d |\n\n后文", "| a | b |\n|:---:|---|\n| c‸ | d |\n\n后文", YB_MD_ALIGN_CENTER), C(TABLE, "| a | b |\n|:---:|---|\n| c‸ |", "| a | b |\n|---|---|\n| c‸ |", YB_MD_ALIGN_NONE),
    C(TABLE, "| a‸ | b |\n|---|---|\n| c | d |", "| a | b |\n|---|---|\n| ‸ |  |\n| c | d |", YB_MD_ROW_BELOW), C(TABLE, "| a‸ |\n|---|", NULL, YB_MD_ROW_ABOVE), C(TABLE, "| a‸ |\n|---|", NULL, YB_MD_DEL_ROW), C(TABLE, "| a‸ |\n|---|", NULL, YB_MD_DEL_COL),
    C(TABLE, "a‸ | b\n--- | ---", "| ‸ |a | b\n|---|--- | ---", YB_MD_COL_LEFT), C(TABLE, "x\n\n| a‸ |\n|---|\n\ny", "x\n\n‸\ny", YB_MD_DEL_TABLE),
};

static size_t take(char *s, const char *mark, size_t none) {
    char *p = strstr(s, mark);
    if (!p) return none;
    size_t k = strlen(mark);
    memmove(p, p + k, strlen(p + k) + 1);
    return (size_t)(p - s);
}

static void run_case(const md_case *c) {
    char text[1024], got[2048] = "";
    snprintf(text, sizeof text, "%s", c->text);
    char *other = strstr(text, "«"), *mine = strstr(text, "‸");
    size_t anchor, caret;
    if (other && other < mine) { anchor = take(text, "«", 0); caret = take(text, "‸", 0); }
    else { caret = take(text, "‸", 0); anchor = take(text, "«", caret); }
    size_t len = strlen(text), a = anchor < caret ? anchor : caret, b = anchor < caret ? caret : anchor;
    yb_text *t = yb_text_new(text, len, false);
    yb_md_edit e = { 0 };
    bool ok = false;
    switch (c->op) {
    case ENTER: case SOURCE: ok = yb_md_enter(t, 0, a, b, c->op == SOURCE ? YB_MD_SOURCE : YB_MD_PREVIEW, &e); break;
    case BREAK: ok = yb_md_break(t, 0, a, b, &e); break;
    case BACK: ok = yb_md_backspace(t, 0, caret, &e); break;
    case DEL: ok = yb_md_delete(t, 0, caret, &e); break;
    case TAB: case UNTAB: ok = yb_md_shift(t, 0, anchor, caret, c->op == UNTAB, &e); break;
    case TYPED: ok = yb_md_typed(t, 0, caret, (char)c->k, &e); break;
    case LEAVE: ok = yb_md_leave(t, 0, caret, &e); break;
    case APPEND: ok = yb_md_append(t, 0, &e); break;
    case MARK: ok = yb_md_toggle(t, 0, anchor, caret, c->s, &e); break;
    case LINK: ok = yb_md_link(t, 0, a, b, c->s, c->k, &e); break;
    case LINES: ok = yb_md_lines(t, 0, anchor, caret, c->k, &e); break;
    case TICK: ok = yb_md_tick(t, 0, anchor, caret, &e); break;
    case BLOCK: ok = yb_md_block_in(t, 0, caret, c->s, &e); break;
    case STEP: ok = yb_md_step(t, 0, caret, c->k, &e); break;
    case LANG: ok = yb_md_set_language(t, 0, caret, c->s, &e); break;
    case TABLE: ok = yb_md_table_change(t, 0, caret, c->k, &e); break;
    }
    if (ok) {
        yb_text_replace(t, e.at, e.del, e.ins, e.n);
        size_t n = yb_text_len(t), x = e.anchor < e.caret ? e.anchor : e.caret, y = e.anchor < e.caret ? e.caret : e.anchor;
        char *all = yb_text_dup(t, 0, n);
        if (y > n) snprintf(got, sizeof got, "(the caret past the end)");
        else snprintf(got, sizeof got, "%.*s%s%.*s%s%s", (int)x, all, e.anchor < e.caret ? "«" : "‸", (int)(y - x), all + x, e.anchor == e.caret ? "" : e.anchor < e.caret ? "‸" : "«", all + y);
        free(all);
    }
    unit_checks++;
    if (ok != (c->want != NULL) || (ok && strcmp(got, c->want))) {
        unit_failures++;
        printf("  FAIL test_mdedit.c:%d: \"%s\"\n    got  \"%s\"\n    want \"%s\"\n", c->line, c->text, ok ? got : "(an ordinary key)", c->want ? c->want : "(an ordinary key)");
    }
    yb_md_edit_free(&e);
    yb_text_free(t);
}

static void plain(const char *s, const char *want) {
    char *p = yb_md_plain(s, strlen(s));
    unit_checks++;
    if (strcmp(p, want)) { unit_failures++; printf("  FAIL plain \"%s\"\n    got  \"%s\"\n    want \"%s\"\n", s, p, want); }
    free(p);
}

void test_mdedit(void) {
    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) run_case(&CASES[i]);
    const char *line = "a **b** *c* ***d*** e";
    yb_text *t = yb_text_new(line, strlen(line), false);
    #define AT(w, m) yb_md_marked(t, (size_t)(strstr(line, w) - line), (size_t)(strstr(line, w) - line) + strlen(w), m)
    CHECK(AT("b", "**") && !AT("b", "*") && AT("c", "*") && AT("d", "**") && AT("d", "*") && AT("**b**", "**") && !AT("e", "**"));
    yb_text_free(t);
    char *tab = yb_md_from_tsv("名称\t数量\r\n苹果\t3\r\n a|b \t\r\n", strlen("名称\t数量\r\n苹果\t3\r\n a|b \t\r\n"));
    CHECK(tab && !strcmp(tab, "| 名称 | 数量 |\n| --- | --- |\n| 苹果 | 3 |\n| a\\|b |  |\n"));
    free(tab);
    static const char *const NONE[] = { "a\tb", "a\nb", "a\tb\nc", "\tgcc a.c\n\tstrip a.out" };
    for (int i = 0; i < 4; i++) { char *x = yb_md_from_tsv(NONE[i], strlen(NONE[i])); CHECK(!x); free(x); }
    char lang[8];
    yb_text *ft = yb_text_new("a\n\n```typescript x\nb\n```\n", 25, false);
    CHECK(yb_md_language(ft, 0, 20, lang, sizeof lang) && !strcmp(lang, "typescr") && !yb_md_language(ft, 0, 0, lang, sizeof lang));
    yb_text_free(ft);
    size_t n;
    char *cell = yb_md_cell_text("a|b\nc\\|d", 8, &n);
    CHECK(!strcmp(cell, "a\\|b c\\|d") && n == strlen(cell));
    free(cell);
    plain("# Title #\n\nA **bold**, *it*, `a*b` and [a link](http://x.y \"t\"), ![alt](p.png).\n", "Title\n\nA bold, it, a*b and a link, alt.\n");
    plain("> - [x] done\n> 1. two\n", "- done\n1. two\n");
    plain("```c\nint *p;\n```\n2 * 3 * 4 snake_case_name \\*x\\* <https://a.b> <b>c</b>\n", "int *p;\n2 * 3 * 4 snake_case_name *x* https://a.b c\n");
    plain("| a | **b** |\n|---|:-:|\n| c | d |", "a\tb\nc\td");
    plain("a  \nb\\\nc", "a\nb\nc");
}
