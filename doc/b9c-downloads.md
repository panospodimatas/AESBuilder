# B9c: the sysroots' downloads

**Downloaded 2026-12-09** (the user: "Yes, download all"): the 140 files below, 208 MB, into
`D:\claudelocal\sysroots\dl\<cpu>\`, every size as listed; unpacked by `tools\unpack-sysroot.py` into
`D:\claudelocal\sysroots\<target>\` (FreeBSD's with `--objcopy`: its crt files' debug sections are zlib-compressed,
which our lld cannot read). A C program (libm, pthread; on Linux also cairo) and a C++ one (iostream, string,
vector) built against all eight: the right CPU and loader each.

Every file below needed the user's yes before it is fetched. Names, versions and sizes were read from
Debian's madison and with HTTP HEAD requests on 2026-12-09; a security update may change a version by then.

## Debian 12 (bookworm): linux-x64 (amd64), linux-x32 (i386), linux-arm64 (arm64), linux-arm32 (armhf)

**core** (C and C++: glibc 2.36, kernel headers 6.1, GCC 12's libgcc and libstdc++) and **gui** (the shared
libraries libaesxcl.so needs at link time: cairo, freetype, fribidi, fontconfig, X11 and theirs; no -dev
packages, AESXCL's own headers do not include theirs).

| set | package | version | amd64 | i386 | arm64 | armhf |
|---|---|---|--:|--:|--:|--:|
| core | libc6 | 2.36-9+deb12u15 | 2692 KB | 2566 KB | 2273 KB | 2097 KB |
| core | libc6-dev | 2.36-9+deb12u15 | 1859 KB | 1683 KB | 1402 KB | 1240 KB |
| core | linux-libc-dev | 6.1.194-1 | 2492 KB | 2492 KB | 2468 KB | 2454 KB |
| core | libcrypt1 | 4.4.33-2 | 87 KB | 93 KB | 88 KB | 93 KB |
| core | libcrypt-dev | 4.4.33-2 | 115 KB | 123 KB | 118 KB | 122 KB |
| core | libgcc-s1 | 12.2.0-14+deb12u1 | 49 KB | 58 KB | 34 KB | 36 KB |
| core | libgcc-12-dev | 12.2.0-14+deb12u1 | 2380 KB | 2373 KB | 933 KB | 724 KB |
| core | libstdc++6 | 12.2.0-14+deb12u1 | 598 KB | 646 KB | 544 KB | 507 KB |
| core | libstdc++-12-dev | 12.2.0-14+deb12u1 | 1999 KB | 2052 KB | 1960 KB | 2036 KB |
| gui | libcairo2 | 1.16.0-7 | 561 KB | 612 KB | 514 KB | 481 KB |
| gui | libfreetype6 | 2.12.1+dfsg-5+deb12u4 | 388 KB | 399 KB | 359 KB | 323 KB |
| gui | libfribidi0 | 1.0.8-2.1 | 63 KB | 64 KB | 63 KB | 62 KB |
| gui | libfontconfig1 | 2.14.1-4 | 377 KB | 389 KB | 372 KB | 359 KB |
| gui | libx11-6 | 1.8.4-2+deb12u2 | 742 KB | 764 KB | 718 KB | 679 KB |
| gui | libxext6 | 1.3.4-1+b1 | 52 KB | 54 KB | 51 KB | 47 KB |
| gui | libxrender1 | 0.9.10-1.1 | 32 KB | 33 KB | 31 KB | 29 KB |
| gui | libxcb1 | 1.15-1 | 141 KB | 145 KB | 139 KB | 137 KB |
| gui | libxcb-render0 | 1.15-1 | 112 KB | 113 KB | 112 KB | 112 KB |
| gui | libxcb-shm0 | 1.15-1 | 103 KB | 103 KB | 103 KB | 103 KB |
| gui | libxau6 | 1.0.9-1 | 19 KB | 20 KB | 19 KB | 19 KB |
| gui | libxdmcp6 | 1.1.2-3 | 26 KB | 26 KB | 25 KB | 24 KB |
| gui | libbsd0 | 0.11.7-2 | 115 KB | 118 KB | 112 KB | 110 KB |
| gui | libmd0 | 1.0.4-2 | 29 KB | 30 KB | 29 KB | 28 KB |
| gui | libpixman-1-0 | 0.42.2-1 | 533 KB | 535 KB | 459 KB | 454 KB |
| gui | libpng16-16 | 1.6.39-2+deb12u6 | 271 KB | 278 KB | 264 KB | 254 KB |
| gui | zlib1g | 1.2.13.dfsg-1+deb12u1 | 85 KB | 81 KB | 81 KB | 72 KB |
| gui | libbrotli1 | 1.0.9-2+deb12u1 | 268 KB | 268 KB | 260 KB | 263 KB |
| gui | libexpat1 | 2.5.0-1+deb12u5 | 105 KB | 106 KB | 90 KB | 84 KB |
| | **total** | | **15.9 MB** | **15.8 MB** | **13.3 MB** | **12.6 MB** |

All four: 57.7 MB in 112 files. From `deb.debian.org/debian/pool/main/` (`security.debian.org/debian-security/pool/updates/main/` for
libc6, libc6-dev, linux-libc-dev, zlib1g and the others whose newest version is a security update): each file's
URL is in `tools/sysroots.tsv`.

## FreeBSD 14.5 (14.5-RELEASE-p5): freebsd-x64 (amd64), freebsd-x32 (i386), freebsd-arm64 (aarch64), freebsd-arm32 (armv7)

**Base** (libc, libthr, libm, libc++, crt files, compiler-rt, /usr/include): the base system's own packages from
`pkg.freebsd.org/FreeBSD:14:<cpu>/base_release_5/`, the same names for all four CPUs (armv7 has no base.txz,
only a 417 MB SD-card image, so the packages are used for all four alike). Which package holds which headers is
inferred from their names: if a header is missing after unpacking, one more -dev package is needed.

| package | amd64 | i386 | aarch64 | armv7 |
|---|--:|--:|--:|--:|
| FreeBSD-clibs-14.5p5.pkg | 1.6 MB | 1.5 MB | 1.5 MB | 1.4 MB |
| FreeBSD-clibs-dev-14.5p5.pkg | 15.7 MB | 14.4 MB | 15.7 MB | 15.6 MB |
| FreeBSD-runtime-14.5p5.pkg | 2.4 MB | 2.4 MB | 2.2 MB | 2.2 MB |
| FreeBSD-runtime-dev-14.5p5.pkg | 3.6 MB | 3.7 MB | 3.5 MB | 3.9 MB |
| FreeBSD-libcompiler_rt-dev-14.5p5.pkg | 0.2 MB | 0.1 MB | 0.2 MB | 0.1 MB |
| FreeBSD-utilities-dev-14.5p5.pkg | 6.4 MB | 6.0 MB | 5.7 MB | 4.2 MB |
| **total** | **30.0 MB** | **28.1 MB** | **28.8 MB** | **27.5 MB** |

All four: 114.4 MB in 24 files.

**GUI libraries** (cairo, freetype2, fribidi, fontconfig, libX11, libXext, libXrender, libxcb and theirs: on
FreeBSD cairo also brings glib20 and gettext's libintl) come from the ports' packages, whose names carry
versions that only the repository's index gives. So first the index, one per CPU, then the list of packages from it:

| file | amd64 | i386 | aarch64 | armv7 |
|---|--:|--:|--:|--:|
| `pkg.freebsd.org/FreeBSD:14:<cpu>/quarterly/packagesite.pkg` | 9.1 MB | 8.4 MB | 8.8 MB | 9.0 MB |

All four: 35.2 MB. The packages' own names and sizes are listed from it for a second yes.

## In all

Now: Debian 57.7 MB + FreeBSD base 114.4 MB + FreeBSD index 35.2 MB = 207.3 MB in 140 files. Then FreeBSD's GUI
packages, listed from the index.

## Second list: FreeBSD's GUI packages (from the index)

**Downloaded 2026-12-09** (the user: "Yes, download"): 92 files, every size as listed, into
`D:\claudelocal\sysroots\dl\<cpu>\gui\`; unpacked into the four FreeBSD sysroots (`usr\local`). A C program
linked with `-L<sysroot>\usr\local\lib -Wl,-rpath-link,<sysroot>\usr\local\lib -l:libcairo.so.2` for all four
CPUs, every library cairo needs found.

`tools\list-freebsd-gui.py` reads each CPU's index: cairo, freetype2, fribidi, fontconfig, libX11, libXext,
libXrender and what they need, without Python (glib's scripts' alone: python3xx, py3xx-packaging, mpdecimal,
readline, 37 MB a CPU). 23 packages a CPU, the same names for all four: brotli, cairo, expat, fontconfig,
freetype2, fribidi, gettext-runtime, glib, indexinfo, libffi, libiconv, libinotify, libX11, libXau, libxcb,
libXdmcp, libXext, libXrender, lzo2, pcre2, pixman, png, xorgproto. Each file's URL and size: `tools/sysroots.tsv`
(set `freebsd-gui`).

| CPU | amd64 | i386 | aarch64 | armv7 |
|---|--:|--:|--:|--:|
| size | 20.3 MB | 20.3 MB | 19.8 MB | 19.3 MB |

All four: 79.6 MB in 92 files. The biggest (amd64): glib 10.8 MB, libX11 1.7 MB, pcre2 1.5 MB, freetype2 1.2 MB,
libxcb 1.1 MB.
