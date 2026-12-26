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

/* ---- Tools > Options (B14c): the editor's font and colour scheme, a preview; OK keeps them (AESBUILD.INF) -------- */

/* the schemes (AES-X B14a: ax_colors_list, their file names; until then the built-ins' names) */
#ifndef AX_FDFIXEDPITCHONLY
static const char *const k_schemes[] = { "theme", "paper", "night", "atari", "phosphor", "amber", "high-contrast", NULL };
#endif

static struct {
    AxControl *form, *system, *font, *fontbtn, *colors, *preview;
    AbSettings s;
    const char *names[64];                  /* the colours list's schemes by their items (0: the theme's) */
} op;

static void options_show(void)
{
    char t[96];
    if (op.s.font[0] && op.s.size)
        snprintf(t, sizeof(t), "%s, %d", op.s.font, op.s.size);
    else if (op.s.font[0])
        snprintf(t, sizeof(t), "%s", op.s.font);
    else
        snprintf(t, sizeof(t), "The theme's");
    ax_set_caption(op.font, t);
    int custom = !op.s.system;
    ax_set_enabled(op.fontbtn, custom);
    ax_set_enabled(op.colors, custom);
    AbSettings keep = ab_settings;          /* the preview styled as the choices stand */
    ab_settings = op.s;
    editor_style(op.preview);
    ab_settings = keep;
}

static void OptionsFont(AxControl *c, void *data)
{
    (void)c; (void)data;
    AxControl *fd = ax_create(AX_FONTDIALOG, op.form, "FontDialog1");
    ax_set_font(fd, op.s.font[0] ? op.s.font : NULL, op.s.size, 0);
#ifdef AX_FDFIXEDPITCHONLY
    ax_set_options(fd, AX_FDFIXEDPITCHONLY);    /* (AES-X B14a: monospace families only) */
#endif
    if (ax_execute(fd)) {
        snprintf(op.s.font, sizeof(op.s.font), "%s", ax_font_name(fd) ? ax_font_name(fd) : "");
        op.s.size = ax_font_size(fd);
        options_show();
    }
    ax_free(fd);
}

static void OptionsColors(AxControl *c, void *data)
{
    (void)data;
    int i = ax_item_index(c);
    snprintf(op.s.colors, sizeof(op.s.colors), "%s", i <= 0 || i >= 64 || !op.names[i] ? "" : op.names[i]);
    options_show();
}

static void OptionsSystem(AxControl *c, void *data)
{
    (void)data;
    op.s.system = ax_checked(c);
    options_show();
}

#ifdef _WIN32
static void OptionsCompilers(AxControl *c, void *data)
{
    (void)c, (void)data;
    dlg_packages();
}
#endif

int dlg_options(void)
{
    struct dlg d;
    dlg_begin(&d, "Options");
    op.form = d.form;
    op.s = ab_settings;
    AxControl *h = ax_create(AX_LABEL, d.form, "EditorHeading");
    ax_set_caption(h, "Editor");
    ax_set_bounds(h, 16, d.y, 400, 20);
    d.y += 28;
#if defined(__GEMX__)
    op.system = dlg_check(&d, "SystemLook", "&As the system's (Desktop > Appearance)", op.s.system);
    ax_on_click(op.system, OptionsSystem, NULL);
#else
    op.system = NULL;
    op.s.system = 0;
#endif
    AxControl *l = ax_create(AX_LABEL, d.form, "FontLabel");
    ax_set_caption(l, "Font:");
    ax_set_bounds(l, 16, d.y + 4, 110, 20);
    op.font = ax_create(AX_LABEL, d.form, "FontName");
    ax_set_bounds(op.font, 130, d.y + 4, 190, 20);
    op.fontbtn = ax_create(AX_BUTTON, d.form, "ChooseFont");
    ax_set_caption(op.fontbtn, "&Font...");
    ax_set_bounds(op.fontbtn, 332, d.y, 88, 26);
    ax_on_click(op.fontbtn, OptionsFont, NULL);
    d.y += 34;
    l = ax_create(AX_LABEL, d.form, "ColorsLabel");
    ax_set_caption(l, "&Colours:");
    ax_set_bounds(l, 16, d.y + 4, 110, 20);
    op.colors = ax_create(AX_COMBOBOX, d.form, "Colors");
    ax_set_style(op.colors, AX_CSDROPDOWNLIST);
    ax_set_bounds(op.colors, 130, d.y, 290, 24);
    ax_set_focus_control(l, op.colors);
    ax_items_add(op.colors, "The theme's");
    int at = 0;
#ifdef AX_FDFIXEDPITCHONLY
    const char *const *names = ax_colors_list();
#else
    const char *const *names = k_schemes;
#endif
    int n = 0;
    for (int i = 0; names && names[i]; i++) {
        if (!_stricmp(names[i], "theme") || n >= 63)  /* (the empty one: "The theme's" already) */
            continue;
#ifdef AX_FDFIXEDPITCHONLY
        ax_items_add(op.colors, ax_colors_label(names[i]));
#else
        ax_items_add(op.colors, names[i]);
#endif
        op.names[++n] = names[i];
        if (!_stricmp(names[i], op.s.colors))
            at = n;
    }
    ax_set_item_index(op.colors, at);
    ax_on_select(op.colors, OptionsColors, NULL);
    d.y += 34;
    op.preview = ax_create(AX_CODEEDIT, d.form, "Preview");
    ax_set_bounds(op.preview, 16, d.y, 404, 132);
    ax_code_set_language(op.preview, AX_LANG_C);
    ax_set_text(op.preview,
                "#include <stdio.h>\n"
                "\n"
                "/* a comment */\n"
                "int main(void)\n"
                "{\n"
                "    const char *s = \"Hello\";\n"
                "    return printf(\"%s %d\\n\", s, 42) < 0;\n"
                "}\n");
    ax_set_read_only(op.preview, 1);
    d.y += 140;
    options_show();
#ifdef _WIN32
    AxControl *cb = ax_create(AX_BUTTON, d.form, "Compilers");  /* (beside OK) */
    ax_set_caption(cb, "Co&mpilers...");
    ax_set_bounds(cb, 16, d.y + 8, 120, 28);
    ax_on_click(cb, OptionsCompilers, NULL);
#endif
    int ok = dlg_run(&d, op.colors);       /* (Enter: OK, the default button) */
    if (ok) {
        ab_settings = op.s;
        if (settings_save())
            dlg_error("The settings could not be kept in %s.", settings_path());
    }
    ax_free(d.form);
    return ok;
}
