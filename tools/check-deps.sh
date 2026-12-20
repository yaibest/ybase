#!/bin/bash
# ybase's rules (CLAUDE.md): the layers of src/ include only what is below them
#   base < text < syntax;  base < os;  base < media;  base < diagram
# and nothing above ybase (no UI library, no application); no program's name in the code (base/app.h's YB_APP);
# and the rules every ycode-family C file keeps (bare snprintf, qsort, <strings.h>, setenv, writing past os/fs.h).
# Prints what breaks a rule and exits 1. tools/check.sh runs it.
cd "$(dirname "$0")/.."
status=0
allowed() {
    case $1 in
    base) echo "base" ;; text) echo "base text" ;; syntax) echo "base text syntax" ;;
    os) echo "base os" ;; media) echo "base media" ;; diagram) echo "base diagram" ;;
    esac
}
for layer in base text syntax os media diagram; do
    ok=" $(allowed $layer) "
    while IFS= read -r hit; do
        file=${hit%%:*}; rest=${hit#*:}; line=${rest%%:*}
        dep=$(sed -n 's/.*#include "\([a-z_]*\)\/.*/\1/p' <<<"$rest")
        [[ "$ok" == *" $dep "* ]] || { echo "check-deps: $file:$line: $layer may not include $dep/"; status=1; }
    done < <(grep -rn '#include "[a-z_]*/' "src/$layer" --include='*.c' --include='*.h' --include='*.m' --include='*.inc')
done
while IFS= read -r hit; do echo "check-deps: $hit: no UI library in ybase"; status=1; done < <(grep -rnE '#include [<"](cui|ykit|ghostty)/' src)
# a program's own names come from YB_APP (base/app.h), never written in: comments may name ycode as an example
while IFS= read -r hit; do echo "check-deps: $hit: a program's name in the code (use YB_APP: base/app.h)"; status=1; done \
    < <(find src -name '*.[chm]' -print0 | xargs -0 perl -ne '($c = $_) =~ s{/\*.*?(\*/|$)}{}g; $c =~ s{//.*}{}; $c =~ s{^\s*\*.*}{};
          print "$ARGV:$.: $_" if $c =~ /"[^"]*([Yy][Cc]ode|YCODE_|[Yy][Rr]emote|YREMOTE_)[^"]*"/; close ARGV if eof')
while IFS= read -r hit; do echo "check-deps: $hit: write through os/fs.h (yb_fs_*), not the C library or libuv directly"; status=1; done \
    < <(grep -rnE 'uv_fs_(mkdir|rename|unlink|rmdir|symlink)\(|(^|[^_a-zA-Z0-9.>])(remove|rename|unlink|rmdir|_?mkdir)\(|fopen\([^)]*"w' src --include='*.c' --include='*.m' \
        | grep -vE '^src/os/fs\.c:|^src/os/[a-z0-9]+_(posix|win|mac|x11|fc|other)\.(c|m):' | grep -vE '^[^:]+:[0-9]+:\s*(/?\*|//)')
while IFS= read -r hit; do echo "check-deps: $hit: bare snprintf (use yb_snprintf: it does not leave half a UTF-8 character)"; status=1; done \
    < <(grep -rnE '(^|[^_a-z])snprintf\(' src --include='*.c' --include='*.m' --include='*.h' | grep -v '^src/base/util\.[ch]:')
while IFS= read -r hit; do echo "check-deps: $hit: bare qsort (use yb_qsort: an empty list may be NULL)"; status=1; done \
    < <(grep -rnE '(^|[^_a-z])qsort\(' src --include='*.c' --include='*.m' --include='*.h' | grep -v '^src/base/util\.[ch]:')
while IFS= read -r hit; do
    file=${hit%%:*}; rest=${hit#*:}; line=${rest%%:*}
    prev=$(sed -n "$((line - 1))p" "$file")
    [[ $prev =~ ^#[[:space:]]*(else|ifndef[[:space:]]+_WIN32|if[[:space:]]+!defined\(_WIN32\)) ]] && continue
    echo "check-deps: $hit: <strings.h> outside a POSIX branch (MSVC has none; base/util.h gives strncasecmp)"; status=1
done < <(grep -rnE '^#[[:space:]]*include[[:space:]]*<strings\.h>' src tests --include='*.c' --include='*.h')
while IFS= read -r hit; do
    file=${hit%%:*}; grep -q '_WIN32' "$file" && continue
    echo "check-deps: $hit: setenv/unsetenv (Windows has neither: unit_setenv in the tests)"; status=1
done < <(grep -rnE '(^|[^_a-zA-Z])(un)?setenv\(' src tests --include='*.c' --include='*.h' | grep -v '_posix\.c:\|_mac\.c:\|_mac\.m:\|^tests/unit/unit\.h:')
exit $status
