/* The core's WebSocket connections (docs/design/os/network.md N9), over os/wss.h: the same host rules as net.h's
 * requests, done once for every way:
 *   - wss; ws only to this computer, or to a private network's address when allowed (a name: not, for ws);
 *     headers without line breaks; the proxy by N6
 *   - YB_WS_MAX connections at once (more: BUSY); open within connect_ms (TIMEOUT); idle_ms with no message from
 *     the other side: closed (TIMEOUT); a message past max_message: TOO_LARGE; a close not answered in
 *     YB_WS_CLOSE_MS: dropped
 *   - messages that came but were not yet handed on, at most YB_WS_BACKLOG bytes a connection: past it, closed
 *     (TOO_LARGE: the loop fell that far behind)
 *   - a line on stderr when one ends badly (YCODE_TRACE_NET=1: every one): host, path without its query, code, how
 *     it ended, ms, messages and bytes each way, the way. No header is written.
 * All on the loop: calls and callbacks. */
#ifndef YB_WS_H
#define YB_WS_H

#include "os/wss.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <uv.h>

#define YB_WS_MAX 16                   /* connections at once */
#define YB_WS_MESSAGE_MAX (1u << 20)   /* a message's bytes, unless asked for less (at most 16 MB) */
#define YB_WS_BACKLOG (8u << 20)       /* a connection's messages waiting for the loop */
#define YB_WS_CLOSE_MS 5000            /* our close frame answered within this, or the connection is dropped */

typedef struct {
    const char *url;
    const yb_http_header *headers;     /* copied */
    int nheaders;
    uint64_t owner;                    /* yb_ws_cancel_owner by it */
    int connect_ms;                    /* 0: 30 s */
    int idle_ms;                       /* 0: none */
    size_t max_message;                /* 0: YB_WS_MESSAGE_MAX */
    bool allow_lan;                    /* ws to a private network's address */
    const char *proxy;                 /* NULL: N6's choice; "": none; else that one */
    const yb_wss_impl *impl;           /* NULL: yb_wss_native() */
} yb_ws_req;

typedef struct {
    int err;                           /* YC_NET_* (OK: closed by agreement) */
    int code;                          /* the close code (1006: none came) */
    const char *reason;                /* the other side's reason, NULL none */
    const char *why;                   /* the outside words, or a YC_T id; NULL none */
    double ms;
} yb_ws_end;

typedef struct {
    void (*on_open)(void *u, uint64_t id);                                         /* optional */
    void (*on_message)(void *u, uint64_t id, const char *p, size_t n, bool binary);
    void (*on_closed)(void *u, uint64_t id, const yb_ws_end *e);                  /* exactly once, unless cancelled */
} yb_ws_cb;

void yb_ws_setup(uv_loop_t *loop);
uint64_t yb_ws_open(const yb_ws_req *r, const yb_ws_cb *cb, void *u);   /* its id (never 0); every end comes to on_closed */
bool yb_ws_send(uint64_t id, const void *data, size_t n, bool binary);  /* false: not open, closing, or its queue full */
void yb_ws_close(uint64_t id, int code, const char *reason);            /* a close frame; on_closed when answered */
void yb_ws_cancel(uint64_t id);                                         /* dropped; no callback after this */
void yb_ws_cancel_owner(uint64_t owner);
bool yb_ws_available(void);                                             /* false: no way on this platform (Linux, for now) */
void yb_ws_shutdown(void);

typedef struct {
    unsigned long opened, ended_ok, ended_bad, msgs_in, msgs_out, sends_refused;
    unsigned long long bytes_in, bytes_out;
    int open;
} yb_ws_stats;
void yb_ws_get_stats(yb_ws_stats *out);

#endif
