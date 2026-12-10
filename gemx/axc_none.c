/* AESBuilder on GemX (B10a): TCodeEdit's system side until AESXCL has one for GemX (AES-X's A6g: Scintilla on
 * AESXCL, as GemX's Notepad).  axc_create's NULL is "no editor on this system" (ax_code_int.h): ax_code.c, built
 * into AESBuilder from the AES-X commit GemX's libaesxcl is, then answers every message with 0 -- the page is there,
 * empty; the rest of AESBuilder works.  This file goes when GemX's libaesxcl has ax_code.c and its system side.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stddef.h>
#include <stdint.h>
#include "ax_code_int.h"

void *axc_create(AxControl *c, int w, int h)
{
    (void)c, (void)w, (void)h;
    return NULL;
}

void axc_destroy(void *nh) { (void)nh; }

void axc_place(void *nh, short whandle, int shown, short x, short y, short w, short h)
{
    (void)nh, (void)whandle, (void)shown, (void)x, (void)y, (void)w, (void)h;
}

void axc_focus(void *nh, int on) { (void)nh, (void)on; }

intptr_t axc_send(void *nh, unsigned msg, uintptr_t wp, intptr_t lp)
{
    (void)nh, (void)msg, (void)wp, (void)lp;
    return 0;
}

void axc_look(struct axc_look *lk)
{
    lk->font = "monospace";
    lk->size100 = 1000;
    lk->fore = 0x000000, lk->back = 0xFFFFFF, lk->sel_fore = 0xFFFFFF, lk->sel_back = 0x804000;
    lk->margin_fore = 0x808080, lk->margin_back = 0xF0F0F0, lk->line_back = 0xF8F8F8;
    lk->high_contrast = 0;
}

int axc_eol(void) { return 2; }    /* SC_EOL_LF */

void axc_post(short whandle) { (void)whandle; }

/* Lexilla's (ax_code.c's language colouring): none without an editor */
void *CreateLexer(const char *name)
{
    (void)name;
    return NULL;
}
