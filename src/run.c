/* AESBuilder: Run on another platform (B9f) -- the program built for a target, run where it runs:
 *  - an ELF target with a machine (targets\NAME.remote: host, user, port, key, dir, display): the program copied
 *    there with scp, started there with ssh (a terminal asked for: the program ends when the connection does), its
 *    output in the Messages as it comes; Program Reset ends it.  ssh and scp are Windows's own OpenSSH unless the
 *    machine's file names others (ssh =, scp =);  BatchMode: a key, never a password asked.  More of the file:
 *    options (more of ssh's and scp's -o ...), vm (a command run first, the machine started by it if it is not
 *    up: targets\gemx-vm.py's, GemX in QEMU), vmstop (run as AESBuilder ends, when vm was), guirun (what a forms
 *    program is started under: GemX's GEM.PRG /X).  A forms program's AESXCL and fonts (the target's guifiles) and
 *    a C++ one's forms go with it (scp -r): the build put them beside it.
 *  - a Windows machine (kind pe: the windows-x64 kit on GemX, B10e): its OpenSSH runs cmd.exe -- the folder made with
 *    cmd's mkdir, aesbrun.cmd sent with the program and run: a console program in the session, a forms one on the
 *    signed-in person's desktop (a scheduled task); Program Reset and AESBuilder's end end it there (taskkill).
 *  - the web: the page's folder served on this PC (Python's http.server, 127.0.0.1) and the browser opened at it.
 *  - an emulator on this PC (runlocal = in targets\NAME.ini, Atari TOS's: targets\tos-run.py, the program run on
 *    an Atari TT in Hatari): that command run with the program's path (and "--gui" for a forms program), its
 *    output in the Messages as it comes; Program Reset ends it (and the emulator: a job object).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define Sleep(ms) do { struct timespec ts_ = { (ms) / 1000, ((ms) % 1000) * 1000000L }; nanosleep(&ts_, NULL); } while (0)
#endif
#include "ab.h"

static AbProc *g_run;                       /* the ssh session (or the copy before it) */
static AbProc *g_serve;                     /* the web page's server */
static AxControl *g_timer;
static char g_title[64], g_part[1024];
static int g_npart;
static char g_vmstop[1024];                  /* the machine Run started: its stop, at the end */
static char g_winstop[AB_PATH * 3];           /* a Windows machine's (B10e): the program ended there, at a reset */

/* the command <cmd> run and waited for (at most <secs>): a Windows machine's program ended there */
static void run_wait(const char *cmd, int secs)
{
    AbProc *p = proc_start(cmd, NULL, 1);
    int code;
    for (int i = 0; p && i < secs * 10 && !proc_done(p, &code); i++)
        Sleep(100);
    if (p) {
        proc_kill(p);
        proc_free(p);
    }
}

/* B10e: aesbrun.cmd, sent with a program for a Windows machine (its ssh runs cmd.exe): PROG run in its folder -- a
 * console one there, its output and exit code AESBuilder's; a forms one ("gui") on the signed-in person's desktop,
 * which an ssh session has none of: a scheduled task (/it, once), waited for until the program ends */
static const char *const WINRUN =
    "@echo off\r\n"
    "rem aesbrun.cmd: AESBuilder's Run on this machine -- PROG run in this folder; a forms program (gui) on the\r\n"
    "rem signed-in person's desktop (a scheduled task, \"AESBuilder PROG\", deleted when it ends)\r\n"
    "set \"HERE=%~dp0\"\r\n"                /* (once: started by a quoted relative path, %~dp0 is found again from the
                                             * folder it is in at the time -- after a cd, a wrong one) */
    "cd /d \"%HERE%\"\r\n"
    "if \"%~2\"==\"gui\" goto gui\r\n"
    "\"%HERE%%~1\"\r\n"
    "exit %errorlevel%\r\n"
    ":gui\r\n"
    "set \"TN=AESBuilder %~n1\"\r\n"
    "schtasks /create /f /tn \"%TN%\" /sc once /st 23:59 /it /tr \"\\\"%HERE%%~1\\\"\" >nul 2>&1 || "
    "(echo %~1 could not be started on the desktop: schtasks /create failed & exit 1)\r\n"
    "schtasks /run /tn \"%TN%\" >nul 2>&1 || (echo %~1 could not be started on the desktop: schtasks /run failed & exit 1)\r\n"
    "echo %~1 started on the desktop\r\n"
    ":wait\r\n"
    "ping -n 2 127.0.0.1 >nul\r\n"
    "tasklist /nh /fi \"imagename eq %~nx1\" 2>nul | find /i \"%~nx1\" >nul && goto wait\r\n"
    "schtasks /delete /f /tn \"%TN%\" >nul 2>&1\r\n"
    "exit 0\r\n";

static void line_out(const char *s)
{
    char t[1100];
    snprintf(t, sizeof(t), "%s", s);
    size_t n = strlen(t);
    while (n && (t[n - 1] == '\r' || t[n - 1] == '\n'))
        t[--n] = 0;
    build_message(t);
    ab_trace("remote: %s", t);
}

static void ended(int code)
{
    if (g_npart) {
        g_part[g_npart] = 0;
        line_out(g_part);
        g_npart = 0;
    }
    proc_free(g_run);
    g_run = NULL;
    g_winstop[0] = 0;
    char t[200];
    snprintf(t, sizeof(t), "The program ended on %s (exit code %d)", g_title, code);
    build_message(t);
    ab_trace("run: ended, %d", code);
    ab_status("Ended");
    ab_update();
}

static void Tick(AxControl *s, void *d)
{
    (void)s, (void)d;
    char buf[2048];
    int n;
    if (g_serve)                            /* (the server's log read and dropped: a full pipe would stop it) */
        for (int k = 0; k < 16 && proc_read(g_serve, buf, sizeof(buf)) > 0; k++)
            ;
    if (!g_run)
        return;
    for (int k = 0; k < 16 && (n = proc_read(g_run, buf, sizeof(buf))) > 0; k++)
        for (int i = 0; i < n; i++) {
            if (buf[i] == '\n' || g_npart + 1 >= (int)sizeof(g_part)) {
                g_part[g_npart] = 0;
                line_out(g_part);
                g_npart = 0;
            } else {
                g_part[g_npart++] = buf[i];
            }
        }
    int code;
    if (proc_done(g_run, &code))
        ended(code);
}

static void timer(void)
{
    if (!g_timer) {
        g_timer = ax_create(AX_TIMER, ab_form, "RunTimer");
        ax_set_interval(g_timer, 50);
        ax_on_timer(g_timer, Tick, NULL);
    }
}

int run_active(void) { return g_run != NULL; }

void run_stop(void)
{
    if (!g_run)
        return;
    proc_kill(g_run);
    if (g_winstop[0]) {                     /* (a Windows machine: the program ended there too) */
        run_wait(g_winstop, 15);
        g_winstop[0] = 0;
    }
    ab_trace("run: reset");
    build_message("Program Reset: the connection closed, the program ended with it");
}

/* a file, or a folder with all in it, copied into folder <dir> by its name; a file the same size and time there
 * already is kept.  0, or -1 (something not copied) */
int run_copy_into(const char *src, const char *dir)
{
    char to[AB_PATH];
    snprintf(to, sizeof(to), "%s" AB_SEP "%s", dir, path_name(src));
#ifndef _WIN32
    struct stat a, b;
    if (stat(src, &a))
        return -1;
    if (S_ISDIR(a.st_mode)) {
        mkdir(to, 0755);
        DIR *d = opendir(src);
        if (!d)
            return 0;
        int r = 0;
        char sub[AB_PATH];
        for (struct dirent *e; (e = readdir(d)) != NULL;) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            snprintf(sub, sizeof(sub), "%s/%s", src, e->d_name);
            if (run_copy_into(sub, to))
                r = -1;
        }
        closedir(d);
        return r;
    }
    if (!stat(to, &b) && a.st_size == b.st_size && a.st_mtime == b.st_mtime)
        return 0;
    int in = open(src, O_RDONLY), out = in < 0 ? -1 : open(to, O_WRONLY | O_CREAT | O_TRUNC, a.st_mode & 0777);
    char buf[65536];
    ssize_t got = 0;
    while (out >= 0 && (got = read(in, buf, sizeof(buf))) > 0)
        if (write(out, buf, (size_t)got) != got) {
            got = -1;
            break;
        }
    if (in >= 0)
        close(in);
    if (out < 0 || close(out) || got < 0)
        return -1;
#ifdef __MINT__                                         /* (MiNTLib has no utimensat) */
    struct timeval tv[2] = { { a.st_atime, 0 }, { a.st_mtime, 0 } };
    utimes(to, tv);
#else
    struct timespec tv[2] = { a.st_atim, a.st_mtim };      /* (its time kept: unchanged next time) */
    utimensat(AT_FDCWD, to, tv, 0);
#endif
    return 0;
#else
    WIN32_FILE_ATTRIBUTE_DATA a, b;
    if (!GetFileAttributesExA(src, GetFileExInfoStandard, &a))
        return -1;
    if (!(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        if (GetFileAttributesExA(to, GetFileExInfoStandard, &b) && a.nFileSizeLow == b.nFileSizeLow &&
            a.nFileSizeHigh == b.nFileSizeHigh && !CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime))
            return 0;
        return CopyFileA(src, to, FALSE) ? 0 : -1;
    }
    CreateDirectoryA(to, NULL);
    char pat[AB_PATH], sub[AB_PATH];
    snprintf(pat, sizeof(pat), "%s" AB_SEP "*", src);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    int r = 0;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        snprintf(sub, sizeof(sub), "%s" AB_SEP "%s", src, fd.cFileName);
        if (run_copy_into(sub, to))
            r = -1;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return r;
#endif
}

/* the program at <local> (a path on this PC) run on target t's machine; <send>: more files and folders (quoted
 * paths, each after a space) copied beside it first -- a forms program's AESXCL, fonts, C++ forms */
int run_remote(const AbTarget *t, const char *local, int gui, const char *send)
{
    char host[256], user[128], port[16], key[AB_PATH], dir[AB_PATH], display[64], ssh[AB_PATH], scp[AB_PATH];
    char options[512], vm[1024], guirun[256];
    target_get(t, "host", host, sizeof(host));
    if (!host[0]) {
        char m[AB_PATH * 2];
        snprintf(m, sizeof(m), "%s has no machine to run on: say which in %s" AB_SEP "%s.remote (host = ..., user = ..., "
                 "key = ...). The program is %s", t->title, remote_dir(), t->name, local);
        build_message(m);
        ab_trace("run: no machine for %s", t->name);
        return -1;
    }
    if (g_run) {
        build_message("A program is running on a target already: Program Reset ends it.");
        ab_trace("run: one already");
        return -1;
    }
    target_get(t, "user", user, sizeof(user));
    target_get(t, "port", port, sizeof(port));
    target_get(t, "key", key, sizeof(key));
    target_get(t, "dir", dir, sizeof(dir));
    target_get(t, "display", display, sizeof(display));
    target_get(t, "ssh", ssh, sizeof(ssh));
    target_get(t, "scp", scp, sizeof(scp));
    target_get(t, "options", options, sizeof(options));
    target_get(t, "vm", vm, sizeof(vm));
    target_get(t, "guirun", guirun, sizeof(guirun));
#ifdef _WIN32
    const char *sysroot = getenv("SystemRoot");
    if (!ssh[0])
        snprintf(ssh, sizeof(ssh), "\"%s\\System32\\OpenSSH\\ssh.exe\"", sysroot ? sysroot : "C:\\Windows");
    if (!scp[0])
        snprintf(scp, sizeof(scp), "\"%s\\System32\\OpenSSH\\scp.exe\"", sysroot ? sysroot : "C:\\Windows");
#else
    if (!ssh[0])
        snprintf(ssh, sizeof(ssh), "ssh");  /* (the system's OpenSSH) */
    if (!scp[0])
        snprintf(scp, sizeof(scp), "scp");
#endif
    if (!dir[0])
        snprintf(dir, sizeof(dir), "aesbuilder");
    char dest[400], opt[AB_PATH + 700], sopt[AB_PATH + 700];
    snprintf(dest, sizeof(dest), "%s%s%s", user, user[0] ? "@" : "", host);
    snprintf(opt, sizeof(opt), "-o BatchMode=yes -o ConnectTimeout=15%s%s%s%s%s%s%s", options[0] ? " " : "", options,
             port[0] ? " -p " : "", port, key[0] ? " -i \"" : "", key, key[0] ? "\"" : "");
    snprintf(sopt, sizeof(sopt), "-o BatchMode=yes -o ConnectTimeout=15%s%s%s%s%s%s%s", options[0] ? " " : "", options,
             port[0] ? " -P " : "", port, key[0] ? " -i \"" : "", key, key[0] ? "\"" : "");
    const char *prog = path_name(local);
    char envs[400] = "";
    if (display[0])
        snprintf(envs, sizeof(envs), "DISPLAY=%s ", display);
    if (gui && guirun[0])                   /* (GemX: GEM.PRG /X ./PROG -- GEM for the program, ended with it) */
        snprintf(envs + strlen(envs), sizeof(envs) - strlen(envs), "%s ", guirun);
    char first[1100] = "";
    if (vm[0]) {                            /* (the machine started first, if it is not up) */
        snprintf(first, sizeof(first), "%s && ", vm);
        target_get(t, "vmstop", g_vmstop, sizeof(g_vmstop));
    }
    /* one cmd.exe: the folder made, the program copied, then run (a terminal: -tt, so it ends with the session) */
    char cmd[AB_PATH * 12];
    if (!send)
        send = "";
    g_winstop[0] = 0;
    if (!strcmp(t->kind, "pe")) {           /* (B10e: a Windows machine -- its ssh runs cmd.exe /c, which takes a line's
                                             * first and last quote away when it starts with one: "call" first) */
        char wdir[AB_PATH], helper[AB_PATH], name[256];
        snprintf(wdir, sizeof(wdir), "%s", dir);
        for (char *c = wdir; *c; c++)
            if (*c == '/')
                *c = '\\';
        snprintf(helper, sizeof(helper), "%s", local);
        char *sl = strrchr(helper, AB_SEPC);
        snprintf(sl ? sl + 1 : helper, sizeof(helper) - (size_t)(sl ? sl + 1 - helper : 0), "aesbrun.cmd");
        FILE *hf = fopen(helper, "wb");
        if (!hf || fputs(WINRUN, hf) < 0) {
            if (hf)
                fclose(hf);
            build_message("aesbrun.cmd could not be written beside the program");
            ab_trace("run: no aesbrun.cmd");
            return -1;
        }
        fclose(hf);
        snprintf(name, sizeof(name), "%s", prog);
        snprintf(cmd, sizeof(cmd),
                 AB_SH_BEGIN "%s%s %s %s \"if not exist \\\"%s\\\" mkdir \\\"%s\\\"\" && %s %s%s \"%s\" \"%s\"%s \"%s:%s/\" && "
                 "%s %s %s \"call \\\"%s\\\\aesbrun.cmd\\\" %s%s\"" AB_SH_END,
                 first, ssh, opt, dest, wdir, wdir, scp, send[0] ? "-r " : "", sopt, local, helper, send, dest, dir,
                 ssh, opt, dest, wdir, name, gui ? " gui" : "");
        snprintf(g_winstop, sizeof(g_winstop),
                 AB_SH_BEGIN "%s %s %s \"taskkill /f /im \\\"%s\\\" >nul 2>&1 & schtasks /delete /f /tn \\\"AESBuilder %.*s\\\" "
                 ">nul 2>&1\"" AB_SH_END, ssh, opt, dest, name,
                 (int)(strrchr(name, '.') ? strrchr(name, '.') - name : (int)strlen(name)), name);
    } else
    snprintf(cmd, sizeof(cmd),
             AB_SH_BEGIN "%s%s %s %s \"mkdir -p '%s'\" && %s %s%s \"%s\"%s \"%s:%s/\" && "
             "%s -tt %s %s \"cd '%s' && chmod +x './%s' && %s'./%s'\"" AB_SH_END,
             first, ssh, opt, dest, dir, scp, send[0] ? "-r " : "", sopt, local, send, dest, dir, ssh, opt, dest, dir,
             prog, envs, prog);
    if (getenv("AESB_TRACE_CMD"))
        ab_trace("command: %s", cmd);
    timer();
    g_run = proc_start(cmd, NULL, 1);
    if (!g_run) {
        build_message("ssh could not be started");
        ab_trace("run: ssh not started");
        return -1;
    }
    snprintf(g_title, sizeof(g_title), "%s", t->title);
    char m[600];
    snprintf(m, sizeof(m), "Running %s on %s (%s) ...", prog, t->title, dest);
    build_message(m);
    ab_trace("run: %s on %s, %s", prog, t->name, dest);
    ab_status("Running on the target");
    ab_update();
    return 0;
}

/* the web page in <dir> (index.html, its .js, .wasm, .data) served here and opened in the browser */
int run_web(const AbTarget *t, const char *dir)
{
    char port[16], python[AB_PATH], cmd[AB_PATH * 3], url[128];
    target_get(t, "port", port, sizeof(port));
    if (!port[0])
        snprintf(port, sizeof(port), "8765");
    snprintf(python, sizeof(python), "%s" AB_SEP "python" AB_SEP "python" AB_EXE, proc_exe_dir());    /* (the bundle's, else py) */
    FILE *pf = fopen(python, "rb");
    if (pf)
        fclose(pf);
    if (!pf)
        snprintf(cmd, sizeof(cmd), "%s -I -m http.server %s --bind 127.0.0.1 --directory \"%s\"",
                 AB_SEPC == '/' ? "python3" : "py", port, dir);
    else
        snprintf(cmd, sizeof(cmd), "\"%s\" -I -m http.server %s --bind 127.0.0.1 --directory \"%s\"", python, port,
                 dir);
    if (g_serve) {                          /* (the last page's server: this one serves the new page) */
        proc_kill(g_serve);
        proc_free(g_serve);
        g_serve = NULL;
    }
    timer();
    g_serve = proc_start(cmd, dir, 1);
    if (!g_serve) {
        build_message("Python's web server could not be started");
        ab_trace("run: no web server");
        return -1;
    }
    snprintf(url, sizeof(url), "http://127.0.0.1:%s/index.html", port);
    char m[AB_PATH + 200];
    snprintf(m, sizeof(m), "The page is served at %s (from %s)", url, dir);
    build_message(m);
    ab_trace("run: web at %s", url);
    if (!getenv("AESB_NO_BROWSER")) {       /* (the tests: no browser) */
        Sleep(400);                         /* (the server's socket open first) */
#ifdef _WIN32
        ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#else
        char open[300];                     /* (GemX's: the link to the system's browser) */
        snprintf(open, sizeof(open), "/System/GEM/libexec/openurl '%s'", url);
        proc_free(proc_start(open, NULL, 0));
#endif
    }
    ab_status("Served");
    return 0;
}

/* the program <prog> run by the target's runlocal command on this PC (Atari TOS: Hatari), its output in the Messages */
int run_local(const AbTarget *t, const char *prog, int gui)
{
    char run[AB_PATH * 3], cmd[AB_PATH * 5];
    if (g_run) {
        build_message("A program is running on a target already: Program Reset ends it.");
        ab_trace("run: one already");
        return -1;
    }
    target_get(t, "runlocal", run, sizeof(run));
    snprintf(cmd, sizeof(cmd), AB_SH_BEGIN "%s \"%s\"%s" AB_SH_END, run, prog, gui ? " --gui" : "");
    if (getenv("AESB_TRACE_CMD"))
        ab_trace("command: %s", cmd);
    timer();
    g_run = proc_start(cmd, NULL, 1);
    if (!g_run) {
        build_message("The program's runner could not be started");
        ab_trace("run: runner not started");
        return -1;
    }
    snprintf(g_title, sizeof(g_title), "%s", t->title);
    char m[AB_PATH + 200];
    snprintf(m, sizeof(m), "Running %s on %s (on this PC) ...", path_name(prog), t->title);
    build_message(m);
    ab_trace("run: %s on %s, here", path_name(prog), t->name);
    ab_status("Running on the target");
    ab_update();
    return 0;
}

/* AESBuilder ending: the page's server with it */
void run_quit(void)
{
    if (g_run)
        proc_kill(g_run);
    if (g_run && g_winstop[0])              /* (a Windows machine's program ended there too) */
        run_wait(g_winstop, 15);
    if (g_serve)
        proc_kill(g_serve);
    if (g_vmstop[0]) {                      /* (the machine Run started: stopped, its writes thrown away) */
        char cmd[1200];
        snprintf(cmd, sizeof(cmd), AB_SH_BEGIN "%s" AB_SH_END, g_vmstop);
        AbProc *p = proc_start(cmd, NULL, 1);
        int code;
        for (int k = 0; p && k < 100 && !proc_done(p, &code); k++)
            Sleep(100);
        proc_free(p);
        ab_trace("run: machine stopped");
    }
}
