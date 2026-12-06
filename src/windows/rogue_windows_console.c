/* Unicode keyboard and VT console setup for Rogue 5.3 JEC.
 * Adapted at the interface level from the established 5.4.5 / 3.6 JEC
 * Windows console designs. This bridge deliberately has no PDCurses
 * dependency; the redraw wrapper lives in rogue_windows_refresh.c.
 * The existing UTF-8 editor remains responsible for text operations.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "rogue_windows_console.h"

static DWORD old_output_mode;
static UINT old_output_cp;
static int output_mode_changed;
static int output_cp_changed;
static int registered_at_exit;
static int prepared;
static int edit_mode;
/* No VT cursor writes to piped score/list commands that never read a key. */
static int saw_interactive_input;
/* One Windows UTF-16 key event can supply a 1-4 byte UTF-8 scalar. */
static unsigned char queued[16];
static unsigned queued_len, queued_at;
static WCHAR high_surrogate;
/* Some ConPTY IMEs carry surrogate halves only in key-release events.
 * Remember key-down halves so their key-up duplicates are not inserted. */
static WCHAR keydown_high, keydown_low;
static HANDLE emoji_repaint_handle;
/* Track only the physical terminal cursor. PDCurses keeps the logical
 * cursor position; these flags avoid resending the same VT state between
 * refreshes and key reads. */
static int cursor_visible_known = 0;
static int cursor_visible_state = 1;

static HANDLE jec_win_interactive_vt_output(void);

/* PDCursesMod's endwin() may leave a block/underline cursor and may
 * disable VT processing. Temporarily enable VT, write the default shape,
 * and restore the mode without changing cursor visibility permanently. */
/* Match the Windows raw-score transition in Rogue 5.4.5 JEC. Once
 * endwin() has returned, normal stdout owns the display. Clear only the
 * visible viewport, not the scrollback; leave redirected output untouched.
 * Re-enabling VT here is required because PDCursesMod may disable it in
 * PDC_scr_close(). Score output then continues through normal printf(). */
void jec_win_console_score_clear(void)
{
    static const char clear_vt[] = "\033[0m\033[H\033[2J";
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    DWORD mode, written, width;
    COORD origin;
    int row;
    if (!output || output == INVALID_HANDLE_VALUE)
        return;
    fflush(stdout);
    if (GetConsoleMode(output, &mode))
    {
        if ((mode & (ENABLE_PROCESSED_OUTPUT |
                     ENABLE_VIRTUAL_TERMINAL_PROCESSING)) ==
                    (ENABLE_PROCESSED_OUTPUT |
                     ENABLE_VIRTUAL_TERMINAL_PROCESSING) ||
            SetConsoleMode(output, mode | ENABLE_PROCESSED_OUTPUT |
                                   ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        {
            (void)WriteFile(output, clear_vt, sizeof clear_vt - 1,
                            &written, NULL);
            return;
        }
        /* Classic Console Host fallback: clear the viewport with Win32
         * API calls rather than dumping literal escape sequences. */
        if (!GetConsoleScreenBufferInfo(output, &info))
            return;
        width = (DWORD)(info.srWindow.Right - info.srWindow.Left + 1);
        origin.X = info.srWindow.Left;
        for (row = info.srWindow.Top; row <= info.srWindow.Bottom; ++row)
        {
            origin.Y = (SHORT)row;
            (void)FillConsoleOutputCharacterW(output, L' ', width,
                                               origin, &written);
            (void)FillConsoleOutputAttribute(output,
                                             FOREGROUND_RED | FOREGROUND_GREEN |
                                             FOREGROUND_BLUE,
                                             width, origin, &written);
        }
        origin.Y = info.srWindow.Top;
        (void)SetConsoleCursorPosition(output, origin);
        return;
    }
    /* Cannot safely distinguish a native MSYS2/mintty PTY from a pipe
     * used for redirection. Match 5.4 JEC: never clear non-console stdout. */
}

void jec_win_console_score_reverse(int enabled)
{
    static const char reverse_on[] = "\033[7m";
    static const char reverse_off[] = "\033[27m";
    static WORD saved_attr;
    static int saved_attr_valid = 0;
    const char *seq = enabled ? reverse_on : reverse_off;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written, mode;
    CONSOLE_SCREEN_BUFFER_INFO info;

    if (!h || h == INVALID_HANDLE_VALUE) return;
    fflush(stdout); /* Keep printf text and native/VT cursor writes ordered. */
    /* Like 5.4 JEC, raw scores never emit escape sequences to pipes or
     * redirected files, even when TERM and MSYSTEM are set. */
    if (!GetConsoleMode(h, &mode)) return;
    if ((mode & (ENABLE_PROCESSED_OUTPUT |
                 ENABLE_VIRTUAL_TERMINAL_PROCESSING)) ==
                (ENABLE_PROCESSED_OUTPUT |
                 ENABLE_VIRTUAL_TERMINAL_PROCESSING) ||
        SetConsoleMode(h, mode | ENABLE_PROCESSED_OUTPUT |
                               ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        (void)WriteFile(h, seq, (DWORD)strlen(seq), &written, NULL);
        return;
    }
    /* 5.4-compatible non-VT fallback: use real Win32 attributes instead
     * of printing raw SGR text to a legacy Console Host. */
    if (enabled && GetConsoleScreenBufferInfo(h, &info))
    {
        WORD base = info.wAttributes;
        WORD fg = base & 0x0f, bg = base & 0xf0;
        saved_attr = base;
        saved_attr_valid = 1;
        (void)SetConsoleTextAttribute(h, (WORD)((base & ~0xffU) |
                                           (fg << 4) | (bg >> 4)));
    }
    else if (!enabled && saved_attr_valid)
    {
        (void)SetConsoleTextAttribute(h, saved_attr);
        saved_attr_valid = 0;
    }
}

void jec_win_console_restore_cursor(void)
{
    static const char reset[] = "\033[0 q\033[?25h";
    cursor_visible_known = 0;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, written;
    if (h && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
    {
        DWORD vt = mode | ENABLE_PROCESSED_OUTPUT |
                   ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (vt == mode || SetConsoleMode(h, vt))
        {
            (void)WriteFile(h, reset, sizeof reset - 1, &written, NULL);
            if (vt != mode) (void)SetConsoleMode(h, mode);
        }
    }
    else
    {
        /* In MSYS2/mintty stdout is a PTY pipe, not a Win32 console.
         * PDCurses can also leave that cursor hidden on exit. */
        h = saw_interactive_input ? jec_win_interactive_vt_output() : NULL;
        if (h)
        {
            fflush(stdout);
            (void)WriteFile(h, reset, sizeof reset - 1, &written, NULL);
        }
    }
}

void jec_win_console_restore(void)
{
    cursor_visible_known = 0;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!prepared) return;
    jec_win_console_restore_cursor();
    if (h && h != INVALID_HANDLE_VALUE && output_mode_changed)
        (void)SetConsoleMode(h, old_output_mode);
    if (output_cp_changed) (void)SetConsoleOutputCP(old_output_cp);
    output_mode_changed = 0;
    output_cp_changed = 0;
    prepared = 0;
}

void jec_win_console_enable_vt(void)
{
    cursor_visible_known = 0;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (h && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
    {
        DWORD vt = mode | ENABLE_PROCESSED_OUTPUT |
                   ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (vt != mode) (void)SetConsoleMode(h, vt);
    }
}

void jec_win_console_prepare(void)
{
    cursor_visible_known = 0;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (prepared) return;
    prepared = 1;
    if (h && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
    {
        DWORD vt_mode = mode | ENABLE_PROCESSED_OUTPUT |
                        ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (vt_mode != mode && SetConsoleMode(h, vt_mode))
        {
            old_output_mode = mode;
            output_mode_changed = 1;
        }
        old_output_cp = GetConsoleOutputCP();
        if (old_output_cp && old_output_cp != CP_UTF8 && SetConsoleOutputCP(CP_UTF8))
            output_cp_changed = 1;
    }
    /* On ordinary completion, also restore the invoking shell's settings.
     * The saved state is never changed for redirection/pipe output. */
    if (!registered_at_exit)
    {
        (void)atexit(jec_win_console_restore);
        registered_at_exit = 1;
    }
}

void jec_win_set_edit_mode(int on)
{
    edit_mode = on != 0;
    /* The next refresh decides how to present the physical cursor. */
    cursor_visible_known = 0;
}

/* Only output VT control codes to a real interactive console or the
 * mintty/MSYS2 PTY. In particular, leave redirected score output alone.
 * Unlike WinCon, mintty presents stdout as a PIPE to native UCRT programs. */
static HANDLE jec_win_interactive_vt_output(void)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    const char *term;
    if (!h || h == INVALID_HANDLE_VALUE) return NULL;
    if (GetConsoleMode(h, &mode))
    {
        if (!(mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        {
            if (!SetConsoleMode(h, mode | ENABLE_PROCESSED_OUTPUT |
                                   ENABLE_VIRTUAL_TERMINAL_PROCESSING))
                return NULL;
        }
        return h;
    }
    /* Only accept the MSYS2 interactive PTY case, not ordinary pipes/files. */
    term = getenv("TERM");
    if (GetFileType(h) == FILE_TYPE_PIPE && getenv("MSYSTEM") != NULL &&
        term != NULL && *term && strcmp(term, "dumb") != 0)
        return h;
    return NULL;
}

static void jec_win_write_cursor_vt(const char *code, size_t length)
{
    HANDLE h = jec_win_interactive_vt_output();
    DWORD written;
    if (!h) return;
    fflush(stdout); /* PDCurses output must precede cursor positioning. */
    (void)WriteFile(h, code, (DWORD)length, &written, NULL);
}

/* PDCursesMod's VT backend can narrow an emoji's Unicode scalar to a
 * 16-bit wchar_t. Repair only the affected overlay cells after refresh.
 * Save/restore the actual terminal cursor: do not derive an absolute
 * return position from curses getyx() (which broke D/I/O transitions). */
int jec_win_console_nonbmp_begin(void)
{
    static const char save_position[] = "\033[s";
    DWORD written;
    HANDLE h = jec_win_interactive_vt_output();
    if (!h) return 0;
    fflush(stdout);
    if (!WriteFile(h, save_position, sizeof save_position - 1, &written, NULL)
        || written != sizeof save_position - 1)
        return 0;
    emoji_repaint_handle = h;
    return 1;
}

void jec_win_console_nonbmp_cell(int row, int column, unsigned int scalar)
{
    char command[64];
    int n;
    DWORD written;
    if (!emoji_repaint_handle || row < 0 || column < 0 || row > 1000 ||
        column > 1000 || scalar < 0x10000U || scalar > 0x10ffffU)
        return;
    n = snprintf(command, sizeof command, "\033[%d;%dH%c%c%c%c",
        row + 1, column + 1,
        (char)(0xf0U | (scalar >> 18)),
        (char)(0x80U | ((scalar >> 12) & 0x3fU)),
        (char)(0x80U | ((scalar >> 6) & 0x3fU)),
        (char)(0x80U | (scalar & 0x3fU)));
    if (n > 0 && (size_t)n < sizeof command)
        (void)WriteFile(emoji_repaint_handle, command, (DWORD)n, &written, NULL);
}

void jec_win_console_nonbmp_end(void)
{
    static const char restore_position[] = "\033[u";
    DWORD written;
    if (emoji_repaint_handle)
        (void)WriteFile(emoji_repaint_handle, restore_position,
                        sizeof restore_position - 1, &written, NULL);
    emoji_repaint_handle = NULL;
}

static void jec_win_note_cursor_state(int visible)
{
    cursor_visible_known = 1;
    cursor_visible_state = visible ? 1 : 0;
}

static void jec_win_hide_physical_cursor(void)
{
    static const char hide[] = "\033[?25l";
    if (cursor_visible_known && !cursor_visible_state) return;
    saw_interactive_input = 1;
    jec_win_write_cursor_vt(hide, sizeof hide - 1);
    jec_win_note_cursor_state(0);
}

void jec_win_console_refresh_begin(void)
{
    /* Suppress physical cursor movement without changing PDCurses' logical
     * cursor, so the editor and normal gameplay retain their coordinates. */
    jec_win_hide_physical_cursor();
}

void jec_win_console_refresh_end(int redraw_ok)
{
    static const char visible_default_shape[] = "\033[0 q\033[?25h";

    /* While an input editor is active, its width-aware refresh code sets
     * the IME cursor coordinate AFTER wrefresh. Never move it here. */
    if (edit_mode && redraw_ok)
        return;

    /* PDCurses may adjust its own cursor visibility or select an underline
     * during wrefresh(). Reassert only physical visibility and the user's
     * default shape. Do not send CUP (ESC[row;columnH): curses already
     * placed the terminal cursor. This also handles failed refreshes so
     * the cursor never stays hidden after an error. */
    saw_interactive_input = 1;
    jec_win_write_cursor_vt(visible_default_shape,
                            sizeof visible_default_shape - 1);
    jec_win_note_cursor_state(1);
}

void jec_win_console_show_input_cursor(void)
{
    static const char show[] = "\033[0 q\033[?25h";
    if (cursor_visible_known && cursor_visible_state) return;
    saw_interactive_input = 1;
    jec_win_write_cursor_vt(show, sizeof show - 1);
    jec_win_note_cursor_state(1);
}

void jec_win_console_edit_cursor_at(int row, int column)
{
    char cmd[64];
    int count;
    if (!edit_mode) return;
    if (row < 0 || column < 0 || row > 1000 || column > 1000) return;
    saw_interactive_input = 1;
    /* VT is 1-based. Set position AFTER PDCurses refresh so the IME
     * follows the actual cell instead of PDCurses' UTF-8 byte offset. */
    count = snprintf(cmd, sizeof cmd, "\033[%d;%dH\033[0 q\033[?25h",
                     row + 1, column + 1);
    if (count > 0 && (size_t)count < sizeof cmd)
    {
        jec_win_write_cursor_vt(cmd, (size_t)count);
        jec_win_note_cursor_state(1);
    }
}

static void queue_ascii(const char *text)
{
    size_t len = strlen(text);
    if (len > sizeof queued) len = sizeof queued;
    memcpy(queued, text, len);
    queued_len = (unsigned)len;
    queued_at = 0;
}

static void queue_unicode(unsigned int ch)
{
    unsigned char *p = queued;
    if (!ch || ch > 0x10ffffU || (ch >= 0xd800U && ch <= 0xdfffU))
        return;
    if (ch <= 0x7fU) *p++ = (unsigned char)ch;
    else if (ch <= 0x7ffU)
    {
        *p++ = (unsigned char)(0xc0U | (ch >> 6));
        *p++ = (unsigned char)(0x80U | (ch & 63));
    }
    else if (ch <= 0xffffU)
    {
        *p++ = (unsigned char)(0xe0U | (ch >> 12));
        *p++ = (unsigned char)(0x80U | ((ch >> 6) & 63));
        *p++ = (unsigned char)(0x80U | (ch & 63));
    }
    else
    {
        *p++ = (unsigned char)(0xf0U | (ch >> 18));
        *p++ = (unsigned char)(0x80U | ((ch >> 12) & 63));
        *p++ = (unsigned char)(0x80U | ((ch >> 6) & 63));
        *p++ = (unsigned char)(0x80U | (ch & 63));
    }
    queued_len = (unsigned)(p - queued);
    queued_at = 0;
}

/* Navigation keys do not need to go through the Windows active codepage.
 * In the editor, preserve the ESC sequence contract of options.c.
 * In the dungeon, synthesize the original Rogue movement keystrokes. */
static int queue_navigation(const KEY_EVENT_RECORD *key)
{
    const int ctrl = (key->dwControlKeyState &
                     (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
    const int shift = (key->dwControlKeyState & SHIFT_PRESSED) != 0;
    char direction = 0;
    const char *sequence = NULL;
    /* Numeric keypad with NumLock on must remain digits: original Rogue
     * accepts a numeric command prefix, so treating 4 as left is wrong. */
    if (key->wVirtualKeyCode >= VK_NUMPAD1 &&
        key->wVirtualKeyCode <= VK_NUMPAD9 &&
        (key->dwControlKeyState & NUMLOCK_ON) &&
        key->uChar.UnicodeChar >= L'1' &&
        key->uChar.UnicodeChar <= L'9')
        return 0;

    switch (key->wVirtualKeyCode)
    {
    case VK_LEFT: case VK_NUMPAD4: direction = 'h'; sequence = "\033[D"; break;
    case VK_RIGHT: case VK_NUMPAD6: direction = 'l'; sequence = "\033[C"; break;
    case VK_UP: case VK_NUMPAD8: direction = 'k'; break;
    case VK_DOWN: case VK_NUMPAD2: direction = 'j'; break;
    case VK_NUMPAD7: direction = 'y'; break;
    case VK_NUMPAD9: direction = 'u'; break;
    case VK_NUMPAD1: direction = 'b'; break;
    case VK_NUMPAD3: direction = 'n'; break;
    case VK_HOME: sequence = "\033[H"; break;
    case VK_END: sequence = "\033[F"; break;
    case VK_DELETE:
        if (edit_mode) queue_ascii("\033[3~");
        else queue_unicode(127U);
        return 1;
    default: return 0;
    }
    if (edit_mode)
    {
        if (sequence) queue_ascii(sequence);
        else return 1; /* Diagonal keys have no editing action. */
    }
    else if (direction)
    {
        unsigned char move = (unsigned char)direction;
        if (ctrl) move = (unsigned char)(direction & 0x1f);
        else if (shift) move = (unsigned char)(direction - 'a' + 'A');
        queue_unicode(move);
    }
    return 1;
}

/* Prefer KeyDown, but allow surrogate halves that arrive only on KeyUp
 * from some ConPTY/IME combinations. Never duplicate characters when the
 * same surrogate was already reported on KeyDown and then echoed on KeyUp. */
static void queue_key_event(const KEY_EVENT_RECORD *key)
{
    unsigned int cp;
    WCHAR w = key->uChar.UnicodeChar;
    const int down = key->bKeyDown != FALSE;

    /* Navigation and control keys are KeyDown-only. */
    if (down && queue_navigation(key))
    {
        high_surrogate = 0;
        keydown_high = keydown_low = 0;
        return;
    }
    if (w >= 0xd800U && w <= 0xdbffU)
    {
        if (down)
        {
            keydown_high = w;
            high_surrogate = w;
        }
        else if (keydown_high == w)
            keydown_high = 0; /* KeyDown already supplied this half. */
        else
            high_surrogate = w; /* KeyUp-only high half. */
        return;
    }
    if (w >= 0xdc00U && w <= 0xdfffU)
    {
        if (down)
            keydown_low = w;
        else if (keydown_low == w)
        {
            keydown_low = 0; /* Duplicate low half. */
            return;
        }
        if (!high_surrogate) return;
        cp = 0x10000U + (((unsigned int)high_surrogate - 0xd800U) << 10)
             + ((unsigned int)w - 0xdc00U);
        high_surrogate = 0;
        queue_unicode(cp);
        return;
    }
    if (!down) return;
    if (w)
    {
        high_surrogate = 0;
        queue_unicode(w);
        return;
    }
    /* ConPTY can insert zero-character events BETWEEN the two surrogate
     * halves. Ignore unknown events rather than discarding a pending high
     * surrogate; retain navigation/control fallbacks for real keys. */
    if ((key->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) &&
        key->wVirtualKeyCode >= 'A' && key->wVirtualKeyCode <= 'Z')
    {
        high_surrogate = 0;
        queue_unicode((unsigned int)(key->wVirtualKeyCode - 'A' + 1));
    }
    else if (key->wVirtualKeyCode == VK_RETURN)
    {
        high_surrogate = 0;
        queue_unicode('\r');
    }
    else if (key->wVirtualKeyCode == VK_ESCAPE)
    {
        high_surrogate = 0;
        queue_unicode(27U);
    }
    else if (key->wVirtualKeyCode == VK_BACK)
    {
        high_surrogate = 0;
        queue_unicode(8U);
    }
}

static int byte_from_queue(void)
{
    if (queued_at < queued_len) return queued[queued_at++];
    queued_at = queued_len = 0;
    return -1;
}

static int read_pipe_byte(HANDLE handle, int timeout_ms)
{
    unsigned char byte;
    DWORD count = 0;
    DWORD start = GetTickCount();
    if (timeout_ms >= 0)
    {
        /* Pipe input is used by mintty/MSYS2; console handles are handled
         * by ReadConsoleInputW instead. PeekNamedPipe never consumes data. */
        for (;;)
        {
            if (!PeekNamedPipe(handle, NULL, 0, NULL, &count, NULL)) return -1;
            if (count != 0) break;
            if ((DWORD)(GetTickCount() - start) >= (DWORD)timeout_ms) return -1;
            Sleep(1);
        }
    }
    if (_read(0, &byte, 1) != 1) return -1;
    return byte;
}

int jec_win_read_byte_timeout(int timeout_ms)
{
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode, wait_time, count;
    DWORD start = GetTickCount();
    INPUT_RECORD ev;
    int next = byte_from_queue();
    if (next >= 0) return next;
    if (!h || h == INVALID_HANDLE_VALUE) return -1;
    if (!GetConsoleMode(h, &mode))
    {
        if (GetFileType(h) == FILE_TYPE_PIPE)
            return read_pipe_byte(h, timeout_ms);
        if (timeout_ms >= 0) return -1;
        return read_pipe_byte(h, timeout_ms);
    }
    wait_time = timeout_ms < 0 ? INFINITE : (DWORD)timeout_ms;
    for (;;)
    {
        /* Timed reads are for ESC disambiguation; ordinary reads block. */
        if (WaitForSingleObject(h, wait_time) != WAIT_OBJECT_0) return -1;
        if (!ReadConsoleInputW(h, &ev, 1, &count) || count != 1) return -1;
        if (ev.EventType == KEY_EVENT)
            queue_key_event(&ev.Event.KeyEvent);
        next = byte_from_queue();
        if (next >= 0) return next;
        if (timeout_ms >= 0 &&
            (DWORD)(GetTickCount() - start) >= (DWORD)timeout_ms) return -1;
        if (timeout_ms >= 0)
            wait_time = (DWORD)timeout_ms - (DWORD)(GetTickCount() - start);
    }
}

int jec_win_read_byte(void)
{
    return jec_win_read_byte_timeout(-1);
}
