/*
 * Various input/output functions
 *
 * @(#)io.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include "rogue.h"
#include "jec/unicode_text.h"
#include "jec/language.h"
#include "jec/save_portable.h"
#ifdef _WIN32
#include "windows/rogue_windows_console.h"
#endif
/* Legacy extern.h declares malloc() with a 1983 signature; avoid including
 * modern stdlib/string headers ahead of that declaration on macOS. */
extern void *realloc(void *, size_t);

/*
 * msg:
 *	Display a message at the top of the screen.
 */
#define MAXMSG	(NUMCOLS - sizeof "--More--")

/* A logical message must not be discarded when Japanese scroll titles or
 * player-supplied names are longer than one screen line.  The original
 * MAXMSG check silently dropped the entire overflowing addmsg() fragment,
 * leaving only "あなたは".  Store the complete message, then paginate it at
 * UTF-8 grapheme boundaries, as in Rogue 5.4.5 JEC. */
static char *Msgbuf = NULL;
static size_t Msglen = 0;
static size_t Msgcap = 0;

static void
jec_msg_clear(void)
{
    Msglen = 0;
    if (Msgbuf != NULL)
        Msgbuf[0] = '\0';
}

static int
jec_more_prompt(int pos)
{
    int ch;
    const char *prompt = JSTR(" --続く--", " --More--");
    int maxpos = NUMCOLS - 1 - jrogue_text_width(prompt);
    if (maxpos < 0)
        maxpos = 0;
    look(FALSE);
    mvaddstr(0, pos > maxpos ? maxpos : pos, prompt);
    refresh();
    if (!Msg_esc)
    {
        wait_for(' ');
        return ~ESCAPE;
    }
    while ((ch = readchar()) != ' ')
        if (ch == ESCAPE)
            return ESCAPE;
    return ~ESCAPE;
}

/* VARARGS1 */
msg(char *fmt, ...)
{
    va_list ap;

    /*
     * if the string is "", just clear the line
     */
    if (*fmt == '\0')
    {
	move(0, 0);
	clrtoeol();
	Mpos = 0;
	return ~ESCAPE;
    }
    /*
     * otherwise add to the message and flush it out
     */
    va_start(ap, fmt);
    doadd(fmt, ap);
    va_end(ap);
    return endmsg();
}

/*
 * addmsg:
 *	Add things to the current message
 */
/* VARARGS1 */
addmsg(char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    doadd(fmt, ap);
    va_end(ap);
}

/*
 * endmsg:
 *	Display a new msg (giving him a chance to see the previous one
 *	if it is up there with the --More--)
 */
endmsg()
{
    size_t start, end, length;
    char *sp;
    const char *marker = JSTR(" --続く--", " --More--");
    int page_cells = NUMCOLS - 1 - jrogue_text_width(marker);

    if (Msgbuf == NULL || Msglen == 0)
        return ~ESCAPE;
    if (page_cells < 1)
        page_cells = 1;
    for (sp = Msgbuf; *sp != '\0'; ++sp)
        if ((unsigned char)*sp < ' ' || (unsigned char)*sp == 127)
            *sp = '?';
    /* The original English capitalization applies to the logical message,
     * not to the middle of a multi-page scroll name. */
    if (!jrogue_lang_is_japanese && islower((unsigned char)Msgbuf[0])
        && !Lower_msg && Msgbuf[1] != ')')
        Msgbuf[0] = toupper((unsigned char)Msgbuf[0]);
    if (Mpos && jec_more_prompt(Mpos) == ESCAPE)
        goto cancelled;
    if (Save_msg)
    {
        size_t n = jrogue_text_prefix(Msgbuf, MAXSTR - 1);
        memcpy(Huh, Msgbuf, n);
        Huh[n] = '\0';
    }
    length = Msglen;
    for (start = 0; start < length; start = end)
    {
        int more, cells;
        char saved;
        if (jrogue_text_width(Msgbuf + start) > NUMCOLS - 1)
            end = start + jrogue_text_prefix_cells(Msgbuf + start, page_cells);
        else
            end = length;
        if (end <= start)
            end = jrogue_text_next(Msgbuf, start);
        if (end > length)
            end = length;
        more = end < length;
        saved = Msgbuf[end];
        Msgbuf[end] = '\0';
        cells = jrogue_text_width(Msgbuf + start);
        mvaddstr(0, 0, Msgbuf + start);
        clrtoeol();
        Msgbuf[end] = saved;
        Mpos = cells;
        refresh();
        if (more && jec_more_prompt(Mpos) == ESCAPE)
            goto cancelled;
    }
    jec_msg_clear();
    return ~ESCAPE;
cancelled:
    Mpos = 0;
    jec_msg_clear();
    return ESCAPE;
}

/*
 * doadd:
 *	Perform an add onto the message buffer
 */
doadd(fmt, args)
char *fmt;
va_list args;
{
    va_list count_args, write_args;
    int needed;
    size_t required, cap;
    char *newbuf;

    va_copy(count_args, args);
    needed = vsnprintf(NULL, 0, fmt, count_args);
    va_end(count_args);
    if (needed < 0 || (size_t) needed > 65536)
        return;
    if ((size_t)needed > (size_t)-1 - Msglen - 1)
        return;
    required = Msglen + (size_t) needed + 1;
    if (required > Msgcap)
    {
        cap = Msgcap ? Msgcap : 256;
        while (cap < required)
        {
            if (cap > (size_t)-1 / 2) return;
            cap *= 2;
        }
        newbuf = realloc(Msgbuf, cap);
        if (newbuf == NULL) return;
        Msgbuf = newbuf;
        Msgcap = cap;
        if (Msglen == 0) Msgbuf[0] = '\0';
    }
    va_copy(write_args, args);
    vsnprintf(Msgbuf + Msglen, Msgcap - Msglen, fmt, write_args);
    va_end(write_args);
    Msglen += (size_t) needed;
}

/*
 * step_ok:
 *	Returns true if it is ok to step on ch
 */
step_ok(ch)
register char ch;
{
    switch (ch)
    {
	case ' ':
	case '|':
	case '-':
	    return FALSE;
	default:
	    return (!isalpha(ch));
    }
}

/*
 * readchar:
 *	Reads and returns a character, checking for gross input errors
 */
readchar()
{
    register int cnt;
    static char c;
    extern int (*tstp_handler)();

    cnt = 0;
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler);
#endif
    keep_scr();
    jec_check_pending_signal_exit();
#ifdef _WIN32
    /* Windows console input is UTF-16. The bridge returns one byte at a
     * time, preserving the existing 5.3 JEC UTF-8 option editor unchanged. */
    {
        /* Reassert visibility before waiting for the next key; the VT
         * renderer may have hidden the physical cursor during refresh. */
        int byte;
        jec_win_console_show_input_cursor();
        byte = jec_win_read_byte();
        if (byte < 0) jec_exit_without_saving();
        c = (char)(unsigned char)byte;
    }
#else
    while (read(0, &c, 1) <= 0)
    {
        /* SIGHUP/SIGTERM only set a flag in their signal handler.
         * Restore termios/curses here, outside the handler. */
        jec_check_pending_signal_exit();
        if (errno == EINTR)
        {
            errno = 0;
            keep_scr();
        }
        else if (cnt++ > 100)  /* repeated EOF: original silent exit */
            jec_exit_without_saving();
        else if (errno == EAGAIN)
            fcntl(0, F_SETFL, fcntl(0, F_GETFL, 0) & ~O_NONBLOCK);
    }
#endif
    jec_check_pending_signal_exit();
    return c;
}

/*
 * status:
 *	Display the important stats line.  Keep the cursor where it was.
 */
/* Display only: no change to character stats or save data. */
status()
{
    int oy, ox, temp, n, maxcells, hunger;
    char buf[512];
    static int hpwidth = 0;
    static int last_maxhp = -1;
    static int s_hungry, s_lvl, s_pur = -1, s_hp, s_arm;
    static str_t s_str;
    static long s_exp;
    static int s_lang = -1;
    static const char *state_name_en[] = {"", "Hungry", "Weak", "Faint"};
    static const char *state_name_ja[] = {"", "空腹", "飢餓", "瀕死"};
    const char *state;

    temp = Cur_armor != NULL ? Cur_armor->o_arm : Pstats.s_arm;
    if (s_hp == Pstats.s_hpt && s_exp == Pstats.s_exp && s_pur == Purse
        && s_arm == temp && s_str == Pstats.s_str && s_lvl == Level
        && s_hungry == Hungry_state && last_maxhp == Max_hp
        && s_lang == jrogue_lang_is_japanese && !Stat_msg)
        return;
    getyx(stdscr, oy, ox);
    if (last_maxhp != Max_hp)
    {
        int value = Max_hp;
        for (hpwidth = 0; value != 0; ++hpwidth) value /= 10;
        if (hpwidth < 1) hpwidth = 1;
    }
    s_lvl = Level; s_pur = Purse; s_hp = Pstats.s_hpt;
    s_str = Pstats.s_str; s_exp = Pstats.s_exp;
    s_arm = temp; s_hungry = Hungry_state;
    last_maxhp = Max_hp; s_lang = jrogue_lang_is_japanese;
    hunger = Hungry_state < 0 || Hungry_state > 3 ? 0 : Hungry_state;
    state = jrogue_lang_is_japanese ? state_name_ja[hunger] : state_name_en[hunger];
    maxcells = Stat_msg ? 70 : NUMCOLS - 1;
    if (jrogue_lang_is_japanese)
    {
        n = snprintf(buf, sizeof buf,
            "階: %d  金塊: %-5d  体力: %*d(%*d)  強さ: %2d(%d)  守備: %-2d  経験: %d/%ld  %s",
            Level, Purse, hpwidth, Pstats.s_hpt, hpwidth, Max_hp,
            Pstats.s_str, Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp, state);
        if (n >= sizeof buf || jrogue_text_width(buf) > maxcells)
            snprintf(buf, sizeof buf,
                "階:%d 金:%d 体力:%d/%d 力:%d/%d 守:%d 経験:%d/%ld %s",
                Level, Purse, Pstats.s_hpt, Max_hp, Pstats.s_str,
                Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp, state);
    }
    else
    {
        /* The first format is byte-identical to original Rogue 5.3. */
        n = snprintf(buf, sizeof buf,
            "Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %2d(%d)  Arm: %-2d  Exp: %d/%ld  %s",
            Level, Purse, hpwidth, Pstats.s_hpt, hpwidth, Max_hp,
            Pstats.s_str, Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp, state);
        if (n >= sizeof buf || jrogue_text_width(buf) > maxcells)
            snprintf(buf, sizeof buf,
                "Lv:%d Gold:%d Hp:%d/%d Str:%d/%d A:%d Exp:%d/%ld %s",
                Level, Purse, Pstats.s_hpt, Max_hp, Pstats.s_str,
                Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp, state);
    }
    if (jrogue_text_width(buf) > maxcells)
    {
        size_t keep = jrogue_text_prefix_cells(buf, maxcells-1);
        buf[keep] = '\0';
    }
    if (Stat_msg) msg("%s", buf);
    else {
        move(STATLINE, 0);
        addstr(buf);
        clrtoeol();
    }
    move(oy, ox);
}

/*
 * wait_for
 *	Sit around until the guy types the right key
 */
wait_for(ch)
register char ch;
{
    register char c;

    if (ch == '\n')
	while ((c = readchar()) != '\n' && c != '\r')
	    continue;
    else
	while (readchar() != ch)
	    continue;
}

/*
 * show_win:
 *	Function used to display a window and wait before returning
 */
show_win(message)
char *message;
{
    register WINDOW *win;

    win = Hw;
    wmove(win, 0, 0);
    waddstr(win, message);
    touchwin(win);
    wmove(win, Hero.y, Hero.x);
    wrefresh(win);
    wait_for(' ');
#ifdef _WIN32
    jec_win_return_from_overlay();
#else
    clearok(curscr, TRUE);
    touchwin(stdscr);
#endif
}

#ifdef _WIN32
/* After an inventory/discovery/options overlay, PDCursesMod may still
 * consider the temporary window's prompt cursor current.  Restore the
 * dungeon screen, and put its LOGICAL cursor back on the player before
 * refresh.  The Windows refresh adapter handles only visibility/shape;
 * neither this function nor the adapter sends terminal cursor coordinates.
 * Repaint deliberately, even if the map itself has not changed, so a
 * window removed with leaveok() cannot leave the physical cursor behind. */
void
jec_win_return_from_overlay(void)
{
    if (stdscr == NULL || isendwin())
        return;
    /* Temporary overlays may have used leaveok(), but the game cursor
     * must again track the player rather than the last painted cell. */
    leaveok(stdscr, FALSE);
    wmove(stdscr, Hero.y, Hero.x);
    clearok(stdscr, TRUE);
    touchwin(stdscr);
    wrefresh(stdscr);
}
#endif

/*
 * keep_scr:
 *	A curses that goes by the window is left with a screen of the
 *	wrong size when the window changes, and makes it over, empty,
 *	when the game comes back from a shell or from being stopped.
 *	Keep the library's screen the size of the window, but no
 *	smaller than the game's, keep a copy of what is on it, and put
 *	that back whenever the screen has been made over.  ncurses
 *	keeps what is on its screen when it changes its size, and
 *	there this does nothing.  LINES and COLS are the library's
 *	own from here on.
 */
#ifndef _WIN32
#undef LINES
#undef COLS
#endif

keep_scr()
{
#ifdef _WIN32
    /* PDCursesMod owns the console and its own window dimensions. */
    return;
#else
    static int ky, kx;
    register int y, x;

#ifdef NCURSES_VERSION
    return;
#endif
    if (Kw == NULL)
    {
	Kw = newwin(rg_lines, rg_cols, 0, 0);
	getmaxyx(stdscr, ky, kx);
    }
    if (LINES < rg_lines)
	LINES = rg_lines;
    if (COLS < rg_cols)
	COLS = rg_cols;
    getmaxyx(curscr, y, x);
    if (y != LINES || x != COLS)
    {
	wresize(curscr, LINES, COLS);
	wresize(stdscr, LINES, COLS);
	ky = 0;
    }
    getmaxyx(stdscr, y, x);
    if (y == ky && x == kx)
	overwrite(stdscr, Kw);
    else
    {
	overwrite(Kw, stdscr);
	clearok(curscr, TRUE);
	refresh();
	ky = y;
	kx = x;
    }
#endif
}
