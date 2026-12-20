#!/bin/bash
# The dependencies of a build of ybase alone (deps.lock) into build/deps: ycode's third_party/ (sparse) and CUI's
# stb_image_write.h. Already there at the right commit: nothing done. YBASE_DEPS_FROM=<a ycode checkout>: its
# third_party/ used in place instead (a symlink), for working on both at once.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$ROOT/build/deps
mkdir -p "$OUT"
read_lock() { awk -v n="$1" '$1 == n { print $2, $3 }' "$ROOT/deps.lock"; }
read -r YURL YREV <<<"$(read_lock ycode)"
read -r CURL CREV <<<"$(read_lock cui)"
if [ -n "${YBASE_DEPS_FROM:-}" ]; then
    rm -rf "$OUT/ycode"
    ln -s "$(cd "$YBASE_DEPS_FROM" && pwd)" "$OUT/ycode"
    echo "deps: ycode's third_party from $YBASE_DEPS_FROM"
elif [ "$(git -C "$OUT/ycode" rev-parse HEAD 2>/dev/null)" != "$YREV" ]; then
    rm -rf "$OUT/ycode"
    git clone -q --filter=blob:none --no-checkout "$YURL" "$OUT/ycode"
    git -C "$OUT/ycode" sparse-checkout set --no-cone /third_party/libuv/ /third_party/yyjson/ /third_party/xz-embedded/ /third_party/wuffs/ /third_party/libghostty-vt/
    git -C "$OUT/ycode" checkout -q "$YREV"
    echo "deps: ycode $YREV's third_party"
fi
STB=$OUT/stb/stb_image_write.h
if [ ! -f "$STB" ] || [ "$(cat "$OUT/stb/.rev" 2>/dev/null)" != "$CREV" ]; then
    mkdir -p "$OUT/stb"
    curl -fsSL "${CURL%.git}/raw/$CREV/third_party/stb_image_write.h" -o "$STB.part" && mv "$STB.part" "$STB"
    echo "$CREV" > "$OUT/stb/.rev"
    echo "deps: stb_image_write.h of CUI $CREV"
fi
