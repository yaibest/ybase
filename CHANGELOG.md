# ybase changes

0.x: a minor version may change the interface; every such change is listed here.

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
