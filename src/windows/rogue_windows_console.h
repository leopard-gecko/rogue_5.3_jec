/* Rogue 5.3 JEC: Windows Terminal / PDCursesMod VT console boundary.
 * This API deliberately exposes no Win32 or curses types to game code.
 * Source text and UTF-8 editor behavior are owned by the existing JEC code.
 */
#ifndef ROGUE53_WINDOWS_CONSOLE_H
#define ROGUE53_WINDOWS_CONSOLE_H
#ifdef _WIN32
void jec_win_console_prepare(void);
void jec_win_console_restore(void);
/* Send DECSCUSR 0 before returning control to Windows Terminal. */
void jec_win_console_restore_cursor(void);
/* Reverse-video score highlight, only when output is an interactive VT console. */
void jec_win_console_score_reverse(int enabled);
/* Clear the former curses viewport before printing a game-over score.
 * No effect for redirected output; never used by `-s`. */
void jec_win_console_score_clear(void);
/* PDCurses may change the console mode during initscr(): re-enable VT. */
void jec_win_console_enable_vt(void);
/* Read a single UTF-8 byte; -1 for EOF or a timed-out read.
 * timeout_ms == -1 blocks; >= 0 gives an upper limit in milliseconds.
 * Caller always handles UTF-8 scalar assembly, not this module. */
int jec_win_read_byte_timeout(int timeout_ms);
int jec_win_read_byte(void);
/* VT-only repair of supplementary-plane characters inside a refreshed
 * overlay. The renderer saves/restores the physical cursor around these
 * writes; the ordinary curses cursor remains solely PDCursesMod-owned. */
int jec_win_console_nonbmp_begin(void);
void jec_win_console_nonbmp_cell(int row, int column, unsigned int scalar);
void jec_win_console_nonbmp_end(void);
/* Windows curses-side UTF-8 writer (nbytes is a byte count). This is
 * implemented with the PDCurses-dependent refresh adapter, not here. */
int jec_win_waddnstr_utf8(void *window, const char *text, int nbytes);
/* While editing text, arrow/Home/End/Delete keys arrive as ANSI sequences;
 * elsewhere arrow and numeric keypad directions map to Rogue's h/j/k/l etc. */
void jec_win_set_edit_mode(int on);
/* Windows-only redraw wrapper used to suppress cursor flicker while
 * PDCursesMod paints the screen. The logical cursor position remains under
 * curses control; only the physical terminal cursor is masked temporarily. */
int jec_win_refresh_window(void *win);
/* The console bridge remains independent of curses and can be tested via
 * make win-api-check without installing PDCursesMod. */
void jec_win_console_refresh_begin(void);
/* Do not move the physical terminal cursor here: PDCurses owns its
 * location. Only restore visibility and shape after redraw. */
void jec_win_console_refresh_end(int redraw_ok);
/* After curses refresh, set the VT cursor to the logical cell position.
 * This keeps the Windows IME candidate window attached to the editor.
 * The console service also handles interactive mintty VT pipes. */
void jec_win_console_edit_cursor_at(int row, int column);
/* PDCursesMod may hide/reset the cursor on refresh. Restore it before input. */
void jec_win_console_show_input_cursor(void);
/* Route ordinary refresh calls through the flicker-masking wrapper. */
#define refresh() jec_win_refresh_window(stdscr)
#define wrefresh(win) jec_win_refresh_window((win))
#endif
#endif
