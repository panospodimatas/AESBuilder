/* AESBuilder: what differs between the systems it runs on -- Windows, and GemX (B10a: POSIX, so Linux's and the
 * BSDs' too): the path separator, a program's suffix, MSVCRT's names for POSIX's.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef AB_PORT_H
#define AB_PORT_H

#ifdef _WIN32
#define AB_SEP "\\"
#define AB_SEPC '\\'
#define AB_EXE ".exe"
#define AB_HOME "USERPROFILE"
#define AB_PROJECTS "Documents" AB_SEP "AESBuilder"     /* (New Project's folder, in the home's) */
#define AB_NATIVE_NAME "windows-x64"                    /* the system AESBuilder runs on: its own target */
#define AB_NATIVE_TITLE "Windows 64-bit"
#define AB_NATIVE_GUI(gui) ((gui) ? " -mwindows" : " -mconsole")
#define AB_CMD ".cmd"                                   /* the SDK's wrappers: bin\aesxcl-cc.cmd ... */
#define AB_SH_BEGIN "cmd.exe /d /s /c \""              /* a command line with quotes of its own, for cmd.exe */
#define AB_SH_END "\""
#define AB_NOCOLOR "-fno-color-diagnostics"             /* (the native compiler's: clang's) */
#define AB_NATIVE_SUFFIX(gui) ((void)(gui), "")      /* (the project's own output name) */
#else
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#define AB_SEP "/"
#define AB_SEPC '/'
#define AB_EXE ""
#define AB_HOME "HOME"
#define AB_PROJECTS "Developer"                         /* (GemX's ~/Developer: a person's own programs) */
#if defined(__MINT__)                                   /* (Atari TOS under FreeMiNT, B13: native programs only) */
#define AB_NATIVE_NAME "tos-m68k"
#define AB_NATIVE_TITLE "Atari TOS"
#define AB_NOCOLOR "-fdiagnostics-color=never"         /* (FreeMiNT's GCC) */
#define AB_NATIVE_SUFFIX(gui) ((gui) ? ".PRG" : ".TOS")  /* (a GEM program, a console one) */
#elif defined(__aarch64__)
#define AB_NATIVE_NAME "gemx-arm64"
#define AB_NATIVE_TITLE "GemX arm64"
#elif defined(__arm__)
#define AB_NATIVE_NAME "gemx-arm32"
#define AB_NATIVE_TITLE "GemX arm32"
#else
#define AB_NATIVE_NAME "gemx-x64"
#define AB_NATIVE_TITLE "GemX x64"
#endif
#define AB_NATIVE_GUI(gui) ((void)(gui), "")
#define AB_CMD ""                                       /* (the system's aesxcl-cc, a shell script) */
#define AB_SH_BEGIN ""                                  /* (proc_posix.c: /bin/sh -c already) */
#define AB_SH_END ""
#ifndef AB_NOCOLOR
#define AB_NOCOLOR "-fno-color-diagnostics"
#define AB_NATIVE_SUFFIX(gui) ((void)(gui), "")
#endif
#define AB_SYS_TARGETS "/System/share/aesxcl/targets"    /* (GemX's kits: its Developer component, B10c/d) */
#define _getcwd getcwd
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _mkdir(d) mkdir((d), 0755)
#define _getpid getpid
#define _access access
#define _strdup strdup
#define strtok_s strtok_r
#define _putenv_s(n, v) setenv((n), (v), 1)
#ifdef __MINT__                                         /* (MiNTLib: no C11 timespec_get, utimes not utimensat) */
#include <sys/time.h>
#include <time.h>
#ifndef TIME_UTC
#define TIME_UTC 1
static inline int ab_timespec_get(struct timespec *ts, int base)
{
    return clock_gettime(CLOCK_REALTIME, ts) ? 0 : base;
}
#define timespec_get ab_timespec_get
#endif
#endif
#endif

#endif
