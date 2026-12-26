/* AESBuilder: code intelligence -- clangd for the open project's C and C++ files: their errors and warnings as
 * the text is typed (squiggles, the message under the mouse), completions (after two letters of a word, '.', '->',
 * Ctrl+Space), the parameters of the call being typed ('(' and ','), the definition of the word at the caret (F12).
 * Pascal and Basic have AES-X's gxlsp, Ada AdaCore's Ada Language Server.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef INTEL_H
#define INTEL_H

#include "ab.h"

void intel_project(const AbProject *p);     /* clangd for it (its compile_commands.json written first); NULL stopped */
void intel_retarget(const AbProject *p);    /* the project's active target changed: the server as that target's */
void intel_files(const AbProject *p);       /* files added or removed: gxlsp (Pascal, Basic), given them, again */
void intel_open(AxControl *code, const char *path);
void intel_close(AxControl *code);
void intel_saved(AxControl *code);
void intel_complete(void);                  /* the file shown, at its caret */
void intel_signature(void);
void intel_definition(void);
void intel_format(void);                    /* (Ada) the file shown, laid out anew */
void intel_written(const char *path);       /* (Ada) a file written that may not be open */
int intel_busy(void);                       /* (tests) clangd not ready, a request or a change not answered yet */
int intel_running(void);

#endif
