# ybase

ycode 和 YRemote 共用的无界面底层（ycode 第 18 批，设计在 ycode 的 `docs/design/libs/libs.md`）。这里只放规则；实现说明写在文件开头的注释和 `CHANGELOG.md`。

## 规则

- **纯 C99，Apache-2.0。** 平台层只在系统要求时用 Objective-C（`.m`）。不用 Rust、Go、C++。引进的代码只用宽松许可证（MIT、BSD、zlib、Apache-2.0、公有领域）。
- **不碰任何界面库**（CUI、YKit、ghostty），也不认识任何程序：路径、环境变量、套接字、消息里程序的名字一律取 `YB_APP`（`base/app.h`），由程序定义。`tools/check-deps.sh` 查。
- **第三方库不放进这个仓库**：由应用 vendored 并提供 target（`CMakeLists.txt` 开头）；单独构建时 `tools/fetch-deps.sh` 照 `deps.lock` 取 ycode 的 `third_party/`。libuv 必须带 `patches/libuv-1.53.0-ycode.patch`（`os/proc_win.c` 用 `uv_win_spawn_job`）。
- **名字一律 `yb_` / `YB_`**，include 写 `"base/…"`、`"os/…"`。
- **分层**：base 只依赖 libc（和 libuv）；text、syntax、media、diagram 只依赖 base（syntax 还可以用 text），不碰线程、不读文件；os 依赖 base。`tools/check-deps.sh` 查。
- **Winc 只能借鉴 `ad6d8bf`（2026-11-24，Apache-2.0）及之前的版本**，之后是 GPL，不看不抄。翻译来的文件开头写 `/* Translated from Winc (https://github.com/DEEIX-AI/Winc), crates/<路径>, Apache-2.0. */`，并更新 `NOTICE`。syntax 和 Winc 原版的差分（`tests/unit/test_syntax.c` 对 `tests/unit/data/syntax/expected.txt`）必须零差异；`src/syntax/lang_table.c` 是生成的（`tools/winc-syntax-langs.py <Winc>`），不手改。

## 约束（从 ycode 继承，评审逐条对照）

- 一切都有上限（队列、缓存、缓冲、外部输入），常量旁写明到上限时怎么办；没有上限的增长按 bug 处理。
- 热路径不 malloc；小分配失败 abort，大分配失败降级。
- 不阻塞：线程池的活经 `os/sched.h` 的车道；每个子进程有截止时间和取消路径（杀整个进程组）。
- 跨线程只传消息或交出所有权；共享可变状态只有少数几处，用锁保护并注明；持锁时不回调、不 I/O。
- 文字按字节截断不能切在字符中间：定长缓冲用 `yb_snprintf`，截断后还接内容用 `yb_utf8_cut` / `yb_utf8_ceil`。
- 写文件先写临时文件再改名（`yb_fs_write_atomic`），写盘一律经 `os/fs.h`。
- 借来的指针不跨过会释放它的地方。
- **所有解析外部输入的代码都有 fuzz target**（`tests/fuzz/`），能扛截断、超长、非 UTF-8、内嵌 NUL。

## 构建与测试

- `tools/check.sh`：依赖、构建（ASan/UBSan）、单元测试、规则、fuzz 种子、Windows 和 Linux 的交叉语法检查（Zig：`ZIG` 或 ycode 的 `tools/zig-*`）。推送前跑。
- 改到解析外部输入的代码后再跑 `tools/fuzz.sh 60`，崩溃输入放进 `tests/fuzz/corpus/<target>/`。
- 测试不碰用户的东西：测试程序的 `YB_APP` 是 `ybase`（`tests/unit/app.c`），环境变量是 `YBASE_*`。
- **改它的流程**：在应用的 `third_party/ybase` 里改、提交、推到 `main`，再在应用里提交新指针（说明写明 ybase 里改了什么）；接口变了写进 `CHANGELOG.md` 并升 `base/ybase.h` 的版本。用它的两个应用（ycode、YRemote）钉同一个提交（ycode 的 `tools/sub.sh sync`）。
