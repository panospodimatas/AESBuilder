/* AESBuilder: the target platforms (B9) -- what a project is built for.  Windows 64-bit is AESBuilder's own (the
 * SDK's aesxcl-cc, as always); every other one is a file targets\NAME.ini beside aesbuilder.exe ("key = value"
 * lines, as a project's) with its folder targets\NAME\ (its AESXCL, its sysroot ...):
 *     title = GemX x64
 *     kind = elf                  elf: clang and ld.lld; web: a page, by AES-X's web\aesxcl-cc.py
 *     triple = x86_64-linux-musl
 *     cc = "${llvm}\bin\clang.exe"
 *     cflags = --target=${triple} --sysroot="${here}\sysroot" ...
 *     needs = ${here}\lib\libaesxcl.so; ${here}\sysroot\usr\lib\crt1.o      (what must be there: else "not installed")
 * and for a forms program (AESXCL): guicflags, guilibs (added to the build), guineeds (what must be there: else
 * "AESXCL is not there"), guifiles (copied beside the program by a build and sent with it by Run: Linux's and
 * FreeBSD's libaesxcl.so, found by rpath $ORIGIN, and fonts\); pascal (gxPascal's {$IFDEF} names for it).
 * A compiler other than clang (Atari TOS's GCC): nocolor (its "no colours" option; else -fno-color-diagnostics),
 * consolesuffix (a console program's, when not suffix's: TOS's .TOS beside a GEM program's .PRG; gxsuffix a Basic or
 * Pascal one's, TOS's .PRG for all), cxx empty (no C++
 * for it: C++ projects refused); runlocal (Run: that command on this PC with the program -- run.c).
 * A value's ${key} is another key's value, or: here (the target's folder), targets (their folder), llvm, sdk,
 * llvmall (llvm-all beside AESBuilder: LLVM with RISC-V, which llvm-mingw has not; AESB_LLVMALL names another;
 * GemX's: llvm's),
 * python (the bundle's python\python.exe, else py), name (the target's), system (Windows's folder).  No path of the
 * machine AESBuilder was built on is in them: AESBuilder's folder is the only root (AESB_TARGETS names another, for
 * a build tree).
 * A machine to run on (B9f) is a file targets\NAME.remote beside it, read after NAME.ini (its keys win):
 *     host = 192.168.1.20        user = pi        port = 22        key = C:\Users\me\.ssh\id_ed25519
 *     dir = aesbuilder           (the remote folder, from its home)      display = :0   (X11, a forms program's)
 *     ssh = ..., scp = ...       (Windows's OpenSSH by default: ${system}\System32\OpenSSH\ssh.exe)
 *     options = -o ...           (more of ssh's and scp's)               guirun = ...   (a forms program run under it)
 *     vm = ..., vmstop = ...     (a machine on this PC: started before Run if it is not up, stopped as AESBuilder
 *                                 ends -- targets\gemx-vm.py, GemX in QEMU; see targets\gemx-x64.remote.example)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif
#include "ab.h"

#define MAXT 32
#define MAXK 48

struct target {
    AbTarget t;
    char *key[MAXK], *val[MAXK];
    int nk;
};

static struct target T[MAXT];
static int nt = -1;
static char g_dir[AB_PATH];

static char *trim(char *s)
{
    while (isspace((unsigned char)*s))
        s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = 0;
    return s;
}

static int exists(const char *p)
{
    struct stat st;
    return !stat(p, &st);
}

const char *target_dir(void)
{
    if (!g_dir[0]) {
        const char *e = getenv("AESB_TARGETS");
        if (e && *e)
            snprintf(g_dir, sizeof(g_dir), "%s", e);
        else
            snprintf(g_dir, sizeof(g_dir), "%s" AB_SEP "targets", proc_exe_dir());
#ifndef _WIN32
        if (!(e && *e) && !exists(g_dir))   /* (an installed AESBuilder.axf: the system's kits, B10d) */
            snprintf(g_dir, sizeof(g_dir), "%s", AB_SYS_TARGETS);
#endif
    }
    return g_dir;
}

/* where a person's machines to run on are, NAME.remote: beside the target files on Windows; on GemX, where the target
 * files are the system's (read-only), the person's ~/Developer/Targets (read after the targets folder's) */
const char *remote_dir(void)
{
#ifdef _WIN32
    return target_dir();
#else
    static char d[AB_PATH];
    if (!d[0]) {
        const char *h = getenv(AB_HOME);
        snprintf(d, sizeof(d), "%s" AB_SEP AB_PROJECTS AB_SEP "Targets", h && *h ? h : "/tmp");
    }
    return d;
#endif
}

static void load_keys(struct target *x, FILE *f)
{
    char line[4096];
    while (fgets(line, sizeof(line), f)) {
        char *s = trim(line);
        if (!*s || *s == ';' || *s == '#')
            continue;
        char *eq = strchr(s, '=');
        if (!eq)
            continue;
        *eq = 0;
        char *k = trim(s), *v = trim(eq + 1);
        if (!strcmp(k, "title"))
            snprintf(x->t.title, sizeof(x->t.title), "%s", v);
        else if (!strcmp(k, "kind"))
            snprintf(x->t.kind, sizeof(x->t.kind), "%s", v);
        if (x->nk < MAXK) {
            x->key[x->nk] = _strdup(k);
            x->val[x->nk++] = _strdup(v);
        }
    }
}

static void load_one(const char *file, const char *name)
{
    if (nt >= MAXT)
        return;
    FILE *f = fopen(file, "rb");
    if (!f)
        return;
    struct target *x = &T[nt++];
    memset(x, 0, sizeof(*x));
    snprintf(x->t.name, sizeof(x->t.name), "%s", name);
    snprintf(x->t.title, sizeof(x->t.title), "%s", name);
    snprintf(x->t.kind, sizeof(x->t.kind), "elf");
    load_keys(x, f);
    fclose(f);
    char remote[AB_PATH];                   /* (the machine to run on, this PC's own: B9f) */
    snprintf(remote, sizeof(remote), "%s" AB_SEP "%s.remote", target_dir(), name);
    if ((f = fopen(remote, "rb")) != NULL) {
        load_keys(x, f);
        fclose(f);
    }
    if (strcmp(remote_dir(), target_dir())) {   /* (GemX: the person's own, after) */
        snprintf(remote, sizeof(remote), "%s" AB_SEP "%s.remote", remote_dir(), name);
        if ((f = fopen(remote, "rb")) != NULL) {
            load_keys(x, f);
            fclose(f);
        }
    }
}

/* the targets: Windows 64-bit first (AESBuilder's own), then each targets\*.ini by name */
static void load(void)
{
    if (nt >= 0)
        return;
    nt = 0;
    struct target *w = &T[nt++];
    memset(w, 0, sizeof(*w));
    snprintf(w->t.name, sizeof(w->t.name), "%s", AB_NATIVE_NAME);
    snprintf(w->t.title, sizeof(w->t.title), "%s", AB_NATIVE_TITLE);
    snprintf(w->t.kind, sizeof(w->t.kind), "windows");
    char pat[AB_PATH];
    snprintf(pat, sizeof(pat), "%s" AB_SEP "*.ini", target_dir());
    char names[MAXT][64];
    int n = 0;
#ifdef _WIN32
    struct _finddata_t fd;
    intptr_t h = _findfirst(pat, &fd);
    for (int ok = h != -1; ok && n < MAXT; ok = !_findnext(h, &fd)) {
        snprintf(names[n], sizeof(names[n]), "%s", fd.name);
        *strrchr(names[n], '.') = 0;
        n++;
    }
    if (h != -1)
        _findclose(h);
#else
    DIR *d = opendir(target_dir());
    for (struct dirent *e; d && (e = readdir(d)) != NULL && n < MAXT;) {
        const char *dot = strrchr(e->d_name, '.');
        if (!dot || _stricmp(dot, ".ini") || dot - e->d_name >= (int)sizeof(names[0]))
            continue;
        snprintf(names[n], sizeof(names[n]), "%.*s", (int)(dot - e->d_name), e->d_name);
        n++;
    }
    if (d)
        closedir(d);
#endif
    qsort(names, (size_t)n, sizeof(names[0]), (int (*)(const void *, const void *))_stricmp);
    for (int i = 0; i < n; i++) {
        char file[AB_PATH];
        snprintf(file, sizeof(file), "%s" AB_SEP "%s.ini", target_dir(), names[i]);
        load_one(file, names[i]);
    }
}

int target_count(void)
{
    load();
    return nt;
}

const AbTarget *target_at(int i)
{
    load();
    return i >= 0 && i < nt ? &T[i].t : NULL;
}

const AbTarget *target_find(const char *name)
{
    load();
    for (int i = 0; i < nt; i++)
        if (!_stricmp(T[i].t.name, name))
            return &T[i].t;
    return NULL;
}

static const struct target *of(const AbTarget *t)
{
    return (const struct target *)t;        /* (AbTarget is a target's first member) */
}

static const char *raw(const struct target *x, const char *key)
{
    for (int i = x->nk - 1; i >= 0; i--)    /* (the last wins: a .remote's over the .ini's) */
        if (!strcmp(x->key[i], key))
            return x->val[i];
    return NULL;
}

static void expand(const struct target *x, const char *in, char *out, size_t n, int depth)
{
    size_t k = 0;
    for (const char *p = in; *p && k + 1 < n;) {
        const char *e;
        if (p[0] == '$' && p[1] == '{' && (e = strchr(p + 2, '}')) != NULL) {
            char name[64], v[AB_PATH * 2] = "";
            snprintf(name, sizeof(name), "%.*s", (int)(e - p - 2), p + 2);
            const char *r = raw(x, name);
            if (r && depth < 8)
                expand(x, r, v, sizeof(v), depth + 1);
            else if (!strcmp(name, "here"))
                snprintf(v, sizeof(v), "%s" AB_SEP "%s", target_dir(), x->t.name);
            else if (!strcmp(name, "targets"))
                snprintf(v, sizeof(v), "%s", target_dir());
            else if (!strcmp(name, "llvm"))
                snprintf(v, sizeof(v), "%s", ab_llvm());
            else if (!strcmp(name, "llvmall")) {
                const char *la = getenv("AESB_LLVMALL");
                if (la && *la)
                    snprintf(v, sizeof(v), "%s", la);
                else
#ifdef _WIN32
                    snprintf(v, sizeof(v), "%s" AB_SEP "llvm-all", proc_exe_dir());
#else                                       /* (GemX's: its own clang, RISC-V in it) */
                    snprintf(v, sizeof(v), "%s", ab_llvm());
#endif
            }
            else if (!strcmp(name, "sdk"))
                snprintf(v, sizeof(v), "%s", build_sdk());
            else if (!strcmp(name, "name"))
                snprintf(v, sizeof(v), "%s", x->t.name);
            else if (!strcmp(name, "system")) {
                const char *sr = getenv("SystemRoot");
                snprintf(v, sizeof(v), "%s", sr ? sr : "C:\\Windows");
            }
            else if (!strcmp(name, "python")) {
                snprintf(v, sizeof(v), "%s" AB_SEP "python" AB_SEP "python.exe", proc_exe_dir());
                if (!exists(v))
                    snprintf(v, sizeof(v), "%s", AB_SEPC == '/' ? "python3" : "py");
            }
            k += (size_t)snprintf(out + k, n - k, "%s", v);
            p = e + 1;
        } else {
            out[k++] = *p++;
        }
    }
    out[k < n ? k : n - 1] = 0;
}

const char *target_get(const AbTarget *t, const char *key, char *out, size_t n)
{
    const struct target *x = of(t);
    const char *r = raw(x, key);
    if (!r) {
        out[0] = 0;
        return out;
    }
    expand(x, r, out, n, 0);
    return out;
}

int target_installed(const AbTarget *t, char *missing, size_t n)
{
    if (missing && n)
        missing[0] = 0;
    if (!strcmp(t->kind, "windows"))
        return 1;
    char needs[AB_PATH * 4];
    target_get(t, "needs", needs, sizeof(needs));
    if (!needs[0]) {                        /* (a target with nothing to check is only planned) */
        if (missing)
            snprintf(missing, n, "this target is not made yet");
        return 0;
    }
    char part[AB_PATH];                     /* (packages.c: its files not all there yet) */
    snprintf(part, sizeof(part), "%s" AB_SEP "%s.part", target_dir(), t->name);
    if (exists(part)) {
        if (missing)
            snprintf(missing, n, "the end of its installation");
        return 0;
    }
    return target_has(t, "needs", missing, n);
}

int target_has(const AbTarget *t, const char *key, char *missing, size_t n)
{
    if (missing && n)
        missing[0] = 0;
    char needs[AB_PATH * 4];
    target_get(t, key, needs, sizeof(needs));
    if (!needs[0]) {                        /* (guineeds: none, so AESXCL is not there for it yet) */
        if (missing)
            snprintf(missing, n, "nothing for it yet");
        return 0;
    }
    char *save = NULL;
    for (char *s = strtok_s(needs, ";", &save); s; s = strtok_s(NULL, ";", &save)) {
        s = trim(s);
        if (*s == '"') {
            s++;
            char *q = strchr(s, '"');
            if (q)
                *q = 0;
        }
        if (*s && !exists(s)) {
            if (missing)
                snprintf(missing, n, "%s", s);
            return 0;
        }
    }
    return 1;
}
