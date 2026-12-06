/* Rogue 5.3 JEC: 5.4.5-style explicit language option and UTF-8 editing.
 * Original English gameplay strings are retained for the next phase.
 * No translation dictionary or implicit message replacement is used.
 */
#include <curses.h>
#include <ctype.h>
/* The legacy extern.h declares strcpy/strcat; on macOS the fortified
 * string.h macros must be introduced after those legacy declarations. */
#include "rogue.h"
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
/* Avoid stdlib.h conflicting with the original extern.h malloc declarations. */
extern long strtol(const char *, char **, int);
#ifdef _WIN32
#include "windows/rogue_windows_console.h"
#else
#include <sys/select.h>
#include <sys/time.h>
#endif
#include "jec/language.h"
#include "jec/unicode_text.h"

#define MAXINP 50
#define OPT_REDRAW 3
#define JEC_EDIT_LEFT  4096
#define JEC_EDIT_RIGHT 4097
#define JEC_EDIT_DELETE 4098
#define JEC_EDIT_HOME 4099
#define JEC_EDIT_END 4100
#define NUM_OPTS ((int)(sizeof optlist / sizeof optlist[0]))
#define JEC_NAME_MAX_CELLS 32
#define JEC_FRUIT_MAX_CELLS 50

typedef struct optstruct {
    const char *o_name;
    const char *o_prompt;
    int *o_opt;
    int (*o_putfunc)();
    int (*o_getfunc)();
} OPTION;

static int put_bool(), put_str(), put_inv_t(), put_lang();
static int get_bool(), get_inv_t(), get_sf(), get_lang();
int get_str();

static OPTION optlist[] = {
    {"terse", "Terse output", (int *)&Terse, put_bool, get_bool},
    {"flush", "Flush typeahead during battle", (int *)&Fight_flush, put_bool, get_bool},
    {"jump", "Show position only at end of run", (int *)&Jump, put_bool, get_bool},
    {"seefloor", "Show the lamp-illuminated floor", (int *)&See_floor, put_bool, get_sf},
    {"passgo", "Follow turnings in passageways", (int *)&Passgo, put_bool, get_bool},
    {"tombstone", "Print out tombstone when killed", (int *)&Tombstone, put_bool, get_bool},
    {"inven", "Inventory style", (int *)&Inv_type, put_inv_t, get_inv_t},
    {"name", "Name", (int *)Whoami, put_str, get_str},
    {"fruit", "Fruit", (int *)Fruit, put_str, get_str},
    {"language", "Language", (int *)&jrogue_lang_is_japanese, put_lang, get_lang},
    {"file", "Save file", (int *)File_name, put_str, get_str}
};

/* The option names are not translated: ROGUEOPTS identifiers remain stable. */
void
jrogue_apply_options_language(void)
{
    static const char *const ja[] = {
        "簡潔な表示", "戦闘時に先行入力をキャンセル", "移動中の表示を行わない",
        "ランプで照らされた床を表示", "通路の角で止まらずに進む",
        "死んだときに墓石を表示", "持ちものの表示方式",
        "プレイヤー名", "好きな果物", "表示する言語", "セーブファイル名"
    };
    static const char *const en[] = {
        "Terse output", "Flush typeahead during battle", "Show position only at end of run",
        "Show the lamp-illuminated floor", "Follow turnings in passageways",
        "Print out tombstone when killed", "Inventory style", "Name", "Fruit",
        "Language", "Save file"
    };
    int i;
    for (i = 0; i < NUM_OPTS; i++)
        optlist[i].o_prompt = jrogue_lang_is_japanese ? ja[i] : en[i];
    Inv_t_name[0] = JSTR("上書き(O)", "Overwrite");
    Inv_t_name[1] = JSTR("低速(S)", "Slow");
    Inv_t_name[2] = JSTR("クリア(C)", "Clear");
}

/* Display one UTF-8 line without allowing a long path/name to wrap the screen.
 * The input editor below scrolls the beginning away when necessary. */
static void
print_cells(WINDOW *win, const char *s, int cells)
{
    size_t len;
    if (!s || cells <= 0) return;
    len = jrogue_text_prefix_cells(s, cells);
    if (len != 0)
#ifdef _WIN32
        (void)jec_win_waddnstr_utf8(win, s, (int)len);
#else
        waddnstr(win, s, (int)len);
#endif
}

static void
pr_optname(const OPTION *op)
{
#ifdef _WIN32
    int y, x, h, w, desired;
    /* PDCursesMod may count the UTF-8 bytes of a Japanese label as
     * cursor cells. Do not propagate that position into the editor. */
    getyx(Hw, y, x);
    getmaxyx(Hw, h, w);
    (void)h; (void)x;
    wprintw(Hw, "%s (\"%s\"): ", op->o_prompt, op->o_name);
    desired = jrogue_text_width(op->o_prompt) + (int)strlen(op->o_name) + 7;
    if (desired >= w) desired = w - 1;
    if (desired < 0) desired = 0;
    wmove(Hw, y, desired);
#else
    wprintw(Hw, "%s (\"%s\"): ", op->o_prompt, op->o_name);
#endif
}

static int
put_bool(void *vp)
{
    waddstr(Hw, *(bool *)vp ? JSTR("有効(T)", "True") : JSTR("無効(F)", "False"));
    return NORM;
}

static int
put_str(char *vp)
{
    int y, x;
    getyx(Hw, y, x);
    print_cells(Hw, vp, NUMCOLS - 1 - x);
    return NORM;
}

static int
put_inv_t(int *vp)
{
    if (*vp >= INV_OVER && *vp <= INV_CLEAR)
        waddstr(Hw, Inv_t_name[*vp]);
    return NORM;
}

static int
put_lang(int *vp)
{
    waddstr(Hw, *vp ? JSTR("日本語(J)", "Japanese(J)") :
                 JSTR("英語(E)", "English(E)"));
    return NORM;
}

/* The option editor updates one row at a time. Redrawing the entire
 * window after every Return would briefly expose PDCursesMod's incorrect
 * intermediate rendering of supplementary-plane emoji on other rows.
 * Keep full-window redraws for entry and language changes only. */
static void
render_option_row(int index)
{
    wmove(Hw, index, 0);
    pr_optname(&optlist[index]);
    (*optlist[index].o_putfunc)(optlist[index].o_opt);
    wclrtoeol(Hw);   /* Also remove any invalid-input hint on this row. */
}

static void
render_options(void)
{
    int i;
    wclear(Hw);
    for (i = 0; i < NUM_OPTS; ++i)
        render_option_row(i);
    wrefresh(Hw);
}

int
option(void)
{
    int i, retval;
    render_options();
    i = 0;
    while (i < NUM_OPTS)
    {
        int row = i;
        wmove(Hw, row, 0);
        pr_optname(&optlist[row]);
        retval = (*optlist[row].o_getfunc)(optlist[row].o_opt, Hw);
        if (retval == OPT_REDRAW)
        {
            /* Language changes alter every label and visible value. */
            render_options();
            ++i;
        }
        else
        {
            /* Commit only the just-edited row. This updates changed
             * values and clears any temporary invalid-input hints, without
             * disturbing emoji in unrelated rows. The next input handler
             * refreshes the pending row update together with its cursor. */
            render_option_row(row);
            if (retval == QUIT)
                break;
            if (retval == MINUS)
            {
                if (i > 0) --i;
                else putchar('\007');
            }
            else
                ++i;
        }
    }
    wmove(Hw, LINES - 1, 0);
    wclrtoeol(Hw);
    waddstr(Hw, JSTR("--スペースを押してください--", "--Press space to continue--"));
    wrefresh(Hw);
    wait_for(' ');
#ifdef _WIN32
    jec_win_return_from_overlay();
#else
    clearok(curscr, TRUE);
    touchwin(stdscr);
#endif
    After = FALSE;
    return NORM;
}

static int
get_bool(bool *bp, WINDOW *win)
{
    int c;
    int oy, ox;
    getyx(win, oy, ox);
    for (;;)
    {
        wmove(win, oy, ox);
        wclrtoeol(win);
        waddstr(win, *bp ? JSTR("有効(T)", "True") : JSTR("無効(F)", "False"));
        wmove(win, oy, ox);
        wrefresh(win);
        c = (unsigned char)readchar();
        switch (c)
        {
        case 't': case 'T': *bp = TRUE; return NORM;
        case 'f': case 'F': *bp = FALSE; return NORM;
        case '\n': case '\r': return NORM;
        case ESCAPE: return QUIT;
        case '-': return MINUS;
        default:
            wmove(win, oy, ox + 13);
            waddstr(win, JSTR("［有効(T)、無効(F)］", "(T or F)"));
        }
    }
}

static int
get_sf(int *bp, WINDOW *win)
{
    bool was_sf = See_floor;
    int rc = get_bool((bool *)bp, win);
    if (was_sf != See_floor)
    {
        if (!See_floor)
        {
            See_floor = TRUE;
            erase_lamp(&Hero, Proom);
            See_floor = FALSE;
        }
        else
            look(FALSE);
    }
    return rc;
}

static int
get_inv_t(int *ip, WINDOW *win)
{
    int c, oy, ox;
    getyx(win, oy, ox);
    for (;;)
    {
        wmove(win, oy, ox);
        wclrtoeol(win);
        waddstr(win, Inv_t_name[*ip]);
        wmove(win, oy, ox);
        wrefresh(win);
        c = (unsigned char)readchar();
        switch (c)
        {
        case 'o': case 'O': *ip = INV_OVER; return NORM;
        case 's': case 'S': *ip = INV_SLOW; return NORM;
        case 'c': case 'C': *ip = INV_CLEAR; return NORM;
        case '\n': case '\r': return NORM;
        case ESCAPE: return QUIT;
        case '-': return MINUS;
        default:
            wmove(win, oy, ox + 15);
            waddstr(win, JSTR("［上書き(O)、低速(S)、クリア(C)］", "(O, S, or C)"));
        }
    }
}

static int
get_lang(int *jp, WINDOW *win)
{
    int c, oldlang = *jp, oy, ox;
    getyx(win, oy, ox);
    for (;;)
    {
        wmove(win, oy, ox);
        wclrtoeol(win);
        put_lang(jp);
        wmove(win, oy, ox);
        wrefresh(win);
        c = (unsigned char)readchar();
        switch (c)
        {
        case 'j': case 'J': *jp = TRUE; break;
        case 'e': case 'E': *jp = FALSE; break;
        case '\n': case '\r': return NORM;
        case ESCAPE: return QUIT;
        case '-': return MINUS;
        default:
            wmove(win, oy, ox + 15);
            waddstr(win, JSTR("［日本語(J)、英語(E)］", "(J or E)"));
            continue;
        }
        /* Same approach as 5.4.5: immediately refresh language-dependent
         * names, then tell option() to redraw every row. */
        jrogue_apply_language();
        return *jp == oldlang ? NORM : OPT_REDRAW;
    }
}

/* Player-editable UTF-8 text: byte limit and terminal-cell limit are
 * independent.  Preserve whole graphemes on Backspace/Delete/Ctrl-U.
 * The original 5.3 score and save buffers remain unchanged. */
static int
input_limit_bytes(const char *dst)
{
    if (dst == File_name) return MAXPATH - 1;
    if (dst == Whoami || dst == Fruit) return MAXSTR - 1;
    return MAXINP;
}

static int
input_limit_cells(const char *dst)
{
    if (dst == Whoami) return JEC_NAME_MAX_CELLS;
    if (dst == Fruit) return JEC_FRUIT_MAX_CELLS;
    return 0;   /* Save paths use a byte limit and horizontal scrolling. */
}

/* Horizontally scroll a long value while keeping the edit cursor visible.
 * Offsets are always whole extended-grapheme boundaries, like 5.4.5 JEC. */
static void
print_edit_value(WINDOW *win, int y, int x, const char *text,
                 size_t cursor, size_t *view_start)
{
    int maxcells = NUMCOLS - x - 1;
    size_t at;
    int offset, remaining, cursor_cells;
    if (maxcells < 1) maxcells = 1;
    if (*view_start > cursor) *view_start = cursor;
    while (*view_start < cursor &&
           jrogue_text_width_n(text, cursor) -
           jrogue_text_width_n(text, *view_start) +
           (*view_start > 0 ? 1 : 0) >= maxcells)
    {
        at = jrogue_text_next(text, *view_start);
        if (at <= *view_start) break;
        *view_start = at;
    }
    wmove(win, y, x);
    wclrtoeol(win);
    offset = (*view_start > 0 && maxcells > 1) ? 1 : 0;
    if (offset) waddch(win, '<');
    remaining = maxcells - offset;
    print_cells(win, text + *view_start, remaining);
    cursor_cells = jrogue_text_width_n(text, cursor) -
                   jrogue_text_width_n(text, *view_start) + offset;
    if (cursor_cells >= maxcells) cursor_cells = maxcells - 1;
    if (cursor_cells < 0) cursor_cells = 0;
    wmove(win, y, x + cursor_cells);
    wrefresh(win);
#ifdef _WIN32
    {
        int begin_y, begin_x;
        getbegyx(win, begin_y, begin_x);
        jec_win_console_edit_cursor_at(begin_y + y, begin_x + x + cursor_cells);
    }
#endif
}

/* A plain ESC cancels; ESC-[D/C/3~/H/F and application-keypad equivalents
 * represent cursor motion / forward Delete.  The short select() poll avoids
 * swallowing a standalone ESC while still receiving an ANSI escape string. */
static int
input_byte_if_pending(void)
{
#ifdef _WIN32
    return jec_win_read_byte_timeout(40);
#else
    fd_set fds;
    struct timeval tv;
    int ready;
    FD_ZERO(&fds);
    FD_SET(0, &fds);
    tv.tv_sec = 0;
    tv.tv_usec = 40000;
    ready = select(1, &fds, NULL, NULL, &tv);
    if (ready <= 0) return -1;
    return (unsigned char)readchar();
#endif
}

static int
read_edit_key(void)
{
    int c = (unsigned char)readchar(), c2, c3;
    if (c != ESCAPE) return c;
    c2 = input_byte_if_pending();
    if (c2 != '[' && c2 != 'O') return ESCAPE;
    c3 = input_byte_if_pending();
    if (c3 == 'D') return JEC_EDIT_LEFT;
    if (c3 == 'C') return JEC_EDIT_RIGHT;
    if (c3 == 'H') return JEC_EDIT_HOME;
    if (c3 == 'F') return JEC_EDIT_END;
    if (c3 == '3')
    {
        if (input_byte_if_pending() == '~') return JEC_EDIT_DELETE;
    }
    return ESCAPE;
}

/* readchar() returns raw terminal bytes.  Collect a complete UTF-8 scalar
 * before displaying it; ASCII control keys are handled by the editor. */
static int
next_input_scalar(unsigned char first, char bytes[5])
{
    int i, count;
    bytes[0] = (char)first;
    if (first < 0x80) count = 1;
    else if (first >= 0xc2 && first <= 0xdf) count = 2;
    else if (first >= 0xe0 && first <= 0xef) count = 3;
    else if (first >= 0xf0 && first <= 0xf4) count = 4;
    else return 0;
    for (i = 1; i < count; i++)
    {
        unsigned char c = (unsigned char)readchar();
        if ((c & 0xc0) != 0x80)
            return 0;
        bytes[i] = (char)c;
    }
    bytes[count] = '\0';
    /* Reject non-shortest UTF-8, surrogate and non-Unicode values. */
    if ((first == 0xe0 && (unsigned char)bytes[1] < 0xa0) ||
        (first == 0xed && (unsigned char)bytes[1] >= 0xa0) ||
        (first == 0xf0 && (unsigned char)bytes[1] < 0x90) ||
        (first == 0xf4 && (unsigned char)bytes[1] >= 0x90)) return 0;
    return count;
}

int
get_str(char *opt, WINDOW *win)
{
    char buf[MAXPATH + 1], bytes[5];
    size_t len, pos, prev, next, n, view_start = 0;
    int oy, ox, limit, cells, c, rc = NORM;
    const int is_option = win != stdscr;
    int changed = FALSE;
#ifdef _WIN32
    if (win == stdscr)
    {
        /* The message is drawn on row 0, but PDCurses' getyx() can
         * disagree with its UTF-8 display width. Mpos counts real cells. */
        int start_cell = Mpos;
        if (start_cell < 0) start_cell = 0;
        if (start_cell >= NUMCOLS) start_cell = NUMCOLS - 1;
        wmove(stdscr, 0, start_cell);
    }
#endif
    getyx(win, oy, ox);
    limit = input_limit_bytes(opt);
    cells = input_limit_cells(opt);
    if (is_option)
    {
        /* Existing option values are edited in place, as in 5.4.5 JEC.
         * A long legacy value is left intact if Enter is pressed unchanged. */
        len = jrogue_text_prefix(opt, (size_t)limit);
        memcpy(buf, opt, len);
        buf[len] = '\0';
    }
    else
    {
        len = 0;
        buf[0] = '\0';
    }
    pos = len;
#ifdef _WIN32
    jec_win_set_edit_mode(1);
    /* PDCursesMod may hide the cursor during redraw. Switch it on while
     * editing; refresh will then place it at the logical text cell. */
    (void)curs_set(1);
#endif
    print_edit_value(win, oy, ox, buf, pos, &view_start);
    for (;;)
    {
        c = read_edit_key();
        if (c == '\r' || c == '\n') break;
        if (c == ESCAPE) { rc = QUIT; break; }
        if (is_option && len == 0 && c == '-') { rc = MINUS; break; }
        if (c == JEC_EDIT_LEFT || c == 1) /* Ctrl-A/Home or left arrow */
        {
            pos = c == 1 ? 0 : jrogue_text_prev(buf, pos);
        }
        else if (c == JEC_EDIT_RIGHT || c == 5 || c == JEC_EDIT_END ||
                 c == JEC_EDIT_HOME)
        {
            pos = c == JEC_EDIT_HOME ? 0 :
                  c == 5 || c == JEC_EDIT_END ? len :
                  jrogue_text_next(buf, pos);
        }
        else if (c == 8 || c == 127 || c == (unsigned char)erasechar())
        {
            if (pos > 0)
            {
                prev = jrogue_text_prev(buf, pos);
                memmove(buf + prev, buf + pos, len - pos + 1);
                len -= pos - prev;
                pos = prev;
                changed = TRUE;
            }
        }
        else if (c == JEC_EDIT_DELETE)
        {
            if (pos < len)
            {
                next = jrogue_text_next(buf, pos);
                memmove(buf + pos, buf + next, len - next + 1);
                len -= next - pos;
                changed = TRUE;
            }
        }
        else if (c == 21 || c == (unsigned char)killchar())
        {
            if (len != 0) changed = TRUE;
            pos = len = 0;
            buf[0] = '\0';
        }
        else if (c < 32 || c > 255 || c == 127)
            continue;
        else if (c == '~' && len == 0 && pos == 0 &&
                 strlen(Home) <= (size_t)limit &&
                 (!cells || jrogue_text_width(Home) <= cells))
        {
            /* Preserve the original 5.3 tilde-as-home shortcut. */
            len = strlen(Home);
            memcpy(buf, Home, len + 1);
            pos = len;
            changed = TRUE;
        }
        else
        {
            n = (size_t)next_input_scalar((unsigned char)c, bytes);
            if (!n || len + n > (size_t)limit)
            {
                beep();
                continue;
            }
            memmove(buf + pos + n, buf + pos, len - pos + 1);
            memcpy(buf + pos, bytes, n);
            if (cells && jrogue_text_width(buf) > cells)
            {
                memmove(buf + pos, buf + pos + n, len - pos + 1);
                beep();
                continue;
            }
            len += n;
            pos = jrogue_text_next(buf, pos + n - 1);
            changed = TRUE;
        }
        print_edit_value(win, oy, ox, buf, pos, &view_start);
    }
    if (rc == NORM && (!is_option || changed))
        memcpy(opt, buf, len + 1);
    if (win == stdscr && rc == NORM)
    {
        /* The game's top-row message position counts terminal cells,
         * not UTF-8 bytes. */
        Mpos += jrogue_text_width(buf);
        if (Mpos >= NUMCOLS) Mpos = NUMCOLS - 1;
    }
    print_edit_value(win, oy, ox, opt,
                     rc == NORM && changed ? pos : strlen(opt),
                     &view_start);
#ifdef _WIN32
    jec_win_set_edit_mode(0);
#endif
    return rc;
}


#ifdef MASTER
/*
 * get_num:
 *     Read a numeric wizard option using the regular UTF-8-aware editor.
 *     In the original 5.3 this was an atoi() into a short; that function
 *     was lost when JEC's option editor was replaced.  Preserve its
 *     get_str() NORM/QUIT contract, but never wrap an invalid/out-of-range
 *     amount into the short field used by o_goldval.
 *     No new gameplay message is generated for invalid input.
 */
int
get_num(short *opt, WINDOW *win)
{
    char buf[MAXSTR] = { 0 };
    char *end;
    long value;
    int result;

    result = get_str(buf, win);
    if (result != NORM)
        return result;

    errno = 0;
    value = strtol(buf, &end, 10);
    if (errno == ERANGE || end == buf || *end != '\0' ||
        value < 0 || value > SHRT_MAX)
    {
        beep();
        return QUIT;
    }
    *opt = (short)value;
    return NORM;
}
#endif

/* Environment values: preserve UTF-8 and never cut inside a grapheme.
 * Parse on an immutable copy: the original 5.3 parser modified getenv(). */
static void
copy_option_utf8(char *dest, const char *src, size_t len, size_t capacity,
                 int maxcells)
{
    char buf[MAXPATH + 1];
    size_t n;
    if (!dest || !src || capacity == 0) return;
    if (len > sizeof buf - 1) len = sizeof buf - 1;
    memcpy(buf, src, len);
    buf[len] = '\0';
    n = jrogue_text_prefix(buf, capacity - 1);
    buf[n] = '\0';
    if (maxcells)
    {
        n = jrogue_text_prefix_cells(buf, maxcells);
        buf[n] = '\0';
    }
    memcpy(dest, buf, strlen(buf) + 1);
}

int
parse_opts(char *input)
{
    const char *p = input, *eq, *end, *name;
    size_t namelen, vallen;
    int i, is_no;
    if (!p) return NORM;
    while (*p)
    {
        while (*p == ',' || isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        end = strchr(p, ',');
        if (!end) end = p + strlen(p);
        eq = memchr(p, '=', (size_t)(end - p));
        namelen = (size_t)((eq ? eq : end) - p);
        while (namelen && isspace((unsigned char)p[namelen-1])) --namelen;
        name = p;
        is_no = namelen > 2 && p[0] == 'n' && p[1] == 'o' && !eq;
        if (is_no) { name += 2; namelen -= 2; }
        if (eq && namelen == 8 && strncmp(name, "language", 8) == 0)
        {
            char value[16];
            vallen = (size_t)(end - (eq + 1));
            if (vallen < sizeof value)
            {
                memcpy(value, eq + 1, vallen);
                value[vallen] = '\0';
                if (jrogue_set_language(value)) jrogue_apply_language();
            }
        }
        else
        {
            for (i = 0; i < NUM_OPTS; i++)
            {
                const OPTION *op = &optlist[i];
                if (strlen(op->o_name) != namelen ||
                    strncmp(name, op->o_name, namelen) != 0) continue;
                if (op->o_putfunc == put_bool && !eq)
                    *(bool *)op->o_opt = is_no ? FALSE : TRUE;
                else if (op->o_putfunc == put_inv_t && eq)
                {
                    char c = (char)tolower((unsigned char)eq[1]);
                    if (c == 'o') Inv_type = INV_OVER;
                    else if (c == 's') Inv_type = INV_SLOW;
                    else if (c == 'c') Inv_type = INV_CLEAR;
                }
                else if (op->o_putfunc == put_str && eq)
                {
                    const char *value = eq + 1;
                    vallen = (size_t)(end - value);
                    if (op->o_opt == (int *)File_name && vallen && *value == '~')
                    {
                        char expanded[MAXPATH + 1];
                        size_t base = strlen(Home);
                        const char *rest = value + 1;
                        while (rest < end && *rest == '/') ++rest;
                        if (base < sizeof expanded &&
                            (size_t)(end - rest) < sizeof expanded - base)
                        {
                            memcpy(expanded, Home, base);
                            memcpy(expanded + base, rest, (size_t)(end - rest));
                            expanded[base + (size_t)(end - rest)] = '\0';
                            copy_option_utf8((char *)op->o_opt,
                                             expanded, strlen(expanded),
                                             MAXPATH, 0);
                        }
                    }
                    else
                        copy_option_utf8((char *)op->o_opt, value, vallen,
                             (size_t)(input_limit_bytes((char *)op->o_opt) + 1),
                             input_limit_cells((char *)op->o_opt));
                }
                break;
            }
        }
        p = end;
        if (*p == ',') ++p;
    }
    return NORM;
}

/* Legacy call from main.c: same routine, now UTF-8-safe.  The historical
 * MAXINP=50 byte bound is kept for callers without explicit capacity. */
int
strucpy(char *s1, char *s2, int len)
{
    if (!s1 || !s2 || len < 0) return NORM;
    copy_option_utf8(s1, s2, (size_t)len, MAXINP + 1, 0);
    return NORM;
}
