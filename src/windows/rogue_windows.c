/* Rogue 5.3 JEC Windows-only Unicode bridge.
 * Reuses the established design of Rogue 5.4.5 JEC's Win32 services:
 * convert only at the Win32/UCRT edge; never parse Japanese UTF-8 as ANSI.
 * This module deliberately does not fake POSIX stat identity/locks.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <lmcons.h>
#include <io.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "rogue_windows.h"

void jec_win_free(void *ptr) { free(ptr); }

wchar_t *jec_win_to_wide(const char *utf8)
{
    wchar_t *out;
    int count;
    if (!utf8) { errno = EINVAL; return NULL; }
    count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
    if (count <= 0) { errno = EINVAL; return NULL; }
    out = (wchar_t *)malloc((size_t)count * sizeof(*out));
    if (!out) { errno = ENOMEM; return NULL; }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, out, count) != count)
    { free(out); errno = EINVAL; return NULL; }
    return out;
}

char *jec_win_to_utf8(const wchar_t *wide)
{
    char *out;
    int bytes;
    if (!wide) { errno = EINVAL; return NULL; }
    bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, NULL, 0, NULL, NULL);
    if (bytes <= 0) { errno = EINVAL; return NULL; }
    out = (char *)malloc((size_t)bytes);
    if (!out) { errno = ENOMEM; return NULL; }
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, out, bytes, NULL, NULL) != bytes)
    { free(out); errno = EINVAL; return NULL; }
    return out;
}

char *jec_win_env_utf8(const wchar_t *name)
{
    DWORD n;
    wchar_t *wide;
    char *out;
    DWORD got;
    if (!name || !*name) { errno = EINVAL; return NULL; }
    SetLastError(ERROR_SUCCESS);
    n = GetEnvironmentVariableW(name, NULL, 0);
    if (n == 0 || n > 32767) return NULL;
    wide = (wchar_t *)malloc((size_t)n * sizeof(*wide));
    if (!wide) { errno = ENOMEM; return NULL; }
    got = GetEnvironmentVariableW(name, wide, n);
    if (got == 0 || got >= n) { free(wide); return NULL; }
    out = jec_win_to_utf8(wide);
    free(wide);
    return out;
}

char *jec_win_arg_utf8(int index)
{
    LPWSTR *argv;
    char *out = NULL;
    int argc = 0;
    if (index < 0) { errno = EINVAL; return NULL; }
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return NULL;
    if (index < argc) out = jec_win_to_utf8(argv[index]);
    LocalFree(argv);
    return out;
}

char *jec_win_username_utf8(void)
{
    DWORD chars = 0;
    wchar_t *wide;
    char *name;
    GetUserNameW(NULL, &chars);
    if (chars == 0 || chars > 32767) return NULL;
    wide = (wchar_t *)malloc((size_t)chars * sizeof(*wide));
    if (!wide) return NULL;
    name = GetUserNameW(wide, &chars) ? jec_win_to_utf8(wide) : NULL;
    free(wide);
    return name;
}

char *jec_win_profile_utf8(void)
{
    /* The known-folder API can be used in phase 3 if USERPROFILE is
     * unavailable or redirected; never silently use the CWD as HOME. */
    return jec_win_env_utf8(L"USERPROFILE");
}

FILE *jec_win_fopen_utf8(const char *path, const wchar_t *mode)
{
    wchar_t *wide;
    FILE *f;
    if (!mode) { errno = EINVAL; return NULL; }
    wide = jec_win_to_wide(path);
    if (!wide) return NULL;
    f = _wfopen(wide, mode);
    free(wide);
    return f;
}

int jec_win_stat_utf8(const char *path, struct _stat64 *st)
{
    int rc;
    wchar_t *wide = jec_win_to_wide(path);
    if (!wide || !st) { free(wide); errno = EINVAL; return -1; }
    rc = _wstat64(wide, st);
    free(wide);
    return rc;
}

int jec_win_unlink_utf8(const char *path)
{
    int rc;
    wchar_t *wide = jec_win_to_wide(path);
    if (!wide) return -1;
    rc = _wunlink(wide);
    free(wide);
    return rc;
}

int jec_win_rename_utf8(const char *oldpath, const char *newpath)
{
    int rc;
    wchar_t *oldwide = jec_win_to_wide(oldpath);
    wchar_t *newwide = jec_win_to_wide(newpath);
    if (!oldwide || !newwide)
    { free(oldwide); free(newwide); return -1; }
    rc = _wrename(oldwide, newwide);
    free(oldwide);
    free(newwide);
    return rc;
}

int jec_win_chmod_utf8(const char *path, int mode)
{
    int rc;
    wchar_t *wide = jec_win_to_wide(path);
    if (!wide) return -1;
    rc = _wchmod(wide, mode);
    free(wide);
    return rc;
}
