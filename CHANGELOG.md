# ybase changes

0.x: a minor version may change the interface; every such change is listed here.

## 0.5.2 (2026-12-23)

- `os/pty_win.c`: what a program wrote just before it ended is no longer lost (the console was closed and its last
  output dropped); `yb_pty_close` between a program's end and `on_exit` no longer leaves the handlers in place (they
  were called after it, with a `u` the caller may have freed).

## 0.5.1 (2026-12-23)

- `yb_trash` on Windows: a file where there is no Recycle Bin (a network drive, the bin off or too small) stays where it
  is, with the reason `core-trash-no-bin`; the shell deleted it for good and said "done". IFileOperation instead of
  SHFileOperation (links ole32, uuid). A program that shows ybase's reasons needs words for the new id.

- `yb_machine_id`: processes starting together agree on it (each made its own, the last one written won). `yb_file_id`,
  new: an id kept in a file, made once.

## 0.5.0 (2026-12-23)

- `yb_fs_write_atomic_nosync`: whole or as it was for whoever reads it, not synced (a file made again before each use).
- `yb_fs_write_watch`: a program's check before each write, for its debug builds (ycode: no write on its loop).

## 0.4.0 (2026-12-20)

- `text/docsync.h`: a text and its file changing on disk (`yb_sync_apply`: one undoable step, the selection kept;
  `yb_sync_merge`: with unsaved edits, a three-way merge of what does not touch them). From ycode's editor, on ybase's
  `text/linediff.h` (the same diff as CUI's). `test_docsync`, `fuzz_docsync`.

## 0.3.0 (2026-12-20)

- From ycode's core: `os/net.h` (the network host: one queue, limits per host, proxies, redirects, streaming with credit;
  `yb_net_setup(loop, lane)` takes the scheduler's lane for its file work), `os/ws.h` (WebSocket on it), `text/sse.h`
  (server-sent events, pure). Its words are ids (`YB_T("core-net-dns")`), the User-Agent `<YB_APP.id>/<YB_APP.version>`.
- `YB_T` / `yb_t`: text for people as an id and up to two variables, which the program's client translates.
- `yb_app_info.version` (a new last field: every `YB_APP` gives it).
- `fuzz_sse`. (`net` and `ws` are tested by ycode's `test_net`, against its mock server.)

## 0.2.0 (2026-12-20)

- `yb_malloc`, `yb_calloc`, `yb_realloc`: never NULL (a small allocation failing stops the program, naming it);
  `yb_utf8_valid`. From YRemote's base, which now uses ybase's.

## 0.1.0 (2026-12-20)

- Taken out of ycode (its `src/base`, `src/os`, `src/text`, `src/syntax`, `src/media`, `src/diagram`), every name
  `yb_` / `YB_` (ycode's `yc_` / `YC_` before; ycode's `tools/renames/ybase.map` lists them).
- `base/app.h`: `YB_APP`, the program's names (id, name, environment prefix, home folder, bundle prefix), which every
  program defines; nothing in ybase names one.
- `os/sched.h`: the lanes are the program's (`yb_sched_init(loop, lanes, n)`), the per-task context `yb_sched_ctx`.
- `base/ybase.h`: `YBASE_VERSION_*`.
