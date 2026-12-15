/* AESBuilder: its settings (B14c) -- the editor's font and colour scheme, kept in AESBUILD.INF:
 *   Windows %APPDATA%\AESBuilder\AESBUILD.INF, GemX ~/.config/gemx/AESBUILD.INF (beside the theme's THEME.INF),
 *   TOS AESBUILD.INF beside AESBUILD.PRG; AESB_SETTINGS another file (the tests').
 * Lines "key = value", ";" or "#" a comment:
 *   editor.system = yes|no    GemX: the system's editor font and colours (THEME.INF's mono-font and colors)
 *   editor.font = NAME        a family; none: the theme's (Consolas, Fira Code, the 8x16)
 *   editor.size = POINTS      0: the theme's
 *   editor.colors = NAME      a colour scheme (NAME.colors, "night"); none: the theme's
 * A person's own schemes may sit beside the file (AES-X's ax_colors_add_dir).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "ab.h"

AbSettings ab_settings;
static char g_path[AB_PATH];

static void trim(char *s)
{
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = 0;
    char *b = s;
    while (isspace((unsigned char)*b))
        b++;
    if (b != s)
        memmove(s, b, strlen(b) + 1);
}

static void make_dir(const char *dir)
{
    _mkdir(dir);                            /* (port.h: mkdir on GemX and TOS) */
}

const char *settings_path(void)
{
    if (g_path[0])
        return g_path;
    const char *e = getenv("AESB_SETTINGS");
    if (e && *e) {
        snprintf(g_path, sizeof(g_path), "%s", e);
        return g_path;
    }
#if defined(_WIN32)
    const char *a = getenv("APPDATA");
    char dir[AB_PATH];
    snprintf(dir, sizeof(dir), "%s\\AESBuilder", a && *a ? a : proc_exe_dir());
    make_dir(dir);
    snprintf(g_path, sizeof(g_path), "%s\\AESBUILD.INF", dir);
#elif defined(__MINT__)
    snprintf(g_path, sizeof(g_path), "%s/AESBUILD.INF", proc_exe_dir());
#else
    const char *h = getenv("HOME");
    char dir[AB_PATH];
    snprintf(dir, sizeof(dir), "%s/.config", h && *h ? h : ".");
    make_dir(dir);
    snprintf(dir + strlen(dir), sizeof(dir) - strlen(dir), "/gemx");
    make_dir(dir);
    snprintf(g_path, sizeof(g_path), "%s/AESBUILD.INF", dir);
#endif
    return g_path;
}

void settings_defaults(AbSettings *s)
{
    memset(s, 0, sizeof(*s));
#if defined(__GEMX__)
    s->system = 1;                          /* (GemX: as the Desktop's Appearance says, until chosen here) */
#endif
}

int settings_set(AbSettings *s, const char *key, const char *value)
{
    if (!strcmp(key, "editor.system"))
        s->system = !_stricmp(value, "yes") || !strcmp(value, "1") || !_stricmp(value, "on");
    else if (!strcmp(key, "editor.font"))
        snprintf(s->font, sizeof(s->font), "%s", value);
    else if (!strcmp(key, "editor.size"))
        s->size = atoi(value) < 0 ? 0 : atoi(value) > 72 ? 72 : atoi(value);
    else if (!strcmp(key, "editor.colors"))
        snprintf(s->colors, sizeof(s->colors), "%s", value);
    else
        return -1;
    return 0;
}

void settings_load(void)
{
    settings_defaults(&ab_settings);
#ifdef AX_FDFIXEDPITCHONLY                  /* (AES-X B14a: NAME.colors beside AESBUILD.INF, searched first) */
    char dir[AB_PATH];
    snprintf(dir, sizeof(dir), "%s", settings_path());
    char *sl = strrchr(dir, AB_SEPC);
    if (sl) {
        *sl = 0;
        ax_colors_add_dir(dir);
    }
#endif
    FILE *f = fopen(settings_path(), "r");
    if (!f)
        return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        trim(line);
        if (!line[0] || line[0] == ';' || line[0] == '#')
            continue;
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = 0;
        trim(line);
        trim(eq + 1);
        settings_set(&ab_settings, line, eq + 1);
    }
    fclose(f);
}

int settings_save(void)
{
    FILE *f = fopen(settings_path(), "w");
    if (!f)
        return -1;
    fprintf(f, "; AESBuilder's settings (Tools > Options)\n");
#if defined(__GEMX__)
    fprintf(f, "editor.system = %s\n", ab_settings.system ? "yes" : "no");
#endif
    fprintf(f, "editor.font = %s\n", ab_settings.font);
    fprintf(f, "editor.size = %d\n", ab_settings.size);
    fprintf(f, "editor.colors = %s\n", ab_settings.colors);
    return fclose(f) ? -1 : 0;
}

/* the editor's look as the settings make it: the font and scheme to give a TCodeEdit (NULL, 0: the theme's) */
const char *settings_font(int *size)
{
    if (ab_settings.system) {
        *size = 0;
        return NULL;
    }
    *size = ab_settings.size;
    return ab_settings.font[0] ? ab_settings.font : NULL;
}

const char *settings_colors(void)
{
    return ab_settings.system || !ab_settings.colors[0] ? NULL : ab_settings.colors;
}
