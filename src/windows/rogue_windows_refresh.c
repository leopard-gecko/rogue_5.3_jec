/* Rogue 5.3 JEC: Windows PDCursesMod refresh adapter.
 * The curses backend owns the terminal cursor's physical coordinates.
 * Unlike the former implementation, ordinary refreshes MUST NOT send
 * an absolute VT cursor position calculated from getyx()/getbegyx().
 * Those window-relative positions may be stale for Hw, curscr and other
 * transient windows. Only the UTF-8 input editor positions its IME cursor.
 */
#include <curses.h>
#include <stddef.h>
#include <string.h>
#include "../rogue.h"
#include "rogue_windows_console.h"
/* 32-bit PDCursesMod chtype reserves only 16 text bits, which cannot
 * represent U+1F34E. The standard 64-bit configuration has 21 text bits. */
#if defined(PDC_CHARTEXT_BITS) && PDC_CHARTEXT_BITS < 21
#error "Rogue 5.3 emoji rendering requires PDCursesMod 64-bit chtype (do not set CHTYPE_32)"
#endif

/* Emit a supplementary-plane scalar as one PDCurses chtype instead of
 * four independent narrow bytes. Ordinary UTF-8 text stays on waddnstr().
 * The caller has already imposed its terminal-cell width limit. */
int jec_win_waddnstr_utf8(void *window, const char *text, int nbytes)
{
    WINDOW *win = (WINDOW *)window;
    const unsigned char *s = (const unsigned char *)text;
    size_t len, at = 0, segment = 0;
    int result = OK;
    if (!win || !text || nbytes <= 0) return OK;
    len = strlen(text);
    if (len > (size_t)nbytes) len = (size_t)nbytes;
    while (at < len)
    {
        unsigned int cp;
        if (at + 4 <= len && s[at] >= 0xf0 && s[at] <= 0xf4 &&
            (s[at+1] & 0xc0) == 0x80 && (s[at+2] & 0xc0) == 0x80 &&
            (s[at+3] & 0xc0) == 0x80)
        {
            cp = ((unsigned int)(s[at] & 7) << 18) |
                 ((unsigned int)(s[at+1] & 63) << 12) |
                 ((unsigned int)(s[at+2] & 63) << 6) |
                 (unsigned int)(s[at+3] & 63);
            if (cp >= 0x10000U && cp <= 0x10ffffU)
            {
                if (at > segment && (waddnstr)(win, (const char *)s + segment,
                                               (int)(at - segment)) == ERR)
                    result = ERR;
                if ((waddch)(win, (chtype)cp) == ERR)
                    result = ERR;
                at += 4;
                segment = at;
                continue;
            }
        }
        at++;
    }
    if (at > segment && (waddnstr)(win, (const char *)s + segment,
                                  (int)(at - segment)) == ERR)
        result = ERR;
    return result;
}

/* Only repair the overlay window, as in 5.4 JEC. A normal dungeon redraw
 * must never acquire a new absolute cursor-position side effect. The VT
 * bridge saves and restores the physical cursor across affected cells. */
/* A PDCursesMod window keeps per-row change flags until wrefresh().
 * Save them before refresh so only rows actually redrawn by PDCurses are
 * corrected afterward. Otherwise every keypress would send the emoji's VT
 * replacement again, even if its line was completely unchanged. */
static void jec_win_repaint_overlay_nonbmp(WINDOW *win,
                                          const unsigned char *dirty_rows,
                                          int rows)
{
    int height, cols, beg_y, beg_x, y, x, prior_y, prior_x;
    int started = 0;
    if (win != Hw || rows <= 0) return;
    getmaxyx(win, height, cols);
    if (rows > height) rows = height;
    getbegyx(win, beg_y, beg_x);
    getyx(win, prior_y, prior_x);
    for (y = 0; y < rows; ++y)
    {
        if (dirty_rows != NULL && !dirty_rows[y]) continue;
        for (x = 0; x < cols; ++x)
        {
            unsigned int cp = (unsigned int)(mvwinch(win, y, x) & A_CHARTEXT);
            /* Avoid the last terminal column, whose implicit wrapping can
             * move the visible cursor despite our terminal save/restore. */
            if (cp < 0x10000U || cp > 0x10ffffU || beg_x + x >= COLS - 1)
                continue;
            if (!started)
            {
                if (!jec_win_console_nonbmp_begin()) goto done;
                started = 1;
            }
            jec_win_console_nonbmp_cell(beg_y + y, beg_x + x, cp);
        }
    }
done:
    (void)wmove(win, prior_y, prior_x);
    if (started)
        jec_win_console_nonbmp_end();
}

int jec_win_refresh_window(void *window)
{
    WINDOW *win = (WINDOW *)window;
    unsigned char dirty_rows[NUMLINES];
    int rows = 0, cols = 0, y, result;
    if (win == NULL)
        return ERR;

    if (win == Hw)
    {
        int force_redraw = isendwin();
        getmaxyx(win, rows, cols);
        (void)cols;
        /* The game uses 24 rows. An unexpectedly taller window falls
         * back to repairing all rows (NULL dirty map) rather than
         * accessing beyond this fixed-size buffer. */
        if (rows < 0) rows = 0;
        if (rows <= NUMLINES)
            for (y = 0; y < rows; ++y)
                dirty_rows[y] = (unsigned char)(force_redraw ||
                                              is_linetouched(win, y));
    }

    /* Hide the physical terminal cursor while PDCurses paints. Keep its
     * logical cursor location and internal visibility untouched. */
    jec_win_console_refresh_begin();
    /* Parentheses bypass the Windows-only wrefresh() macro. */
    result = (wrefresh)(win);
    if (result != ERR && rows > 0)
        jec_win_repaint_overlay_nonbmp(win,
                                      rows <= NUMLINES ? dirty_rows : NULL,
                                      rows);
    /* Only restore visibility and the terminal's default cursor SHAPE.
     * PDCurses remains the sole owner of POSITION for ordinary windows. */
    jec_win_console_refresh_end(result != ERR);
    return result;
}
