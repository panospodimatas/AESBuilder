/* AESBuilder: a Debug Adapter Protocol client for lldb-dap -- requests, responses and events, each JSON after a
 * Content-Length header, over lldb-dap's input and output; read from the IDE's timer, never waited for.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef DAP_H
#define DAP_H

#include "json.h"

typedef struct Dap Dap;

Dap *dap_start(const char *cmdline, const char *dir);      /* NULL: it could not be started */
void dap_stop(Dap *d);                      /* its input closed; ended if it lingers */
int dap_ended(const Dap *d);
int dap_request(Dap *d, const char *command, const char *arguments);   /* arguments: JSON text or NULL; its seq */
Json *dap_next(Dap *d);                     /* a message come (a response, an event); NULL none now */

#endif
