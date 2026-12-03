/* AESBuilder: a Language Server Protocol client for clangd -- JSON-RPC over its input and output, each message
 * after a Content-Length header.  Its output is read when lsp_next is asked (the IDE's timer), never waited for.
 * Until clangd has answered "initialize", what is sent waits.  Positions are UTF-8 bytes (clangd agrees to it).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef LSP_H
#define LSP_H

#include "json.h"

typedef struct Lsp Lsp;

Lsp *lsp_start(const char *cmdline, const char *root);     /* NULL: it could not be started */
void lsp_stop(Lsp *l);
int lsp_ready(const Lsp *l);                /* it has answered "initialize" */
int lsp_ended(const Lsp *l);
int lsp_request(Lsp *l, const char *method, const char *params);   /* params: JSON text; its id */
void lsp_notify(Lsp *l, const char *method, const char *params);
void lsp_respond(Lsp *l, int id, const char *result);     /* to a request of clangd's */
Json *lsp_next(Lsp *l);                     /* a message come (a response, a notification); NULL none now */

char *lsp_uri(const char *path);            /* C:\a b\x.c -> file:///C:/a%20b/x.c, malloc'd */
char *lsp_path(const char *uri);            /* and back */

#endif
