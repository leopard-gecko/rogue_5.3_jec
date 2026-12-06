/* Rogue 5.3 JEC -- isolated Win32 Unicode boundary, phase 1.
 * Exposes UTF-8 names, never Windows/CRT native codepage strings.
 * This is NOT a POSIX emulation layer for score locking or save consumption.
 */
#ifndef ROGUE53_WINDOWS_H
#define ROGUE53_WINDOWS_H
#ifdef _WIN32
#include <stdio.h>
#include <stddef.h>
#include <wchar.h>
#include <sys/stat.h>

/* Returned allocations are made with CRT malloc and freed with CRT free.
 * Do not pass them to the 1983 game's rg_free allocator. */
char *jec_win_env_utf8(const wchar_t *name);
char *jec_win_arg_utf8(int index);
char *jec_win_username_utf8(void);
char *jec_win_profile_utf8(void);
void jec_win_free(void *ptr);
wchar_t *jec_win_to_wide(const char *utf8);
char *jec_win_to_utf8(const wchar_t *wide);

/* Handle UTF-8 paths through UCRT wide-path APIs.  The score and save
 * security protocols require separate APIs and are not replaced here. */
FILE *jec_win_fopen_utf8(const char *path, const wchar_t *mode);
int jec_win_stat_utf8(const char *path, struct _stat64 *out);
int jec_win_unlink_utf8(const char *path);
int jec_win_rename_utf8(const char *oldpath, const char *newpath);
int jec_win_chmod_utf8(const char *path, int mode);
#endif
#endif
