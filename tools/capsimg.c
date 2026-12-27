/* capsimg.c - a capsimg.dll that reads no image, for the Hatari of AESBuilder's Atari package.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Hatari's Windows program does not start without a capsimg.dll: it reads IPF and CTR floppy images, whose own
 * library is not free software.  AESBuilder uses no floppy, so this one starts, gives a version and refuses every
 * image; Hatari then says it cannot read that floppy.  (tools\make-packages.py builds it; written from the calls in
 * Hatari's src/floppy_ipf.c.) */
#define API __declspec(dllexport)
enum { OK = 0, UNSUPPORTED = 1 };

API int CAPSInit(void) { return OK; }
API int CAPSExit(void) { return OK; }
API int CAPSGetVersionInfo(unsigned *v, unsigned flag)      /* type, release, revision, flags */
{
    (void)flag;
    if (v)
        v[1] = 5, v[2] = 1, v[3] = 0;
    return OK;
}
API int CAPSAddImage(void) { return -1; }
API int CAPSRemImage(int id) { (void)id; return -1; }
API int CAPSGetImageTypeMemory(void *p, unsigned n) { (void)p, (void)n; return 0; }     /* (not one it knows) */
API int CAPSLockImageMemory(int id, void *p, unsigned n, unsigned f) { (void)id, (void)p, (void)n, (void)f; return UNSUPPORTED; }
API int CAPSUnlockImage(int id) { (void)id; return -1; }
API int CAPSLoadImage(int id, unsigned f) { (void)id, (void)f; return UNSUPPORTED; }
API int CAPSGetImageInfo(void *p, int id) { (void)p, (void)id; return UNSUPPORTED; }
API const char *CAPSGetPlatformName(unsigned id) { (void)id; return "?"; }
API int CAPSLockTrack(void *t, int id, unsigned c, unsigned h, unsigned f) { (void)t, (void)id, (void)c, (void)h, (void)f; return UNSUPPORTED; }
API int CAPSSetRevolution(int id, unsigned n) { (void)id, (void)n; return UNSUPPORTED; }
API int CAPSFdcInit(void *fdc) { (void)fdc; return OK; }
API void CAPSFdcReset(void *fdc) { (void)fdc; }
API void CAPSFdcEmulate(void *fdc, unsigned n) { (void)fdc, (void)n; }
API unsigned CAPSFdcRead(void *fdc, unsigned a) { (void)fdc, (void)a; return 0; }
API void CAPSFdcWrite(void *fdc, unsigned a, unsigned d) { (void)fdc, (void)a, (void)d; }
API int CAPSFdcInvalidateTrack(void *fdc, int drive) { (void)fdc, (void)drive; return OK; }
