/* HTML from the clipboard as Markdown (text/mdhtml.h): any bytes. Whole characters in give whole characters out; what comes
 * out is read again by the Markdown writing rules without harm; the work grows with the input, not faster. */
#include "text/mdhtml.h"
#include "text/mdedit.h"
#include "base/util.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool rich;
    size_t n;
    char *in = malloc(size ? size : 1);   /* (its own block: a read past the end is seen) */
    if (!in) return 0;
    memcpy(in, data, size);
    char *s = yb_md_from_html(in, size, &rich, &n);
    if (s) {
        if (strlen(s) != n || !n || s[n - 1] != '\n') abort();
        if (yb_utf8_valid(in, size) && !yb_utf8_valid(s, n)) abort();
        if (n > size * 400 + 64) abort();
        char *p = yb_md_plain(s, n);
        free(p);
    } else if (rich) abort();
    free(s);
    free(in);
    return 0;
}
