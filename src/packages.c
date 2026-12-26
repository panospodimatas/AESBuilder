/* AESBuilder: the compilers for other systems, downloaded and installed (Tools > Options > Compilers).  AESBuilder
 * comes with its own system's compilers; each other system's files, for every language, are a zip on AES-X's GitHub
 * releases, made by tools\make-packages.py.  packages.txt there lists them:
 *     format = 1
 *     [linux-x64]
 *     title = Linux x64          version = 2026.12.26       file = linux-x64-2026.12.26.zip
 *     size = BYTES               unpacked = BYTES           sha256 = HEX
 *     needs = llvm-all           (shared packages, installed first when they are not there)
 * (one key a line).  A package is fetched by Windows's curl into targets\.download (what is there already is kept: a
 * stopped download goes on), its SHA-256 checked against the list, unpacked over AESBuilder's folder by Windows's tar.
 * targets\NAME.part is there while it is unpacked: a target with one is "not installed" (target.c).  targets\NAME.pkg
 * keeps the version installed.
 * It goes on while the window is closed; AESB_PACKAGES names another place to download from (http only for this PC's
 * own server: the tests').  Windows only: on GemX the kits are the system's.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <sys/stat.h>
#include "ab.h"

#ifdef _WIN32
#include <direct.h>

#define PACKAGES_URL "https://github.com/panospodimatas/AES-X/releases/download/kits-1/"
#define MAXP 48

typedef struct {
    char name[64], title[64], version[32], file[128], sha[65], needs[128];
    long long size, unpacked;
    int queued;
} Pkg;

static Pkg P[MAXP];
static int np;
static enum { IDLE, LIST, GET, CHECK, UNPACK } g_state;
static int g_at, g_done, g_again;           /* the package worked on; installed since the start; its second try */
static AbProc *g_proc;
static char g_log[1024];
static FILE *g_hash;
static long long g_hashed;
static char g_status[600];
static AxControl *g_timer;
static struct { AxControl *form, *list, *sum, *bar, *status, *status2, *install, *stop; int row[MAXP], n; } v;

/* ---- SHA-256 ------------------------------------------------------------------------------------------- */

static struct { uint32_t h[8]; unsigned char b[64]; size_t n; uint64_t len; } S;

static uint32_t rr(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void sha_block(const unsigned char *p)
{
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    uint32_t w[64], s[8];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++)
        w[i] = w[i - 16] + (rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
               (rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(s, S.h, sizeof(s));
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = s[7] + (rr(s[4], 6) ^ rr(s[4], 11) ^ rr(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
        uint32_t t2 = (rr(s[0], 2) ^ rr(s[0], 13) ^ rr(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof(s[0]));
        s[4] += t1;
        s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++)
        S.h[i] += s[i];
}

static void sha_begin(void)
{
    static const uint32_t H[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memset(&S, 0, sizeof(S));
    memcpy(S.h, H, sizeof(H));
}

static void sha_add(const unsigned char *p, size_t n)
{
    S.len += n;
    while (n) {
        if (!S.n && n >= 64) {
            sha_block(p);
            p += 64, n -= 64;
            continue;
        }
        size_t k = 64 - S.n < n ? 64 - S.n : n;
        memcpy(S.b + S.n, p, k);
        S.n += k, p += k, n -= k;
        if (S.n == 64) {
            sha_block(S.b);
            S.n = 0;
        }
    }
}

static void sha_end(char *hex)
{
    uint64_t bits = S.len * 8;
    unsigned char end[72] = { 0x80 };
    size_t pad = (S.n < 56 ? 56 : 120) - S.n;
    for (int i = 0; i < 8; i++)
        end[pad + (size_t)i] = (unsigned char)(bits >> (56 - 8 * i));
    sha_add(end, pad + 8);
    for (int i = 0; i < 8; i++)
        snprintf(hex + i * 8, 9, "%08x", (unsigned)S.h[i]);
}

/* ---- the packages ---------------------------------------------------------------------------------------- */

static void path(char *out, size_t n, const char *name, const char *ext)
{
    snprintf(out, n, "%s\\targets\\%s%s", proc_exe_dir(), name, ext);
}

static void zip_path(char *out, size_t n, const Pkg *p)
{
    snprintf(out, n, "%s\\targets\\.download\\%s", proc_exe_dir(), p ? p->file : "packages.txt");
}

static long long file_size(const char *file)
{
    struct _stat64 st;
    return _stat64(file, &st) ? -1 : (long long)st.st_size;
}

static void installed_version(const Pkg *p, char *out, size_t n)
{
    char f[AB_PATH];
    path(f, sizeof(f), p->name, ".pkg");
    out[0] = 0;
    FILE *in = fopen(f, "r");
    if (in) {
        if (!fgets(out, (int)n, in))
            out[0] = 0;
        fclose(in);
    }
    out[strcspn(out, "\r\n")] = 0;
}

static int is_installed(const Pkg *p)
{
    const AbTarget *t = target_find(p->name);
    if (t)
        return target_installed(t, NULL, 0);
    char f[AB_PATH];                        /* (a shared one: its folder beside AESBuilder) */
    path(f, sizeof(f), p->name, ".part");
    if (file_size(f) >= 0)
        return 0;
    snprintf(f, sizeof(f), "%s\\%s", proc_exe_dir(), p->name);
    return file_size(f) >= 0;
}

static int is_older(const Pkg *p)           /* installed from here, another version than the list's */
{
    char ver[64];
    installed_version(p, ver, sizeof(ver));
    return ver[0] && strcmp(ver, p->version) && is_installed(p);
}

static int find(const char *name)
{
    for (int i = 0; i < np; i++)
        if (!_stricmp(P[i].name, name))
            return i;
    return -1;
}

/* a name from the list as part of a path: letters, digits, "-", "_", "." (not first) */
static int plain(const char *s)
{
    if (!*s || *s == '.' || *s == '-')
        return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && !strchr("-_.", *s))
            return 0;
    return 1;
}

static int read_list(const char *file)      /* 0 done; -1 not a list, -2 a newer AESBuilder's */
{
    FILE *f = fopen(file, "r");
    if (!f)
        return -1;
    char line[512];
    int format = 0;
    Pkg *p = NULL;
    np = 0;
    while (fgets(line, sizeof(line), f)) {
        char *e = line + strlen(line);
        while (e > line && isspace((unsigned char)e[-1]))
            *--e = 0;
        if (!line[0] || line[0] == ';')
            continue;
        if (line[0] == '[') {
            if (np == MAXP)
                break;
            p = &P[np++];
            memset(p, 0, sizeof(*p));
            snprintf(p->name, sizeof(p->name), "%.*s", (int)strcspn(line + 1, "]"), line + 1);
            continue;
        }
        char *eq = strstr(line, " = ");
        if (!eq)
            continue;
        *eq = 0;
        const char *val = eq + 3;
        if (!p)
            format = !strcmp(line, "format") ? atoi(val) : format;
        else if (!strcmp(line, "title"))
            snprintf(p->title, sizeof(p->title), "%s", val);
        else if (!strcmp(line, "version"))
            snprintf(p->version, sizeof(p->version), "%s", val);
        else if (!strcmp(line, "file"))
            snprintf(p->file, sizeof(p->file), "%s", val);
        else if (!strcmp(line, "sha256"))
            snprintf(p->sha, sizeof(p->sha), "%s", val);
        else if (!strcmp(line, "needs"))
            snprintf(p->needs, sizeof(p->needs), "%s", val);
        else if (!strcmp(line, "size"))
            p->size = _atoi64(val);
        else if (!strcmp(line, "unpacked"))
            p->unpacked = _atoi64(val);
    }
    fclose(f);
    int n = 0;
    for (int i = 0; i < np; i++)            /* (one without what an install needs is left out) */
        if (plain(P[i].name) && plain(P[i].file) && strlen(P[i].sha) == 64 && P[i].size > 0)
            P[n++] = P[i];
    np = n;
    return format > 1 ? -2 : format < 1 || !np ? -1 : 0;
}

/* p and the shared ones it needs that are not there: marked; its bytes added */
static void want(int i, int *mark)
{
    char needs[128], *save = NULL;
    mark[i] = 1;
    snprintf(needs, sizeof(needs), "%s", P[i].needs);
    for (char *s = strtok_s(needs, " ", &save); s; s = strtok_s(NULL, " ", &save)) {
        int k = find(s);
        if (k >= 0 && k != i && (!is_installed(&P[k]) || is_older(&P[k])))
            mark[k] = 1;
    }
}

/* ---- the window -------------------------------------------------------------------------------------------- */

static void mb(long long bytes, char *out, size_t n)
{
    if (bytes >= 1000000000)
        snprintf(out, n, "%.1f GB", (double)bytes / 1e9);
    else
        snprintf(out, n, "%d MB", (int)((bytes + 999999) / 1000000));
}

static void show_sum(void)
{
    if (!v.form)
        return;
    int mark[MAXP] = { 0 }, n = 0;
    for (int r = 0; r < v.n; r++)
        if (ax_item_checked(v.list, r)) {
            want(v.row[r], mark);
            n++;
        }
    long long get = 0, disk = 0;
    for (int i = 0; i < np; i++)
        if (mark[i])
            get += P[i].size, disk += P[i].unpacked;
    char a[32], b[32], t[160] = "Choose the systems you want to build programs for.";
    if (n) {
        mb(get, a, sizeof(a));
        mb(disk, b, sizeof(b));
        snprintf(t, sizeof(t), "%d chosen: %s to download, %s on the disk", n, a, b);
    }
    ax_set_caption(v.sum, t);
    ax_set_enabled(v.install, n > 0 && g_state == IDLE);
}

static void show(void)                      /* the status line, the bar, the buttons */
{
    if (!v.form)
        return;
    static char was[sizeof(g_status)];
    if (!*ax_caption(v.status) || strcmp(was, g_status)) {  /* (ten times a second: drawn only when it is another) */
        char a[80];
        size_t k = strlen(g_status);
        if (k > 72)                         /* (a long one, an error's: two lines) */
            for (k = 72; k > 40 && g_status[k] != ' ';)
                k--;
        snprintf(was, sizeof(was), "%s", g_status);
        snprintf(a, sizeof(a), "%.*s", (int)k, g_status);
        ax_set_caption(v.status, a);
        snprintf(a, sizeof(a), "%.72s", g_status + k + (g_status[k] == ' '));
        ax_set_caption(v.status2, a);
    }
    if (ax_enabled(v.stop) != (g_state != IDLE)) {
        ax_set_enabled(v.stop, g_state != IDLE);
        ax_set_enabled(v.list, g_state == IDLE);
        if (g_state != IDLE)
            ax_set_enabled(v.install, 0);
    }
    int pos = 0;
    if (g_state == GET || g_state == CHECK) {
        char f[AB_PATH];
        zip_path(f, sizeof(f), &P[g_at]);
        long long have = g_state == GET ? file_size(f) : g_hashed;
        pos = have > 0 ? (int)(have * 1000 / P[g_at].size) : 0;
    } else if (g_state == UNPACK)
        pos = 1000;
    ax_set_position(v.bar, pos);
}

static void fill(void)
{
    if (!v.form)
        return;
    ax_items_clear(v.list);
    v.n = 0;
    for (int i = 0; i < np; i++) {
        const AbTarget *t = target_find(P[i].name);
        if (!t || !strcmp(P[i].name, AB_NATIVE_NAME))
            continue;                       /* (AESBuilder's own, and the shared ones, which come by themselves) */
        char size[32], s[160];
        mb(P[i].size, size, sizeof(size));
        snprintf(s, sizeof(s), "%s  (%s)", t->title, is_older(&P[i]) ? "a newer one is there" : is_installed(&P[i]) ? "installed" : size);
        ax_items_add(v.list, s);
        v.row[v.n++] = i;
    }
    show_sum();
    show();
}

static void say(const char *fmt, const char *a, const char *b)
{
    snprintf(g_status, sizeof(g_status), fmt, a, b);
    ab_trace("packages: %s", g_status);
    if (!v.form)
        ab_status(g_status);
    show();
}

/* ---- the work: one step after the other, by a timer ----------------------------------------------------------- */

static void next(void);

static void stop_all(void)
{
    if (g_proc) {
        proc_kill(g_proc);
        proc_free(g_proc);
        g_proc = NULL;
    }
    if (g_hash)
        fclose(g_hash);
    g_hash = NULL;
    for (int i = 0; i < np; i++)
        P[i].queued = 0;
    g_state = IDLE;
    if (g_timer)
        ax_set_enabled(g_timer, 0);
}

static void failed(const char *what, const char *why)
{
    char t[600];
    snprintf(t, sizeof(t), "%s", why);
    t[strcspn(t, "\r\n")] = 0;
    stop_all();
    say("%s: %s", what, t);
    fill();
}

static int start(const char *cmd)
{
    g_log[0] = 0;
    g_proc = proc_start(cmd, proc_exe_dir(), 1);
    return g_proc ? 0 : -1;
}

static const char *system_dir(void)
{
    const char *s = getenv("SystemRoot");
    return s ? s : "C:\\Windows";
}

static int fetch(const char *name, const char *to, int go_on)
{
    const char *url = getenv("AESB_PACKAGES");
    if (!url || !*url)
        url = PACKAGES_URL;
    int local = !strncmp(url, "http://127.0.0.1:", 17) || !strncmp(url, "http://localhost:", 17);
    char cmd[AB_PATH * 3];
    snprintf(cmd, sizeof(cmd), "\"%s\\System32\\curl.exe\" -q -sS -L --fail --proto =%s --proto-redir =%s --connect-timeout 20 "
             "--speed-limit 1 --speed-time 60 --retry 3 %s-o \"%s\" \"%s%s\"", system_dir(), local ? "http" : "https",
             local ? "http" : "https", go_on ? "-C - " : "", to, url, name);
    return start(cmd);
}

static void get(void)                       /* P[g_at] downloaded, or what is there of it finished */
{
    char f[AB_PATH], size[32];
    Pkg *p = &P[g_at];
    zip_path(f, sizeof(f), p);
    long long have = file_size(f);
    if (have > p->size) {
        remove(f);
        have = -1;
    }
    mb(p->size, size, sizeof(size));
    g_state = GET;
    say("Downloading %s (%s)...", p->title, size);
    if (have != p->size && fetch(p->file, f, have > 0))
        failed(p->title, "Windows's curl.exe could not be started");
}

static void check(void)
{
    char f[AB_PATH];
    zip_path(f, sizeof(f), &P[g_at]);
    g_hash = fopen(f, "rb");
    if (!g_hash) {
        failed(P[g_at].title, "the download is not there");
        return;
    }
    g_hashed = 0;
    sha_begin();
    g_state = CHECK;
    say("Checking %s...", P[g_at].title, "");
}

static void unpack(void)
{
    char f[AB_PATH], z[AB_PATH], cmd[AB_PATH * 3];
    Pkg *p = &P[g_at];
    path(f, sizeof(f), p->name, ".part");
    FILE *m = fopen(f, "w");
    if (!m || fclose(m)) {
        failed(p->title, "AESBuilder's folder cannot be written");
        return;
    }
    zip_path(z, sizeof(z), p);
    snprintf(cmd, sizeof(cmd), "\"%s\\System32\\tar.exe\" -xf \"%s\" -C \"%s\"", system_dir(), z, proc_exe_dir());
    g_state = UNPACK;
    say("Installing %s...", p->title, "");
    if (start(cmd))
        failed(p->title, "Windows's tar.exe could not be started");
}

static void unpacked(void)
{
    char f[AB_PATH];
    Pkg *p = &P[g_at];
    path(f, sizeof(f), p->name, ".pkg");
    FILE *m = fopen(f, "w");
    if (!m || fprintf(m, "%s\n", p->version) < 0 || fclose(m)) {
        failed(p->title, "AESBuilder's folder cannot be written");
        return;
    }
    path(f, sizeof(f), p->name, ".part");
    remove(f);
    zip_path(f, sizeof(f), p);
    remove(f);
    p->queued = 0;
    const AbTarget *t = target_find(p->name);
    char missing[AB_PATH];
    if (t && !target_installed(t, missing, sizeof(missing))) {
        failed(p->title, missing);
        return;
    }
    g_done += t != NULL;
    ab_trace("packages: %s %s installed", p->name, p->version);
    ab_platforms_changed();
    next();
}

static void next(void)                      /* the shared ones first: a system is installed with all it needs */
{
    g_at = -1;
    g_again = 0;
    for (int i = 0; i < np; i++)
        if (P[i].queued && (g_at < 0 || !target_find(P[i].name)))
            g_at = i;
    if (g_at >= 0) {
        get();
        return;
    }
    stop_all();
    char n[32];
    snprintf(n, sizeof(n), "%d", g_done);
    say(g_done == 1 ? "%s system installed.%s" : "%s systems installed.%s", n, "");
    fill();
}

static void Work(AxControl *s, void *d)
{
    (void)s, (void)d;
    static int in;
    if (in)
        return;
    in = 1;
    int code = 0, ended = 1;
    if (g_proc) {
        char b[256];
        int k;
        while ((k = proc_read(g_proc, b, sizeof(b) - 1)) > 0) {
            b[k] = 0;
            snprintf(g_log + strlen(g_log), sizeof(g_log) - strlen(g_log), "%s", b);
        }
        if ((ended = proc_done(g_proc, &code)) != 0) {
            proc_free(g_proc);
            g_proc = NULL;
        }
    }
    char f[AB_PATH];
    if (!ended)
        show();
    else if (g_state == LIST) {
        zip_path(f, sizeof(f), NULL);
        int r = code ? 0 : read_list(f);
        if (code || r)
            failed("The list of compilers could not be read", code ? g_log : r == -2 ? "it needs a newer AESBuilder" : "it is not one");
        else {
            stop_all();
            ab_trace("packages: %d listed", np);
            snprintf(g_status, sizeof(g_status), "%s", "");
            fill();
        }
    } else if (g_state == GET) {
        zip_path(f, sizeof(f), &P[g_at]);
        if (code && file_size(f) != P[g_at].size) {
            char why[512];
            snprintf(why, sizeof(why), "%.300s (what is there is kept)", g_log);
            why[strcspn(why, "\r\n")] = 0;
            failed(P[g_at].title, why);
        } else
            check();
    } else if (g_state == CHECK) {
        static unsigned char b[1 << 20];
        size_t k = 1;
        for (int i = 0; i < 24 && k > 0; i++) {     /* (24 MB at a time: the window goes on) */
            k = fread(b, 1, sizeof(b), g_hash);
            sha_add(b, k);
            g_hashed += (long long)k;
        }
        if (k)
            show();
        else {
            char hex[72];
            fclose(g_hash);
            g_hash = NULL;
            sha_end(hex);
            if (!_stricmp(hex, P[g_at].sha))
                unpack();
            else {
                zip_path(f, sizeof(f), &P[g_at]);
                remove(f);
                ab_trace("packages: %s is not what the list says", P[g_at].file);
                if (!g_again++)             /* (an older half of it went on with: from the start, once) */
                    get();
                else
                    failed(P[g_at].title, "the download is damaged; nothing was installed");
            }
        }
    } else if (g_state == UNPACK) {
        if (code)
            failed(P[g_at].title, g_log[0] ? g_log : "it could not be unpacked");
        else
            unpacked();
    }
    in = 0;
}

static int begin(void)                      /* the timer, the download folder */
{
    char f[AB_PATH];
    snprintf(f, sizeof(f), "%s\\targets", proc_exe_dir());
    _mkdir(f);
    snprintf(f, sizeof(f), "%s\\targets\\.download", proc_exe_dir());
    _mkdir(f);
    if (!g_timer) {
        g_timer = ax_create(AX_TIMER, ab_form, "PackagesTimer");
        ax_set_interval(g_timer, 100);
        ax_on_timer(g_timer, Work, NULL);
    }
    ax_set_enabled(g_timer, 1);
    if (file_size(f) < 0) {
        failed("The compilers cannot be installed", "AESBuilder's folder cannot be written");
        return -1;
    }
    return 0;
}

void packages_list(void)
{
    char f[AB_PATH];
    if (g_state != IDLE || begin())
        return;
    zip_path(f, sizeof(f), NULL);
    remove(f);
    g_state = LIST;
    say("Reading the list of compilers...", "", "");
    if (fetch("packages.txt", f, 0))
        failed("The list of compilers could not be read", "Windows's curl.exe could not be started");
}

int packages_busy(void)
{
    return g_state != IDLE;
}

static void install_marked(const int *mark)
{
    long long need = 0;
    for (int i = 0; i < np; i++)
        if (mark[i])
            need += P[i].size + P[i].unpacked;
    if (begin())
        return;
    long long room = proc_disk_free(proc_exe_dir());
    if (room >= 0 && room < need) {
        char a[32], b[32], t[128];
        mb(need, a, sizeof(a));
        mb(room, b, sizeof(b));
        snprintf(t, sizeof(t), "%s are needed, %s are free", a, b);
        failed("The disk is too full", t);
        return;
    }
    for (int i = 0; i < np; i++)
        P[i].queued = mark[i];
    g_done = 0;
    next();
}

void packages_install(const char *name)     /* (the tests': one, after packages_list) */
{
    int mark[MAXP] = { 0 }, i = find(name);
    if (g_state != IDLE || i < 0) {
        ab_trace("packages: no %s", name);
        return;
    }
    want(i, mark);
    install_marked(mark);
}

void packages_stop(void)
{
    if (g_state == IDLE)
        return;
    stop_all();
    say("Stopped. What was downloaded is kept.", "", "");
    fill();
}

static void ListClick(AxControl *c, void *d)
{
    (void)c, (void)d;
    show_sum();
}

static void InstallClick(AxControl *c, void *d)
{
    (void)c, (void)d;
    int mark[MAXP] = { 0 };
    if (g_state != IDLE)
        return;
    for (int r = 0; r < v.n; r++)
        if (ax_item_checked(v.list, r))
            want(v.row[r], mark);
    install_marked(mark);
}

static void StopClick(AxControl *c, void *d)
{
    (void)c, (void)d;
    packages_stop();
}

static AxControl *button(const char *name, const char *caption, int x, int w, AxNotifyEvent fn)
{
    AxControl *b = ax_create(AX_BUTTON, v.form, name);
    ax_set_caption(b, caption);
    ax_set_bounds(b, x, 408, w, 28);
    if (fn)
        ax_on_click(b, fn, NULL);
    return b;
}

void dlg_packages(void)
{
    v.form = ax_create(AX_FORM, NULL, "Compilers");
    ax_set_caption(v.form, "Compilers for Other Systems");
    ax_set_border_style(v.form, AX_BSDIALOG);
    ax_set_form_position(v.form, AX_POMAINFORMCENTER);
    AxControl *l = ax_create(AX_LABEL, v.form, "Heading");
    ax_set_caption(l, "C, C++, Basic, Pascal and Ada, where the system has them:");
    ax_set_bounds(l, 16, 14, 448, 20);
    v.list = ax_create(AX_CHECKLISTBOX, v.form, "Systems");
    ax_set_bounds(v.list, 16, 38, 448, 268);
    ax_on_click_check(v.list, ListClick, NULL);
    v.sum = ax_create(AX_LABEL, v.form, "Sum");
    ax_set_bounds(v.sum, 16, 314, 448, 20);
    v.bar = ax_create(AX_PROGRESSBAR, v.form, "Progress");
    ax_set_max(v.bar, 1000);
    ax_set_bounds(v.bar, 16, 382, 448, 14);
    v.status = ax_create(AX_LABEL, v.form, "Status");
    ax_set_bounds(v.status, 16, 336, 448, 20);
    v.status2 = ax_create(AX_LABEL, v.form, "Status2");
    ax_set_bounds(v.status2, 16, 356, 448, 20);
    v.install = button("Install", "&Install", 180, 88, InstallClick);
    v.stop = button("Stop", "&Stop", 278, 88, StopClick);
    AxControl *c = button("Close", "Close", 376, 88, NULL);
    ax_set_cancel(c, 1);
    ax_set_modal_result(c, AX_MRCANCEL);
    ax_set_client_size(v.form, 480, 452);
    fill();
    if (g_state == IDLE)
        packages_list();
    ax_set_focus(v.list);
    ax_show_modal(v.form);
    AxControl *f = v.form;
    memset(&v, 0, sizeof(v));
    ax_free(f);
    ab_trace("compilers: closed%s", g_state != IDLE ? ", still working" : "");
}

#else                                       /* (GemX: its kits are the system's; TOS: native programs only) */

void packages_list(void) { }
int packages_busy(void) { return 0; }
void packages_install(const char *name) { (void)name; }
void packages_stop(void) { }
void dlg_packages(void) { }

#endif
