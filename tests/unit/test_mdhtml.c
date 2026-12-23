/* HTML from the clipboard as Markdown (text/mdhtml.h). Most cases are Winc's (https://github.com/DEEIX-AI/Winc,
 * crates/winc-preview/src/markdown/from_html/tests.rs, Apache-2.0). */
#include "unit.h"
#include "text/mdhtml.h"
#include <string.h>

static void md(const char *html, bool rich, const char *want) {
    bool r;
    char *s = yb_md_from_html(html, strlen(html), &r, NULL);
    CHECK(s && !strcmp(s, want));
    CHECK(r == rich);
    if (!s || strcmp(s, want)) printf("    got  \"%s\"\n    want \"%s\"\n", s ? s : "(null)", want);
    free(s);
}

void test_mdhtml(void) {
    md("<meta charset='utf-8'><!--StartFragment--><h2>安装</h2><p>先运行 <code>cargo build</code>，再看<a href=\"https://winc.si/docs\">文档</a>。</p>"
       "<p><strong>注意</strong>：<em>不要</em> 用 <del>旧版</del>。<br>第二行</p><blockquote><p>引用一</p><p>引用二</p></blockquote><hr>"
       "<img src=\"https://a.dev/x.png\" alt=\"图\"><!--EndFragment-->", true,
       "## 安装\n\n先运行 `cargo build`，再看[文档](https://winc.si/docs)。\n\n**注意**：*不要* 用 ~~旧版~~。\\\n第二行\n\n> 引用一\n>\n> 引用二\n\n---\n\n![图](https://a.dev/x.png)\n");
    md("<ul><li>甲<ul><li>甲一</li><li>甲二</li></ul></li><li>乙</li></ul><ol start=\"3\"><li><p>三</p></li><li>四</ol><p>后文</p>", true,
       "- 甲\n  - 甲一\n  - 甲二\n- 乙\n\n3. 三\n4. 四\n\n后文\n");
    md("<ul><li><input type=\"checkbox\" checked>做完</li><li><input type=checkbox>没做</li></ul>", true, "- [x] 做完\n- [ ] 没做\n");
    md("<table><thead><tr><th>名称</th><th>说明</th></tr></thead><tbody><tr><td><p>a|b</p></td><td>一<br>二</td></tr><tr><td>c</td></tr></tbody></table>"
       "<pre><code class=\"language-rust\">fn main() {\n    let x = `a`;\n}\n</code></pre>", true,
       "| 名称 | 说明 |\n| --- | --- |\n| a\\|b | 一<br>二 |\n| c |  |\n\n```rust\nfn main() {\n    let x = `a`;\n}\n```\n");
    /* online documents: a <b> that is not bold around everything, bold and italic by a span's style */
    md("<b style=\"font-weight:normal;\" id=\"docs-internal-guid-1\"><p><span style=\"font-weight:700\">重点</span><span> 和 </span><span style=\"font-style:italic\">斜体</span></p></b>",
       true, "**重点** 和 *斜体*\n");
    md("<div style=\"color: #333;white-space: pre;\"><div><span style=\"color: #00f;\">fn</span> main() {}</div></div>", false, "fn main() {}\n");   /* a code editor's colors */
    md("<p>1. a*b* snake_case _x_</p>", false, "1\\. a\\*b\\* snake_case \\_x\\_\n");
    md("<style>p{}</style><script>x()</script><p><a href=\"#top\">顶部</a><img src=\"data:image/png;base64,AAAA\" alt=\"嵌入\"></p>", false, "顶部嵌入\n");
    md("<head><base href=\"https://a.dev/\"><title>t</title></head><script>let s = \"<div>\";</script><h2>标题</h2>", true, "## 标题\n");
    md("<p><a href=\"/guide\">指南</a> <a href=\"mailto:a@b.c\">信</a><img src=\"logo.png\" alt=\"标志\"></p>", true, "指南 [信](mailto:a@b.c)标志\n");
    md("<p>1~2 和 3~4，$5-$10</p>", false, "1\\~2 和 3\\~4，$5-$10\n");
    md("<p>路径 C:\\<br></p><p><br>下一段</p>", false, "路径 C:\\\\\n\n下一段\n");
    md("<ol start=\"4294967295\"><li>a</li><li>b</li></ol>", true, "1. a\n2. b\n");
    md("<strong><b>x</b></strong> a<b> y </b>z <a href='https://a.b/c(d)'>e</a>&nbsp;&#x4e2d;&amp;lt;", true, "**x** a **y** z [e](<https://a.b/c(d)>) 中&lt;\n");
    md("<ul><li></li><li>a<blockquote>q</blockquote></li></ul>", true, "-\n- a\n\n  > q\n");
    md("<table><tr><td>one cell</td></tr></table>", false, "one cell\n");
    md("a < b <", false, "a \\< b \\<\n");
    bool rich;
    CHECK(!yb_md_from_html("", 0, &rich, NULL) && !yb_md_from_html("<p></p>", 7, &rich, NULL) && !yb_md_from_html("x", YB_MDHTML_MAX + 1, &rich, NULL));
}
