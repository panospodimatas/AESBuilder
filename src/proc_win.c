/* AESBuilder: programs started on Windows -- the compiler with its output through a pipe (read as it comes,
 * never blocking: the IDE's timer asks), or the built program on its own.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"

struct AbProc {
    HANDLE proc, out, job;                  /* job: a captured program and whatever it starts, for proc_kill */
    int eof;
};

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = malloc((size_t)n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

AbProc *proc_start(const char *cmdline, const char *dir, int capture)
{
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE rd = NULL, wr = NULL;
    if (capture) {
        if (!CreatePipe(&rd, &wr, &sa, 0))
            return NULL;
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (capture) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = si.hStdError = wr;
    }
    PROCESS_INFORMATION pi;
    wchar_t *wcmd = wide(cmdline), *wdir = dir && *dir ? wide(dir) : NULL;
    BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, capture, capture ? CREATE_NO_WINDOW | CREATE_SUSPENDED : 0, NULL,
                             wdir, &si, &pi);
    free(wcmd);
    free(wdir);
    if (wr)
        CloseHandle(wr);                    /* the child's copy is the only writer: the pipe ends with it */
    if (!ok) {
        if (rd)
            CloseHandle(rd);
        return NULL;
    }
    AbProc *p = calloc(1, sizeof(*p));
    if (capture) {                          /* (in a job before it runs: its children too, for proc_kill) */
        p->job = CreateJobObjectW(NULL, NULL);
        if (p->job) {                       /* (a process may leave it, asking: Run's machine, QEMU, outlives a run) */
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
            li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_BREAKAWAY_OK;
            SetInformationJobObject(p->job, JobObjectExtendedLimitInformation, &li, sizeof(li));
        }
        if (p->job && !AssignProcessToJobObject(p->job, pi.hProcess)) {
            CloseHandle(p->job);
            p->job = NULL;
        }
        ResumeThread(pi.hThread);
    }
    CloseHandle(pi.hThread);
    p->proc = pi.hProcess;
    p->out = rd;
    p->eof = !capture;
    return p;
}

int proc_read(AbProc *p, char *buf, int n)
{
    if (p->eof)
        return -1;
    DWORD avail = 0;
    if (!PeekNamedPipe(p->out, NULL, 0, NULL, &avail, NULL)) {
        p->eof = 1;                         /* broken: the program ended and everything was read */
        return -1;
    }
    if (!avail)
        return 0;
    DWORD got = 0;
    if (!ReadFile(p->out, buf, avail < (DWORD)n ? avail : (DWORD)n, &got, NULL)) {
        p->eof = 1;
        return -1;
    }
    return (int)got;
}

int proc_done(AbProc *p, int *code)
{
    if (!p->eof || WaitForSingleObject(p->proc, 0) != WAIT_OBJECT_0)
        return 0;
    DWORD c = 0;
    GetExitCodeProcess(p->proc, &c);
    if (code)
        *code = (int)c;
    return 1;
}

/* a program whose input AESBuilder writes and whose output it reads (a language server); its errors to NUL */
struct AbProcIo {
    HANDLE proc, in, out;
    int eof;
};

AbProcIo *proc_start_io(const char *cmdline, const char *dir)
{
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE in_rd, in_wr, out_rd, out_wr;
    if (!CreatePipe(&in_rd, &in_wr, &sa, 0))
        return NULL;
    if (!CreatePipe(&out_rd, &out_wr, &sa, 1 << 20)) {
        CloseHandle(in_rd), CloseHandle(in_wr);
        return NULL;
    }
    SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in_rd, si.hStdOutput = out_wr, si.hStdError = nul;
    PROCESS_INFORMATION pi;
    wchar_t *wcmd = wide(cmdline), *wdir = dir && *dir ? wide(dir) : NULL;
    BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, wdir, &si, &pi);
    free(wcmd);
    free(wdir);
    CloseHandle(in_rd), CloseHandle(out_wr), CloseHandle(nul);
    if (!ok) {
        CloseHandle(in_wr), CloseHandle(out_rd);
        return NULL;
    }
    CloseHandle(pi.hThread);
    AbProcIo *p = calloc(1, sizeof(*p));
    p->proc = pi.hProcess, p->in = in_wr, p->out = out_rd;
    return p;
}

int proc_io_write(AbProcIo *p, const char *buf, size_t n)
{
    while (n) {
        DWORD put = 0;
        if (!WriteFile(p->in, buf, (DWORD)n, &put, NULL))
            return -1;
        buf += put, n -= put;
    }
    return 0;
}

int proc_io_read(AbProcIo *p, char *buf, int n)
{
    if (p->eof)
        return -1;
    DWORD avail = 0, got = 0;
    if (!PeekNamedPipe(p->out, NULL, 0, NULL, &avail, NULL)) {
        p->eof = 1;
        return -1;
    }
    if (!avail)
        return 0;
    if (!ReadFile(p->out, buf, avail < (DWORD)n ? avail : (DWORD)n, &got, NULL)) {
        p->eof = 1;
        return -1;
    }
    return (int)got;
}

void proc_io_free(AbProcIo *p, int kill)
{
    if (!p)
        return;
    CloseHandle(p->in);
    if (kill && WaitForSingleObject(p->proc, 1500) != WAIT_OBJECT_0)
        TerminateProcess(p->proc, 1);
    CloseHandle(p->out);
    CloseHandle(p->proc);
    free(p);
}

long long proc_disk_free(const char *dir)
{
    ULARGE_INTEGER n;
    wchar_t *w = wide(dir);
    BOOL ok = GetDiskFreeSpaceExW(w, &n, NULL, NULL);
    free(w);
    return ok ? (long long)n.QuadPart : -1;
}

/* the folder AESBuilder's program is in */
const char *proc_exe_dir(void)
{
    static char dir[AB_PATH];
    if (!dir[0]) {
        wchar_t w[MAX_PATH];
        DWORD n = GetModuleFileNameW(NULL, w, MAX_PATH);
        w[n < MAX_PATH ? n : MAX_PATH - 1] = 0;
        WideCharToMultiByte(CP_UTF8, 0, w, -1, dir, sizeof(dir), NULL, NULL);
        char *s = strrchr(dir, '\\');
        if (s)
            *s = 0;
    }
    return dir;
}

void proc_kill(AbProc *p)
{
    if (!p)
        return;
    if (p->job)
        TerminateJobObject(p->job, 1);
    else
        TerminateProcess(p->proc, 1);
}

void proc_free(AbProc *p)
{
    if (!p)
        return;
    if (p->job)
        CloseHandle(p->job);
    if (p->out)
        CloseHandle(p->out);
    CloseHandle(p->proc);
    free(p);
}

/* AESBuilder's icon (src\aesbuilder.ico, the space bee of GemX's boot screen; resource 1 of the exe) on its windows:
 * the AES's window class has none (Windows' plain one on the title bar and the taskbar), so the class is given it
 * once one of its windows is there -- every window of it, then and after, has it. */
static BOOL CALLBACK icon_window(HWND hw, LPARAM lp)
{
    wchar_t cls[64];
    if (!GetClassNameW(hw, cls, 64) || wcscmp(cls, L"AESXCLWindow"))
        return TRUE;
    *(HWND *)lp = hw;
    return FALSE;
}

void proc_app_icon(void)
{
    static int done;
    if (done)
        return;
    HWND hw = NULL;
    EnumThreadWindows(GetCurrentThreadId(), icon_window, (LPARAM)&hw);
    if (!hw)
        return;                             /* (not yet: asked again at the next ab_update) */
    done = 1;
    HINSTANCE me = GetModuleHandleW(NULL);
    HICON big = LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
                           GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON small = LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                             GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!big)
        return;
    SetClassLongPtrW(hw, GCLP_HICON, (LONG_PTR)big);
    SetClassLongPtrW(hw, GCLP_HICONSM, (LONG_PTR)(small ? small : big));
    SendMessageW(hw, WM_SETICON, ICON_BIG, (LPARAM)big);
    SendMessageW(hw, WM_SETICON, ICON_SMALL, (LPARAM)(small ? small : big));
}

#endif
