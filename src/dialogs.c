/* AESBuilder: its dialogs -- small modal AESXCL forms (Find, Go to line, New project, New file), GEM's alerts
 * (Save the changes?, errors) and the AES's file selector (the system's own on each shell).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "ab.h"
#include "aes.h"

/* ---- a modal form: labels and edit fields in rows, check boxes, OK and Cancel ---------------------------- */

struct dlg {
    AxControl *form;
    int y;
};

static void dlg_begin(struct dlg *d, const char *caption)
{
    d->form = ax_create(AX_FORM, NULL, "Dialog");
    ax_set_caption(d->form, caption);
    ax_set_border_style(d->form, AX_BSDIALOG);
    ax_set_form_position(d->form, AX_POMAINFORMCENTER);
    d->y = 16;
}

static AxControl *dlg_edit(struct dlg *d, const char *name, const char *label, const char *text)
{
    AxControl *l = ax_create(AX_LABEL, d->form, "Label");
    ax_set_caption(l, label);
    ax_set_bounds(l, 16, d->y + 4, 110, 20);
    AxControl *e = ax_create(AX_EDIT, d->form, name);
    ax_set_bounds(e, 130, d->y, 290, 24);
    ax_set_text(e, text ? text : "");
    ax_set_focus_control(l, e);
    d->y += 34;
    return e;
}

static AxControl *dlg_check(struct dlg *d, const char *name, const char *caption, int on)
{
    AxControl *c = ax_create(AX_CHECKBOX, d->form, name);
    ax_set_caption(c, caption);
    ax_set_bounds(c, 130, d->y, 290, 22);
    ax_set_checked(c, on);
    d->y += 28;
    return c;
}

static int dlg_run(struct dlg *d, AxControl *first)
{
    d->y += 8;
    AxControl *ok = ax_create(AX_BUTTON, d->form, "OK");
    ax_set_caption(ok, "OK");
    ax_set_bounds(ok, 236, d->y, 88, 28);
    ax_set_default(ok, 1);
    ax_set_modal_result(ok, AX_MROK);
    AxControl *cancel = ax_create(AX_BUTTON, d->form, "Cancel");
    ax_set_caption(cancel, "Cancel");
    ax_set_bounds(cancel, 332, d->y, 88, 28);
    ax_set_cancel(cancel, 1);
    ax_set_modal_result(cancel, AX_MRCANCEL);
    ax_set_client_size(d->form, 436, d->y + 44);
    if (first)
        ax_set_focus(first);
    return ax_show_modal(d->form) == AX_MROK;
}

int dlg_find(char *what, size_t n, int *flags)
{
    struct dlg d;
    dlg_begin(&d, "Find");
    AxControl *e = dlg_edit(&d, "FindText", "&Text to find:", what);
    AxControl *mc = dlg_check(&d, "MatchCase", "&Match case", (*flags & AX_FIND_CASE) != 0);
    AxControl *ww = dlg_check(&d, "WholeWord", "&Whole words only", (*flags & AX_FIND_WORD) != 0);
    AxControl *bk = dlg_check(&d, "Backwards", "&Backwards", (*flags & AX_FIND_BACK) != 0);
    int ok = dlg_run(&d, e);
    if (ok) {
        snprintf(what, n, "%s", ax_text(e));
        *flags = (ax_checked(mc) ? AX_FIND_CASE : 0) | (ax_checked(ww) ? AX_FIND_WORD : 0) |
                 (ax_checked(bk) ? AX_FIND_BACK : 0) | AX_FIND_WRAP;
    }
    ax_free(d.form);
    return ok && *what;
}

int dlg_goto(int *line)
{
    struct dlg d;
    char t[32];
    snprintf(t, sizeof(t), "%d", *line);
    dlg_begin(&d, "Go to Line Number");
    AxControl *e = dlg_edit(&d, "LineNumber", "&Line number:", t);
    int ok = dlg_run(&d, e);
    if (ok)
        *line = atoi(ax_text(e));
    ax_free(d.form);
    return ok && *line > 0;
}

/* the folder follows the name (base/NAME) until the folder is edited by hand */
static struct { AxControl *name, *folder; char base[AB_PATH], last[AB_PATH]; } np;

static void ProjectNameChange(AxControl *c, void *data)
{
    (void)c, (void)data;
    if (strcmp(ax_text(np.folder), np.last))    /* (one typed by hand: left as it is) */
        return;
    snprintf(np.last, sizeof(np.last), "%s" AB_SEP "%s", np.base, ax_text(np.name));
    ax_set_text(np.folder, np.last);
}

/* dir: in, the folder projects go in (the new one's is dir/name); out, the project's folder */
int dlg_new_project(char *dir, size_t ndir, char *name, size_t nname)
{
    struct dlg d;
    dlg_begin(&d, "New Project");
    snprintf(np.base, sizeof(np.base), "%s", dir);
    snprintf(np.last, sizeof(np.last), "%s" AB_SEP "%s", dir, name);
    AxControl *n = dlg_edit(&d, "ProjectName", "Project &name:", name);
    AxControl *f = dlg_edit(&d, "ProjectFolder", "&Folder:", np.last);
    np.name = n, np.folder = f;
    ax_on_change(n, ProjectNameChange, NULL);
    AxControl *note = ax_create(AX_LABEL, d.form, "Note");
    ax_set_caption(note, "The folder is made if it is not there, with a first form.");
    ax_set_bounds(note, 16, d.y, 404, 20);
    d.y += 26;
    int ok = dlg_run(&d, n);
    if (ok) {
        snprintf(name, nname, "%s", ax_text(n));
        snprintf(dir, ndir, "%s", ax_text(f));
    }
    ax_free(d.form);
    return ok && *name && *dir;
}

int dlg_new_file(char *name, size_t n)
{
    struct dlg d;
    dlg_begin(&d, "New File");
    AxControl *e = dlg_edit(&d, "FileName", "File &name:", name);
    int ok = dlg_run(&d, e);
    if (ok)
        snprintf(name, n, "%s", ax_text(e));
    ax_free(d.form);
    return ok && *name;
}

/* a list of strings (Items, Lines), one a line: the edited text (malloc'd), NULL cancelled */
char *dlg_strings(const char *title, const char *lines)
{
    struct dlg d;
    char cap[160];
    snprintf(cap, sizeof(cap), "String List Editor - %s", title);
    dlg_begin(&d, cap);
    AxControl *m = ax_create(AX_MEMO, d.form, "Lines");
    ax_set_bounds(m, 16, 16, 404, 220);
    ax_set_scroll_bars(m, AX_SSVERTICAL);
    ax_set_text(m, lines ? lines : "");
    d.y = 246;
    int ok = dlg_run(&d, m);
    char *out = ok ? _strdup(ax_text(m)) : NULL;
    ax_free(d.form);
    return out;
}

/* ---- GEM's alerts ----------------------------------------------------------------------------------------- */

/* text as an alert's lines: at most 5 of 40 characters, '|' between, no brackets */
static void alert_text(const char *s, char *out, size_t n)
{
    size_t k = 0;
    int lines = 1, col = 0;
    for (const char *p = s; *p && k + 2 < n; p++) {
        char ch = *p == '[' ? '(' : *p == ']' ? ')' : *p == '|' ? '/' : *p;
        if (col >= 40 || (ch == ' ' && col >= 30)) {
            if (lines == 5)
                break;
            out[k++] = '|';
            lines++;
            col = 0;
            if (ch == ' ')
                continue;
        }
        out[k++] = ch;
        col++;
    }
    out[k] = 0;
}

int dlg_ask_save(const char *name)
{
    char t[300], a[400];
    snprintf(t, sizeof(t), "Save the changes to %s?", name);
    alert_text(t, a, sizeof(a) - 60);
    char full[512];
    snprintf(full, sizeof(full), "[2][%s][Save|Don't save|Cancel]", a);
    int b = form_alert(1, full);
    ab_trace("ask save: %s -> %d", name, b);
    return b == 1 ? 1 : b == 2 ? 2 : 0;
}

void dlg_error(const char *fmt, ...)
{
    char t[600], a[400], full[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(t, sizeof(t), fmt, ap);
    va_end(ap);
    ab_trace("error: %s", t);
    if (getenv("AESB_SCRIPT"))
        return;                             /* (a test: no alert waits for a key) */
    alert_text(t, a, sizeof(a));
    snprintf(full, sizeof(full), "[3][%s][  OK  ]", a);
    form_alert(1, full);
}

/* ---- the file selector ------------------------------------------------------------------------------------ */

int dlg_pick(const char *label, const char *pattern, const char *dir, char *out, size_t n)
{
    char path[256], file[256] = "";
    snprintf(path, sizeof(path), "%s" AB_SEP "%s", dir && *dir ? dir : ".", pattern);
    short button = 0;
    fsel_exinput(path, file, &button, label);
    if (!button || !file[0])
        return 0;
    char *s = strrchr(path, AB_SEPC);
    if (s)
        *s = 0;
    snprintf(out, n, "%s" AB_SEP "%s", path, file);
    return 1;
}
