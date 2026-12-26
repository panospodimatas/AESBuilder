/* AESBuilder: a form's unit -- Form1.c beside Form1.xfm, the program's code for the form: its event handlers.
 * When the form designer names a handler, the unit gets its stub (if it has no such function yet) with the
 * event's parameters, and is shown with the caret in it, as C++Builder does.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "ab.h"
#include "xfmgen.h"
#include <Scintilla.h>

void code_unit_path(const char *xfm, char *out, size_t n)
{
    snprintf(out, n, "%s", xfm);
    if (ada_unit(xfm)) {
        ada_unit_path(xfm, 0, out, n);
        return;
    }
    char *dot = strrchr(out, '.');
    if (dot && dot > path_name(out))
        snprintf(dot, n - (size_t)(dot - out),
                 cpp_unit(xfm) ? ".cpp" : bas_unit(xfm) ? ".frm" : pas_unit(xfm) ? ".pas" : ".c");
}

/* a new unit's text */
int code_new_unit(const char *xfm, const char *form)
{
    if (cpp_unit(xfm))
        return cpp_new_unit(xfm, form);
    if (bas_unit(xfm))
        return bas_new_unit(xfm, form);
    if (pas_unit(xfm))
        return pas_new_unit(xfm, form);
    if (ada_unit(xfm))
        return ada_new_unit(xfm, form);
    char unit[AB_PATH], base[128];
    code_unit_path(xfm, unit, sizeof(unit));
    struct stat st;
    if (!stat(unit, &st))
        return 0;                           /* (there already: kept) */
    snprintf(base, sizeof(base), "%s", path_name(unit));
    *strrchr(base, '.') = 0;
    FILE *f = fopen(unit, "wb");
    if (!f)
        return -1;
    fprintf(f, "/* %s.c: the form %s's code -- its event handlers (AESBuilder adds each one the form designer\r\n"
               " * names; %s.h, made from %s.xfm at each build, has the form's components: %s.Button1...) */\r\n"
               "#include \"%s.h\"\r\n", base, form, base, base, form, base);
    return fclose(f) ? -1 : 0;
}

int code_add_handler(const char *xfm, const char *form, const char *event, const char *handler)
{
    char unit[AB_PATH], fn[200];
    code_unit_path(xfm, unit, sizeof(unit));
    if (code_new_unit(xfm, form))
        return -1;
    if (ab_project && project_add(ab_project, unit) >= 0) {
        project_save(ab_project);
        ab_update();
    }
    AxControl *code = editor_open(unit);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return -1;
    xfmgen_handler_name(form, handler, fn, sizeof(fn));
    const char *text = ax_text(code);
    char want[220];
    snprintf(want, sizeof(want), "%s(", fn);
    int made = 0;
    if (!strstr(text, want)) {
        const char *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
        size_t n = strlen(text);
        char stub[600];
        snprintf(stub, sizeof(stub), "%s%svoid %s%s%s{%s    %s}%s", n && text[n - 1] != '\n' ? nl : "", nl, fn,
                 xfmgen_params(event), nl, nl, nl, nl);
        ax_code_send(code, SCI_APPENDTEXT, strlen(stub), (intptr_t)stub);
        made = 1;
        text = ax_text(code);
    }
    /* the caret on the body's first line */
    const char *at = strstr(text, want);
    int line = 1;
    for (const char *p = text; p < at; p++)
        line += *p == '\n';
    editor_goto(unit, line + 2, 5);
    ab_trace("stub: %s %s in %s, line %d", fn, made ? "made" : "there", path_name(unit), line);
    return 0;
}
