/* AESBuilder: programs started on GemX (B10a; any POSIX system) -- as proc_win.c: the compiler with its output
 * through a pipe (read as it comes, never blocking: the IDE's timer asks), the built program on its own, a language
 * server or a debug adapter through its input and output.  A command line is the shell's (/bin/sh -c); a captured
 * program is its own process group, so proc_kill ends it with whatever it started (Windows's job).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef _WIN32
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "ab.h"

struct AbProc {
    pid_t pid;                              /* a captured program: its group's leader too */
    int out, eof, done, code;
};

static void no_sigpipe(void)
{
    static int once;
    if (!once) {
        once = 1;
        signal(SIGPIPE, SIG_IGN);           /* (a server that ended: its pipe's write fails, AESBuilder goes on) */
    }
}

static void child(const char *cmdline, const char *dir)
{
    if (dir && *dir && chdir(dir))
        _exit(127);
    const char *sh = access("/bin/sh", X_OK) && !access("/bin/bash", X_OK) ? "/bin/bash" : "/bin/sh";
    execl(sh, "sh", "-c", cmdline, (char *)NULL);      /* (FreeMiNT's: bash, no /bin/sh) */
    _exit(127);
}

static int done(AbProc *p)
{
    int st;
    if (p->done)
        return 1;
    pid_t r = waitpid(p->pid, &st, WNOHANG);
    if (r != p->pid)
        return r < 0;                       /* (none to wait for: already gone) */
    p->done = 1;
    p->code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0);
    return 1;
}

AbProc *proc_start(const char *cmdline, const char *dir, int capture)
{
    int fd[2] = { -1, -1 };
    if (capture && pipe(fd))
        return NULL;
    pid_t pid = fork();
    if (pid < 0) {
        if (capture)
            close(fd[0]), close(fd[1]);
        return NULL;
    }
    if (pid == 0) {
        if (capture) {                      /* (its own group: proc_kill ends it and what it started) */
            setpgid(0, 0);
            int nul = open("/dev/null", O_RDONLY);
            if (nul >= 0)
                dup2(nul, 0);
            dup2(fd[1], 1);
            dup2(fd[1], 2);
            close(fd[0]), close(fd[1]);
            child(cmdline, dir);
        }
        setsid();                           /* (on its own: a second fork, so no one has to wait for it) */
        if (fork() == 0)
            child(cmdline, dir);
        _exit(0);
    }
    AbProc *p = calloc(1, sizeof(*p));
    p->pid = pid;
    if (capture) {
        setpgid(pid, pid);                  /* (both sides: whichever runs first) */
        close(fd[1]);
        fcntl(fd[0], F_SETFL, fcntl(fd[0], F_GETFL) | O_NONBLOCK);
        fcntl(fd[0], F_SETFD, FD_CLOEXEC);
        p->out = fd[0];
    } else {
        int st;
        waitpid(pid, &st, 0);               /* (the first child, gone at once) */
        p->out = -1, p->eof = p->done = 1;
    }
    return p;
}

int proc_read(AbProc *p, char *buf, int n)
{
    if (p->eof)
        return -1;
    ssize_t got = read(p->out, buf, (size_t)n);
    if (got > 0)
        return (int)got;
    if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        return 0;
    p->eof = 1;                             /* (0: every writer closed it -- the program ended, all was read) */
    return -1;
}

int proc_done(AbProc *p, int *code)
{
    if (!p->eof || !done(p))
        return 0;
    if (code)
        *code = p->code;
    return 1;
}

struct AbProcIo {
    pid_t pid;
    int in, out, eof;
};

AbProcIo *proc_start_io(const char *cmdline, const char *dir)
{
    int in[2], out[2];
    no_sigpipe();
    if (pipe(in))
        return NULL;
    if (pipe(out)) {
        close(in[0]), close(in[1]);
        return NULL;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(in[0]), close(in[1]), close(out[0]), close(out[1]);
        return NULL;
    }
    if (pid == 0) {
        int nul = open("/dev/null", O_WRONLY);
        dup2(in[0], 0);
        dup2(out[1], 1);
        if (nul >= 0)
            dup2(nul, 2);                   /* (its errors to nowhere, as on Windows) */
        close(in[0]), close(in[1]), close(out[0]), close(out[1]);
        child(cmdline, dir);
    }
    close(in[0]), close(out[1]);
    fcntl(in[1], F_SETFD, FD_CLOEXEC);
    fcntl(out[0], F_SETFD, FD_CLOEXEC);
    fcntl(out[0], F_SETFL, fcntl(out[0], F_GETFL) | O_NONBLOCK);
    AbProcIo *p = calloc(1, sizeof(*p));
    p->pid = pid, p->in = in[1], p->out = out[0];
    return p;
}

int proc_io_write(AbProcIo *p, const char *buf, size_t n)
{
    while (n) {
        ssize_t put = write(p->in, buf, n);
        if (put < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        buf += put, n -= (size_t)put;
    }
    return 0;
}

int proc_io_read(AbProcIo *p, char *buf, int n)
{
    if (p->eof)
        return -1;
    ssize_t got = read(p->out, buf, (size_t)n);
    if (got > 0)
        return (int)got;
    if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        return 0;
    p->eof = 1;
    return -1;
}

void proc_io_free(AbProcIo *p, int kill_it)
{
    if (!p)
        return;
    close(p->in);                           /* (its input ends: a server that reads it ends too) */
    int st, gone = 0;
    for (int i = 0; i < 150 && kill_it; i++) {     /* (1.5 s, as on Windows) */
        if (waitpid(p->pid, &st, WNOHANG) == p->pid) {
            gone = 1;
            break;
        }
        struct timespec ts = { 0, 10 * 1000 * 1000 };
        nanosleep(&ts, NULL);
    }
    if (kill_it && !gone) {
        kill(p->pid, SIGKILL);
        waitpid(p->pid, &st, 0);
    } else if (!kill_it) {
        waitpid(p->pid, &st, WNOHANG);
    }
    close(p->out);
    free(p);
}

/* the folder AESBuilder's program is in */
const char *proc_exe_dir(void)
{
    static char dir[AB_PATH];
    if (!dir[0]) {
#ifdef __MINT__
        /* (FreeMiNT: no /proc; its /kern/self/fname, C:\AESBUILD\AESBUILD.PRG -- as /c/AESBUILD/AESBUILD.PRG) */
        char raw[AB_PATH];
        int fd = open("/kern/self/fname", O_RDONLY);
        ssize_t n = fd >= 0 ? read(fd, raw, sizeof(raw) - 1) : -1;
        if (fd >= 0)
            close(fd);
        while (n > 0 && (raw[n - 1] == '\n' || raw[n - 1] == '\r' || raw[n - 1] == 0))
            n--;
        raw[n > 0 ? n : 0] = 0;
        if (n > 2 && raw[1] == ':')
            snprintf(dir, sizeof(dir), "/%c%s", tolower((unsigned char)raw[0]), raw + 2);
        else
            snprintf(dir, sizeof(dir), "%s", raw);
        for (char *q = dir; *q; q++)
            if (*q == '\\')
                *q = '/';
#else
        ssize_t n = readlink("/proc/self/exe", dir, sizeof(dir) - 1);
        dir[n > 0 ? n : 0] = 0;
#endif
        char *s = strrchr(dir, '/');
        if (s)
            *s = 0;
    }
    return dir;
}

void proc_kill(AbProc *p)
{
    if (p && !p->done)
        kill(-p->pid, SIGKILL);             /* (its group: the shell, the compiler, what they started) */
}

void proc_free(AbProc *p)
{
    if (!p)
        return;
    if (p->out >= 0)
        close(p->out);
    done(p);                                /* (one that ended: waited for; one still running is left to end) */
    free(p);
}

void proc_app_icon(void)                    /* (GemX: the .axf bundle's icon, the Desktop's) */
{
}

#endif
