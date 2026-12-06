/* Win32 launch/session services. These interfaces have no curses types. */
#ifndef ROGUE53_WINDOWS_LIFECYCLE_H
#define ROGUE53_WINDOWS_LIFECYCLE_H
#ifdef _WIN32
/* Conservative classification; shell-owned terminals are never resized. */
int jec_win_is_direct_launch(void);
void jec_win_resize_direct_launch(void);
/* Retry classification and request the same size after initscr(). */
void jec_win_retry_direct_launch_resize(void);
/* Only shows a menu when a safe-looking default save exists.
 * Return -1 for Quit, 0 for a new game, 1 for a selected save.
 * Caller frees *selected with CRT free, never rg_free. */
int jec_win_select_saved_game(const char *default_path, char **selected);
/* Run the shell from COMSPEC and wait for its exit; 0 on success. */
int jec_win_shell_escape(void);
/* For direct Explorer launches after the final score or error output. */
void jec_win_wait_before_exit(void);
#endif
#endif
