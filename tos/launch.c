/* LAUNCH.TTP (tos\test.py --zip): AES-X's autorun starts programs on D: only; this one, on D:, becomes its first
 * argument (a program anywhere: C:\AESBUILD\AESBUILD.PRG, the zip's), run in that program's folder, with the rest
 * as its arguments -- its output, its environment and its process autorun's.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "launch: PROGRAM [ARGS]\n");
        return 2;
    }
    char dir[256];
    snprintf(dir, sizeof(dir), "%s", argv[1]);
    char *bs = strrchr(dir, '\\'), *fs = strrchr(dir, '/'), *sep = fs && (!bs || fs > bs) ? fs : bs;
    if (sep) {
        sep[1] = 0;
        chdir(dir);
    }
    execv(argv[1], argv + 1);
    perror(argv[1]);
    return 127;
}
