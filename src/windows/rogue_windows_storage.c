/* Unicode and safe file-access boundary for Rogue 5.3 JEC on Windows.
 * Path names are UTF-8 inside the game, UTF-16 at the Win32 boundary.
 * Handles are validated rather than synthesizing Unix inode/uid values.
 * Cooperative score locking uses LockFileEx on the score-file handle.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "rogue_windows.h"
#include "rogue_windows_storage.h"

/* Convert the most important Win32 errors to CRT errors; never treat an
 * untranslatable Win32 failure as success. */
static void win_errno(DWORD code)
{
    switch (code) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND:
        errno = ENOENT; break;
    case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS:
        errno = EEXIST; break;
    case ERROR_ACCESS_DENIED: case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION: case ERROR_PRIVILEGE_NOT_HELD:
        errno = EACCES; break;
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL:
        errno = ENOSPC; break;
    case ERROR_NOT_ENOUGH_MEMORY: case ERROR_OUTOFMEMORY:
        errno = ENOMEM; break;
    case ERROR_INVALID_NAME: case ERROR_INVALID_PARAMETER:
        errno = EINVAL; break;
    default: errno = EIO; break;
    }
}

static int file_info(HANDLE h, BY_HANDLE_FILE_INFORMATION *info)
{
    if (h == INVALID_HANDLE_VALUE || GetFileType(h) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(h, info)) {
        errno = EPERM;
        return 0;
    }
    /* Reject reparse points (including symlinks) and hard links. */
    if ((info->dwFileAttributes &
         (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info->nNumberOfLinks != 1) {
        errno = EPERM;
        return 0;
    }
    return 1;
}

static int same_file(const BY_HANDLE_FILE_INFORMATION *a,
                     const BY_HANDLE_FILE_INFORMATION *b)
{
    return a->dwVolumeSerialNumber == b->dwVolumeSerialNumber &&
           a->nFileIndexHigh == b->nFileIndexHigh &&
           a->nFileIndexLow == b->nFileIndexLow;
}

/* Open the final path itself, never follow its final reparse point. */
static HANDLE open_existing(const wchar_t *path, DWORD rights)
{
    return CreateFileW(path, rights,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT, NULL);
}

static int checked_fd(HANDLE h, int flags)
{
    int fd;
    BY_HANDLE_FILE_INFORMATION info;
    if (!file_info(h, &info)) { CloseHandle(h); return -1; }
    fd = _open_osfhandle((intptr_t)h, flags | _O_BINARY);
    if (fd < 0) CloseHandle(h);
    return fd;
}

int jec_win_score_open(const char *path, int *multiple_names)
{
    wchar_t *wide = jec_win_to_wide(path);
    HANDLE h;
    DWORD error;
    BY_HANDLE_FILE_INFORMATION info;
    int fd;
    memset(&info, 0, sizeof info);
    if (multiple_names) *multiple_names = 0;
    if (!wide) return -1;
    h = open_existing(wide, GENERIC_READ | GENERIC_WRITE);
    if (h == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND) {
            free(wide); win_errno(error); return -1;
        }
        /* No truncation, never replace a preexisting file/link. */
        h = CreateFileW(wide, GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                        NULL);
        if (h == INVALID_HANDLE_VALUE &&
            (GetLastError() == ERROR_FILE_EXISTS || GetLastError() == ERROR_ALREADY_EXISTS))
            h = open_existing(wide, GENERIC_READ | GENERIC_WRITE);
    }
    free(wide);
    if (h == INVALID_HANDLE_VALUE) { win_errno(GetLastError()); return -1; }
    if (!file_info(h, &info)) {
        if (multiple_names && info.nNumberOfLinks > 1)
            *multiple_names = 1;
        CloseHandle(h);
        return -1;
    }
    fd = _open_osfhandle((intptr_t)h, _O_RDWR | _O_BINARY);
    if (fd < 0) CloseHandle(h);
    return fd;
}

int jec_win_score_lock(int fd)
{
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    OVERLAPPED o;
    int tries;
    if (h == INVALID_HANDLE_VALUE) { errno = EBADF; return 0; }
    memset(&o, 0, sizeof o);
    for (tries = 0; tries < 6; ++tries) {
        if (LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                       0, 0xffffffffU, 0xffffffffU, &o))
            return 1;
        if (GetLastError() != ERROR_LOCK_VIOLATION || tries == 5)
            break;
        Sleep(200);
    }
    win_errno(GetLastError());
    return 0;
}

void jec_win_score_unlock(int fd)
{
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    OVERLAPPED o;
    if (h == INVALID_HANDLE_VALUE) return;
    memset(&o, 0, sizeof o);
    (void)UnlockFileEx(h, 0, 0xffffffffU, 0xffffffffU, &o);
}

int jec_win_score_sync(FILE *stream)
{
    if (fflush(stream) != 0) return 0;
    return _commit(_fileno(stream)) == 0;
}

int jec_win_path_exists(const char *path)
{
    wchar_t *wide = jec_win_to_wide(path);
    DWORD a;
    if (!wide) return 0;
    a = GetFileAttributesW(wide);
    free(wide);
    return a != INVALID_FILE_ATTRIBUTES;
}

FILE *jec_win_save_begin(const char *destination, char *tmp, size_t capacity)
{
    unsigned char nonce[8];
    int attempt;
    HANDLE h;
    int fd;
    wchar_t *wide;
    FILE *stream;
    if (!destination || !tmp || capacity < 40) { errno = EINVAL; return NULL; }
    tmp[0] = '\0';
    for (attempt = 0; attempt < 16; ++attempt) {
        int len;
        if (BCryptGenRandom(NULL, nonce, sizeof nonce,
                            BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
            errno = EIO; return NULL;
        }
        len = snprintf(tmp, capacity,
                       "%s.jec-tmp-%02x%02x%02x%02x%02x%02x%02x%02x",
                       destination, nonce[0], nonce[1], nonce[2], nonce[3],
                       nonce[4], nonce[5], nonce[6], nonce[7]);
        if (len < 0 || (size_t)len >= capacity) { errno = ENAMETOOLONG; return NULL; }
        wide = jec_win_to_wide(tmp);
        if (!wide) return NULL;
        h = CreateFileW(wide, GENERIC_READ | GENERIC_WRITE,
                        0, NULL, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                        NULL);
        free(wide);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD error = GetLastError();
            if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
                continue;
            win_errno(error); return NULL;
        }
        fd = _open_osfhandle((intptr_t)h, _O_RDWR | _O_BINARY);
        if (fd < 0) { CloseHandle(h); return NULL; }
        stream = _fdopen(fd, "wb");
        if (!stream) { _close(fd); return NULL; }
        return stream;
    }
    errno = EEXIST;
    return NULL;
}

int jec_win_save_sync(FILE *stream)
{
    if (fflush(stream) != 0) return 0;
    return _commit(_fileno(stream)) == 0;
}

int jec_win_save_commit(const char *tmp, const char *destination)
{
    wchar_t *src = jec_win_to_wide(tmp);
    wchar_t *dst = jec_win_to_wide(destination);
    DWORD attrs;
    int result = 0;
    if (!src || !dst) goto done;
    attrs = GetFileAttributesW(dst);
    if (attrs != INVALID_FILE_ATTRIBUTES &&
        (attrs & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
        errno = EPERM;
        goto done;
    }
    if (MoveFileExW(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        result = 1;
    else
        win_errno(GetLastError());
done:
    free(src);
    free(dst);
    return result;
}

void jec_win_save_discard(const char *tmp)
{
    wchar_t *wide = jec_win_to_wide(tmp);
    if (wide) { (void)DeleteFileW(wide); free(wide); }
}

int jec_win_save_open(const char *name)
{
    wchar_t *wide = jec_win_to_wide(name);
    HANDLE h;
    OVERLAPPED lock_position;
    int fd;
    if (!wide) return -1;
    /* DELETE right is required for one-use deletion by handle.  The file is
     * not changed until the complete save payload and dimensions validate. */
    h = open_existing(wide, GENERIC_READ | GENERIC_WRITE | DELETE);
    free(wide);
    if (h == INVALID_HANDLE_VALUE) { win_errno(GetLastError()); return -1; }
    /* Prevent two simultaneous instances from loading the same save and
     * both continuing before either one can consume it. The lock is held
     * for the entire restore and released when close(fd) closes the handle. */
    memset(&lock_position, 0, sizeof lock_position);
    if (!LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                    0, 0xffffffffU, 0xffffffffU, &lock_position)) {
        DWORD error = GetLastError();
        CloseHandle(h);
        win_errno(error);
        return -1;
    }
    fd = checked_fd(h, _O_RDWR);
    return fd;
}

/* The actual handle must still refer to the same file as its named path.
 * FileDispositionInfo operates on the verified handle, not the path, so a
 * concurrent path swap cannot cause deletion of a different target. */
int jec_win_save_validate(const char *name, int fd)
{
    wchar_t *wide = jec_win_to_wide(name);
    HANDLE h = (HANDLE)_get_osfhandle(fd), named;
    BY_HANDLE_FILE_INFORMATION opened_info, named_info;
    int ok;
    if (!wide || h == INVALID_HANDLE_VALUE) { free(wide); return 0; }
    named = open_existing(wide, FILE_READ_ATTRIBUTES);
    free(wide);
    if (named == INVALID_HANDLE_VALUE) return 0;
    ok = file_info(h, &opened_info) && file_info(named, &named_info) &&
         same_file(&opened_info, &named_info);
    CloseHandle(named);
    return ok;
}

int jec_win_save_consume(const char *name, int fd)
{
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    FILE_DISPOSITION_INFO info;
    LARGE_INTEGER zero;
    if (!jec_win_save_validate(name, fd)) return 0;
    /* First request deletion on the same handle that was validated/read.
     * Only after the kernel accepts deletion do we truncate its contents.
     * Failure to delete leaves the save bytes untouched. */
    info.DeleteFile = TRUE;
    if (!SetFileInformationByHandle(h, FileDispositionInfo, &info, sizeof info)) {
        win_errno(GetLastError());
        return 0;
    }
    zero.QuadPart = 0;
    if (SetFilePointerEx(h, zero, NULL, FILE_BEGIN))
        (void)SetEndOfFile(h);
    /* Original Rogue treats successful unlink as its commit point. */
    return 1;
}

unsigned int jec_win_score_user_id(void)
{
    HANDLE token = NULL;
    TOKEN_USER *user = NULL;
    DWORD bytes = 0;
    const unsigned char *sid;
    DWORD i, length;
    uint32_t hash = UINT32_C(2166136261);
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return 0;
    (void)GetTokenInformation(token, TokenUser, NULL, 0, &bytes);
    if (bytes) user = (TOKEN_USER *)malloc(bytes);
    if (user && GetTokenInformation(token, TokenUser, user, bytes, &bytes)) {
        sid = (const unsigned char *)user->User.Sid;
        length = GetLengthSid(user->User.Sid);
        for (i = 0; i < length; ++i) {
            hash ^= sid[i]; hash *= UINT32_C(16777619);
        }
    } else hash = 0;
    free(user);
    CloseHandle(token);
    return (unsigned int)hash;
}
