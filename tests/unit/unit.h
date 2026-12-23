/* A tiny test harness: CHECK counts failures, the suites live in test_*.c. */
#ifndef YC_UNIT_H
#define YC_UNIT_H
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32   /* POSIX's time calls under the Windows CRT's names */
#define timegm _mkgmtime
static inline struct tm *unit_gmtime_r(const time_t *t, struct tm *out) { return gmtime_s(out, t) ? NULL : out; }
#define gmtime_r unit_gmtime_r
#endif

/* An environment variable set or removed for a test, on every platform (Windows has no setenv; tools/check-deps.sh
 * keeps the tests to these). A time zone is written the POSIX way ("CST-8"): the Windows CRT reads no IANA names
 * ("Asia/Shanghai" is UTC there); unit_tzset after changing TZ */
static inline void unit_setenv(const char *name, const char *value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}
static inline void unit_unsetenv(const char *name) {
#ifdef _WIN32
    _putenv_s(name, "");
#else
    unsetenv(name);
#endif
}
static inline void unit_tzset(void) {
#ifdef _WIN32
    _tzset();
#else
    tzset();
#endif
}

extern int unit_checks, unit_failures;

/* a fresh folder under the temporary directory, "<tmp>/<prefix>-XXXXXX" made (main.c); NULL when it fails. And one
 * removed with what is in it */
char *unit_tmpdir(char *buf, size_t cap, const char *prefix);
void unit_rmtree(const char *dir);
#define CHECK(cond) do { unit_checks++; if (!(cond)) { unit_failures++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

void test_regex(void);
void test_synlang(void);
void test_syntax(void);
void test_text(void);
void test_fuzzy(void);
void test_search(void);
void test_indent(void);
void test_rx(void);
void test_symbols(void);
void test_definition(void);
void test_scopes(void);
void test_search_replace(void);
void test_search_paths(void);
void test_search_spec(void);
void test_proc(void);
void test_pty(void);
void test_version(void);
void test_unxz(void);
void test_cron(void);
void test_autostart(void);
void test_conflict(void);
void test_gitpath(void);
void test_envfile(void);
void test_utf8cut(void);
void test_csv(void);
void test_mdedit(void);
void test_mdhtml(void);
void test_proc_speed(void);
void test_fs(void);
void test_path_user(void);
void test_cmdshim(void);
void test_suggest(void);
void test_editing(void);
void test_media(void);
void test_mindmap(void);
void test_mermaid(void);
void test_sched(void);   /* last: it shuts the lanes down */

void test_docsync(void);

#endif
