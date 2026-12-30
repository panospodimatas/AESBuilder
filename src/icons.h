/* AESBuilder: its pictures -- 16x16 icons drawn here in code (AESBuilder's own: lines, boxes and a small font),
 * one image list for the tool bar, the trees and the palette.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef ICONS_H
#define ICONS_H

#include "aesxcl.h"

enum {
    /* the tool bar */
    IC_NEW, IC_OPEN, IC_SAVE, IC_SAVEALL, IC_NEWFORM, IC_TOGGLE, IC_RUN, IC_PAUSE, IC_STOP, IC_BUILD,
    IC_BACK, IC_FORWARD, IC_ADDFILE, IC_REMOVEFILE, IC_STEPOVER, IC_STEPIN, IC_STEPOUT, IC_BREAKPOINT,
    /* the trees */
    IC_GROUP, IC_PROJECT, IC_FOLDER, IC_FILE_C, IC_FILE_H, IC_FILE_FORM, IC_FILE, IC_GEAR, IC_TARGET, IC_FORM,
    /* the components */
    IC_LABEL, IC_EDIT, IC_BUTTON, IC_MEMO, IC_CHECKBOX, IC_RADIO, IC_LISTBOX, IC_COMBOBOX, IC_SCROLLBAR,
    IC_GROUPBOX, IC_PANEL, IC_MAINMENU, IC_POPUPMENU, IC_CHECKLIST, IC_BEVEL, IC_LINE, IC_SPLITTER, IC_GRID, IC_PAINTBOX,
    IC_TIMER, IC_TRACKBAR, IC_PROGRESS, IC_UPDOWN, IC_PAGES, IC_TABSHEET, IC_STATUSBAR, IC_TREEVIEW, IC_LISTVIEW,
    IC_OPENDLG, IC_SAVEDLG, IC_CODEEDIT, IC_COMPONENT,
    /* gxPascal's units' (the data controls': the plain one's with a small database on it) */
    IC_BUTTONEDIT, IC_SEARCHBOX, IC_SPINEDIT, IC_LINKLABEL, IC_TRAY, IC_OPENPIC, IC_SAVEPIC, IC_PRINT, IC_PRINTSETUP,
    IC_DATASOURCE, IC_DBGRID, IC_DBNAV, IC_DBTEXT, IC_DBEDIT, IC_DBMEMO, IC_DBIMAGE, IC_DBLIST, IC_DBCOMBO, IC_DBCHECK,
    IC_DBRADIO, IC_DBLOOKLIST, IC_DBLOOKCOMBO,
    /* the panes' little ones */
    IC_PIN, IC_CLOSE, IC_SEARCH,
    IC_COUNT
};

AxControl *icons_list(AxControl *form);     /* the image list (made once, on that form) */
int icon_of_class(const char *cls);
void icon_pixels(int id, uint32_t px[256]); /* 0xAARRGGBB */

#endif
