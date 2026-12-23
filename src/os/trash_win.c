/* The Recycle Bin on Windows: the shell's IFileOperation, no confirmation or progress window. Where there is no bin (a
 * network drive, most removable ones, the bin turned off, a file larger than it) the shell deletes for good, and with
 * SHFileOperation it said nothing of it (2026-12-23, a file on a share: "done", and gone). So it is asked before each
 * item: PreDeleteItem's flags say whether it goes to the bin; one that would not stops the operation, and the item stays
 * where it is with the reason said. Explorer shows a file with /select. */
#define COBJMACROS
#include "os/trash.h"
#include "base/util.h"   /* yb_snprintf */
#include "os/win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#ifndef TSF_DELETE_RECYCLE_IF_POSSIBLE
#define TSF_DELETE_RECYCLE_IF_POSSIBLE 0x80
#endif
#ifndef FOFX_RECYCLEONDELETE
#define FOFX_RECYCLEONDELETE 0x00080000
#endif
#ifndef FOFX_EARLYFAILURE
#define FOFX_EARLYFAILURE 0x00100000
#endif

/* the operation's listener: one call long, on the stack of the thread that performs it (its references are not counted) */
typedef struct { IFileOperationProgressSink base; bool no_bin; HRESULT failed; } sink;
#define SINK IFileOperationProgressSink *me

static HRESULT STDMETHODCALLTYPE sk_query(SINK, REFIID id, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(id, &IID_IUnknown) && !IsEqualIID(id, &IID_IFileOperationProgressSink)) return E_NOINTERFACE;
    *out = me;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE sk_ref(SINK) { (void)me; return 1; }
static HRESULT STDMETHODCALLTYPE sk_ok(SINK) { (void)me; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_finish(SINK, HRESULT r) { (void)me; (void)r; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_pre_rename(SINK, DWORD f, IShellItem *i, LPCWSTR n) { (void)me; (void)f; (void)i; (void)n; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_post_rename(SINK, DWORD f, IShellItem *i, LPCWSTR n, HRESULT r, IShellItem *c) { (void)me; (void)f; (void)i; (void)n; (void)r; (void)c; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_pre_to(SINK, DWORD f, IShellItem *i, IShellItem *d, LPCWSTR n) { (void)me; (void)f; (void)i; (void)d; (void)n; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_post_to(SINK, DWORD f, IShellItem *i, IShellItem *d, LPCWSTR n, HRESULT r, IShellItem *c) { (void)me; (void)f; (void)i; (void)d; (void)n; (void)r; (void)c; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_pre_delete(SINK, DWORD flags, IShellItem *item) {
    (void)item;
    if (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) return S_OK;
    ((sink *)me)->no_bin = true;
    return E_ABORT;   /* (it would be deleted for good) */
}
static HRESULT STDMETHODCALLTYPE sk_post_delete(SINK, DWORD f, IShellItem *i, HRESULT r, IShellItem *made) {
    (void)f; (void)i; (void)made;
    if (FAILED(r) && SUCCEEDED(((sink *)me)->failed)) ((sink *)me)->failed = r;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sk_pre_new(SINK, DWORD f, IShellItem *d, LPCWSTR n) { (void)me; (void)f; (void)d; (void)n; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_post_new(SINK, DWORD f, IShellItem *d, LPCWSTR n, LPCWSTR t, DWORD a, HRESULT r, IShellItem *c) { (void)me; (void)f; (void)d; (void)n; (void)t; (void)a; (void)r; (void)c; return S_OK; }
static HRESULT STDMETHODCALLTYPE sk_progress(SINK, UINT total, UINT done) { (void)me; (void)total; (void)done; return S_OK; }

static IFileOperationProgressSinkVtbl SINK_CALLS = {
    sk_query, sk_ref, sk_ref, sk_ok, sk_finish, sk_pre_rename, sk_post_rename, sk_pre_to, sk_post_to, sk_pre_to, sk_post_to,
    sk_pre_delete, sk_post_delete, sk_pre_new, sk_post_new, sk_progress, sk_ok, sk_ok, sk_ok };

int yb_trash(const char *path, char *err, size_t cap) {
    int tr;
    if (yb_trash_test(path, err, cap, &tr)) return tr;   /* tests: their folder, never the user's trash */
    wchar_t *w = yb_wide(path);
    if (!w) return -1;
    for (wchar_t *p = w; *p; p++) if (*p == L'/') *p = L'\\';
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);   /* (a pool thread has none) */
    sink s = { { &SINK_CALLS }, false, S_OK };
    IFileOperation *op = NULL;
    IShellItem *item = NULL;
    BOOL aborted = FALSE;
    HRESULT r = CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOperation, (void **)&op);
    if (SUCCEEDED(r)) r = IFileOperation_SetOperationFlags(op, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);
    if (SUCCEEDED(r)) r = SHCreateItemFromParsingName(w, NULL, &IID_IShellItem, (void **)&item);
    if (SUCCEEDED(r)) r = IFileOperation_DeleteItem(op, item, &s.base);
    if (SUCCEEDED(r)) r = IFileOperation_PerformOperations(op);
    if (SUCCEEDED(r)) r = s.failed;
    if (SUCCEEDED(r) && SUCCEEDED(IFileOperation_GetAnyOperationsAborted(op, &aborted)) && aborted) r = E_ABORT;
    if (item) IShellItem_Release(item);
    if (op) IFileOperation_Release(op);
    if (SUCCEEDED(com)) CoUninitialize();
    free(w);
    if (s.no_bin) { if (err && cap) yb_snprintf(err, cap, "\x01" "core-trash-no-bin"); return -1; }   /* an id as YC_T makes them: os/ is below proto */
    if (SUCCEEDED(r)) return 0;
    if (err && cap) yb_snprintf(err, cap, "\x01" "core-trash-failed" "\x1f" "error 0x%08lx", (unsigned long)r);
    return -1;
}

void yb_reveal(const char *path) {
    char *arg = malloc(strlen(path) + 16);
    sprintf(arg, "/select,%s", path);
    for (char *p = arg; *p; p++) if (*p == '/') *p = '\\';
    wchar_t *w = yb_wide(arg);
    ShellExecuteW(NULL, L"open", L"explorer.exe", w, NULL, SW_SHOWNORMAL);
    free(w);
    free(arg);
}
