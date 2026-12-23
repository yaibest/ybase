/* This machine's id (daemon.h yb_machine_id). */
#include "os/daemon.h"
#include "base/util.h"
#include "os/fs.h"
#include <uv.h>
#include <stdlib.h>
#include <string.h>

static bool hex32(const char *s, size_t n) {
    if (n < 32) return false;
    for (int i = 0; i < 32; i++) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return false;
    return true;
}

/* Processes that start together make it together (ycode's SSH bridge and the core it starts, 2026-12-23: each made one
 * and told its own): whoever creates the file is right, the others read what is in it. The file is there before its 32
 * bytes are, so they look again for a moment; one still not an id after that (cut off, or edited) is replaced */
void yb_file_id(const char *path, char id[33]) {
    unsigned char r[16];
    char mine[40];
    if (uv_random(NULL, NULL, r, sizeof r, 0, NULL) != 0) memset(r, 0, sizeof r);
    for (int i = 0; i < 16; i++) yb_snprintf(mine + i * 2, 3, "%02x", r[i]);
    for (int tries = 0; tries < 20; tries++) {
        size_t n = 0;
        char *text = yb_fs_read(path, 64, &n);
        bool good = text && hex32(text, n);
        if (good) { memcpy(id, text, 32); id[32] = 0; }
        free(text);
        if (good) return;
        uv_fs_t req;
        int fd = uv_fs_open(NULL, &req, path, UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_EXCL, YB_FS_FILE_PRIVATE, NULL);
        uv_fs_req_cleanup(&req);
        if (fd >= 0) {
            uv_buf_t b = uv_buf_init(mine, 32);
            int w = uv_fs_write(NULL, &req, fd, &b, 1, 0, NULL);
            uv_fs_req_cleanup(&req);
            uv_fs_close(NULL, &req, fd, NULL);
            uv_fs_req_cleanup(&req);
            memcpy(id, mine, 33);
            if (w == 32) return;
            break;
        }
        if (fd != UV_EEXIST) break;   /* a folder that cannot be written: an id for this run */
        uv_sleep(10);
    }
    memcpy(id, mine, 33);
    yb_fs_write_atomic(path, id, 32, YB_FS_FILE_PRIVATE, NULL);
}

const char *yb_machine_id(void) {
    static char id[33];
    if (id[0]) return id;
    char *dir = yb_data_dir(), *path = yb_printf("%s/machine.id", dir);
    yb_fs_mkdirs(dir, YB_FS_SHARED, NULL);
    yb_file_id(path, id);
    free(path); free(dir);
    return id;
}
