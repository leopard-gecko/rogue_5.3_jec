/* Rogue 5.3 JEC -- Windows-only score/save file operations.
 * Never replace POSIX security checks with no-op compatibility macros.
 * The game-state serializer and score ranking code remain in their
 * original 5.3 modules. All names crossing this boundary are UTF-8.
 */
#ifndef ROGUE53_WINDOWS_STORAGE_H
#define ROGUE53_WINDOWS_STORAGE_H
#ifdef _WIN32
#include <stddef.h>
#include <stdio.h>

/* Returns a CRT descriptor for the actual opened, validated file.
 * Ownership transfers to the caller (fdopen/fclose in score()). */
int jec_win_score_open(const char *path, int *multiple_names);
int jec_win_score_lock(int fd);
void jec_win_score_unlock(int fd);
int jec_win_score_sync(FILE *stream);

int jec_win_path_exists(const char *utf8);
/* A temporary file is created with CREATE_NEW in the target directory.
 * The returned stream owns the descriptor; caller must fclose it. */
FILE *jec_win_save_begin(const char *destination, char *tmp, size_t capacity);
int jec_win_save_sync(FILE *stream);
int jec_win_save_commit(const char *tmp, const char *destination);
void jec_win_save_discard(const char *tmp);

/* A save is opened with read/write/delete rights, needed for handle-based
 * one-use deletion. Existing save data is not altered until validated.
 * The returned CRT descriptor is owned by the caller. */
int jec_win_save_open(const char *name);
int jec_win_save_validate(const char *name, int fd);
int jec_win_save_consume(const char *name, int fd);

/* Stable user identity for Rogue's per-user score filtering. This is not
 * intended to be a Windows security credential or POSIX uid. */
unsigned int jec_win_score_user_id(void);
#endif
#endif
