# ybase

The headless base of ycode and YRemote: plain C99, no UI library, Apache-2.0.

| Target | What | Needs |
|---|---|---|
| `ybase` | `src/base/`: strings, buffers, paths, UTF-8, time, hashes, URLs, versions, histograms; `app.h` (which program this is) | libuv |
| `ytext` | `src/text/`: regex, search, line diff, ignore patterns, cron, CSV, conflicts, the editor's text model, fuzzy match | `ybase` |
| `ysyntax` | `src/syntax/`: the languages, the lexer and highlighter, definitions, symbols, scopes, light lint, suggestions | `ytext`, yyjson |
| `ydiagram` | `src/diagram/`: Mermaid diagrams parsed and laid out into scenes | `ybase` |
| `ymedia` | `src/media/`: PNG / JPEG decoding (Wuffs), PNG writing, `.xz` | `ybase`, XZ Embedded, Wuffs, stb_image_write |
| `yos_files` | `src/os/fs.c`: the one way to the disk (atomic writes, Windows' paths); all a phone builds of `src/os/` | `ybase`, libuv |
| `yos` | `src/os/`, a program with no window: processes, PTYs, the login shell's environment, files, HTTP and WebSocket (the system's), the scheduler's lanes, the trash, a resident process, self-update | `ybase`, libuv |
| `yos_desktop` | `src/os/`, a window's side: waking the UI thread, system fonts, mapped files, locale, notifications, start at login, the menu bar | `yos` |

Names are `yb_` / `YB_`; includes are `"base/util.h"`, `"os/proc.h"` …

## In an application

As a submodule (`third_party/ybase`); the application vendors the C libraries and makes the targets `uv_a` (libuv 1.53.0
with [`patches/libuv-1.53.0-ycode.patch`](patches/libuv-1.53.0-ycode.patch)) and `yyjson`, and for `ymedia` sets
`YBASE_XZ`, `YBASE_WUFFS_INCLUDE`, `YBASE_WUFFS_LINK`, `YBASE_STB_INCLUDE` (the top of `CMakeLists.txt`). It defines
`YB_APP` once (`base/app.h`): its id, name, environment prefix, data folder and bundle prefix.

## Alone

```
tools/fetch-deps.sh            # deps.lock: ycode's third_party/ at a commit, CUI's stb_image_write.h
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DYBASE_ASAN=ON && cmake --build build -j8 && build/ybase_unit
tools/check.sh                 # the quick check: build, unit tests, rules, fuzz seeds, Windows and Linux sources
tools/fuzz.sh 60               # fuzzing (a clang with libFuzzer)
```

`YBASE_DEPS_FROM=<a ycode checkout> tools/fetch-deps.sh` uses that checkout's `third_party/` instead of cloning.

## Credits

The syntax code and parts of `text/` and `os/` are translated from Winc's Apache-2.0 version (`NOTICE`).
