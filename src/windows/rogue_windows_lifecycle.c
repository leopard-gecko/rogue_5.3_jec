/* Rogue 5.3 JEC: Explorer launches, save picker, resize, shell lifecycle.
 * Isolated from curses and game state. Conservative about unknown parents:
 * do not change existing cmd/PowerShell/MSYS2/Windows Terminal sessions.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <commdlg.h>
#include <conio.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "rogue_windows.h"
#include "rogue_windows_lifecycle.h"
#include "../jec/language.h"

/* This is only a best-effort heuristic: Windows has no universal
 * "started from Explorer" flag. A known interactive shell always wins
 * over parent guesses. Unknown ownership stays undecided until a later
 * try after PDCurses initialized, as in Rogue 5.4.5 JEC. */
static int direct_launch_permission = 0; /* 0 undecided, 1 yes, -1 no */
static int resize_applied = 0;

static int is_interactive_shell(const WCHAR *name)
{
    static const WCHAR *const shells[] = {
        L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"bash.exe",
        L"sh.exe", L"mintty.exe", L"wsl.exe", L"zsh.exe",
        L"fish.exe", L"nu.exe", NULL
    };
    int i;
    for (i = 0; shells[i] != NULL; ++i)
        if (_wcsicmp(name, shells[i]) == 0) return 1;
    return 0;
}

/* -1: shell parent; 1: launcher; 0: unknown. */
static int launch_parent_kind(void)
{
    HANDLE snap;
    PROCESSENTRY32W e;
    DWORD self = GetCurrentProcessId(), parent = 0;
    int kind = 0;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    e.dwSize = sizeof e;
    if (Process32FirstW(snap, &e))
    {
        do {
            if (e.th32ProcessID == self) {
                parent = e.th32ParentProcessID;
                break;
            }
        } while (Process32NextW(snap, &e));
    }
    if (parent != 0 && Process32FirstW(snap, &e))
    {
        do {
            const WCHAR *name;
            if (e.th32ProcessID != parent) continue;
            name = e.szExeFile;
            if (is_interactive_shell(name)) kind = -1;
            else if (_wcsicmp(name, L"explorer.exe") == 0 ||
                     _wcsicmp(name, L"wt.exe") == 0 ||
                     _wcsicmp(name, L"WindowsTerminal.exe") == 0 ||
                     _wcsicmp(name, L"WindowsTerminalPreview.exe") == 0 ||
                     _wcsicmp(name, L"OpenConsole.exe") == 0 ||
                     _wcsicmp(name, L"conhost.exe") == 0)
                kind = 1;
            break;
        } while (Process32NextW(snap, &e));
    }
    CloseHandle(snap);
    return kind;
}

static int only_console_client(void)
{
    DWORD processes[32];
    DWORD count = GetConsoleProcessList(processes, 32);
    return count == 1 && processes[0] == GetCurrentProcessId();
}

/* -1 = lookup failed, 0 = no shell attached, 1 = shell attached. */
static int console_has_shell(void)
{
    DWORD clients[64], count, i;
    HANDLE snap;
    PROCESSENTRY32W entry;
    int found = 0;

    count = GetConsoleProcessList(clients, 64);
    if (count == 0 || count > 64) return -1;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return -1;
    entry.dwSize = sizeof entry;
    if (Process32FirstW(snap, &entry))
    {
        do {
            if (!is_interactive_shell(entry.szExeFile)) continue;
            for (i = 0; i < count; ++i)
                if (clients[i] == entry.th32ProcessID) {
                    found = 1;
                    break;
                }
            if (found) break;
        } while (Process32NextW(snap, &entry));
    }
    else {
        CloseHandle(snap);
        return -1;
    }
    CloseHandle(snap);
    return found;
}

int jec_win_is_direct_launch(void)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    int parent, shell;

    if (direct_launch_permission != 0) return direct_launch_permission == 1;
    /* No start menu, resize, or end pause for redirected I/O / PTYs. */
    if (!in || in == INVALID_HANDLE_VALUE ||
        !out || out == INVALID_HANDLE_VALUE ||
        !GetConsoleMode(in, &mode) || !GetConsoleMode(out, &mode))
        return 0;
    parent = launch_parent_kind();
    if (parent < 0) {
        direct_launch_permission = -1;
        return 0;
    }
    shell = console_has_shell();
    if (shell > 0) {
        direct_launch_permission = -1;
        return 0;
    }
    /* Inconclusive process/console checks are not positive evidence. */
    if (shell < 0) return 0;
    if (parent > 0 || only_console_client())
        direct_launch_permission = 1;
    return direct_launch_permission == 1;
}

/* Shrink the viewport BEFORE shrinking the buffer. Unlike the original
 * single SetConsoleWindowInfo(80x24), this works with a larger initial
 * buffer/window on Console Host. Only resize an otherwise private console. */
static void resize_console_host(HANDLE out)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    COORD maximum, expanded, size;
    SMALL_RECT rect;
    SHORT visible_w, visible_h;
    if (!GetConsoleScreenBufferInfo(out, &info)) return;
    maximum = GetLargestConsoleWindowSize(out);
    if (maximum.X < 80 || maximum.Y < 24) return;
    visible_w = (SHORT)(info.srWindow.Right - info.srWindow.Left + 1);
    visible_h = (SHORT)(info.srWindow.Bottom - info.srWindow.Top + 1);
    rect.Left = 0; rect.Top = 0;
    rect.Right = (visible_w < 80 ? visible_w : 80) - 1;
    rect.Bottom = (visible_h < 24 ? visible_h : 24) - 1;
    if (!SetConsoleWindowInfo(out, TRUE, &rect)) return;
    expanded = info.dwSize;
    if (expanded.X < 80) expanded.X = 80;
    if (expanded.Y < 24) expanded.Y = 24;
    if (!SetConsoleScreenBufferSize(out, expanded)) return;
    size.X = 80; size.Y = 24;
    if (!SetConsoleScreenBufferSize(out, size)) return;
    rect.Right = 79; rect.Bottom = 23;
    (void)SetConsoleWindowInfo(out, TRUE, &rect);
}

static void resize_pseudoconsole(HANDLE out)
{
    static const char request[] = "\033[8;24;80t";
    DWORD mode, written;
    if (!GetConsoleMode(out, &mode)) return;
    if (!(mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) &&
        !SetConsoleMode(out, mode | ENABLE_PROCESSED_OUTPUT |
                               ENABLE_VIRTUAL_TERMINAL_PROCESSING))
        return;
    (void)WriteFile(out, request, sizeof request - 1, &written, NULL);
}

void jec_win_resize_direct_launch(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    HWND window;
    if (!jec_win_is_direct_launch() ||
        !out || out == INVALID_HANDLE_VALUE || resize_applied)
        return;
    window = GetConsoleWindow();
    /* ConPTY can offer a hidden compatibility HWND: never use old Win32
     * window-size APIs for it, and do not resize an existing shell. */
    if (window != NULL && IsWindowVisible(window) && only_console_client())
        resize_console_host(out);
    resize_pseudoconsole(out);
    resize_applied = 1;
}

void jec_win_retry_direct_launch_resize(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    /* Recheck an unknown launch only after curses has initialized. */
    if (!jec_win_is_direct_launch()) return;
    if (!resize_applied) {
        jec_win_resize_direct_launch();
        return;
    }
    /* PDCursesMod may overwrite a ConPTY size request during initscr().
     * Reassert it only for a launch already known to own its console. */
    if (out && out != INVALID_HANDLE_VALUE)
        resize_pseudoconsole(out);
}

static int default_save_exists(const char *utf8)
{
    DWORD attr;
    wchar_t *wide;
    if (!utf8 || !*utf8) return 0;
    wide = jec_win_to_wide(utf8);
    if (!wide) return 0;
    attr = GetFileAttributesW(wide);
    free(wide);
    return attr != INVALID_FILE_ATTRIBUTES &&
        !(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static char *pick_save_file(void)
{
    /* This is a supplementary user convenience. The save implementation
     * will still validate every picked file before accepting it. */
    WCHAR name[32768] = L"";
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFile = name;
    ofn.nMaxFile = (DWORD)(sizeof name / sizeof name[0]);
    ofn.lpstrFilter = L"Rogue saves (*.save)\0*.save\0All files (*.*)\0*.*\0\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return NULL;
    return jec_win_to_utf8(name);
}

int jec_win_select_saved_game(const char *default_path, char **selected)
{
    int key;
    if (!selected) return 0;
    *selected = NULL;
    if (!jec_win_is_direct_launch() || !default_save_exists(default_path))
        return 0;
    for (;;) {
        printf("\n                 Rogue 5.3 JEC\n\n");
        printf("%s\n\n", JSTR("セーブした冒険が見つかりました。", "A saved adventure was found."));
        printf("[R/Enter] %s\n", JSTR("セーブした冒険を再開する", "Resume saved adventure"));
        printf("[N]       %s\n", JSTR("新しい冒険を始める", "Start a new adventure"));
        printf("[F]       %s\n", JSTR("別のセーブファイルを選ぶ", "Choose another save file"));
        printf("[Q]       %s\n\n", JSTR("終了する", "Quit"));
        fputs(JSTR("キーを押してください: ", "Press a key: "), stdout);
        fflush(stdout);
        key = _getwch();
        if (key == 0 || key == 0xe0) { (void)_getwch(); continue; }
        putchar('\n');
        if (key == 'q' || key == 'Q' || key == 27) return -1;
        if (key == 'n' || key == 'N') return 0;
        if (key == 'r' || key == 'R' || key == '\r' || key == '\n') {
            *selected = _strdup(default_path);
            return *selected ? 1 : -1;
        }
        if (key == 'f' || key == 'F') {
            *selected = pick_save_file();
            if (*selected) return 1;
        }
    }
}

int jec_win_shell_escape(void)
{
    STARTUPINFOW start;
    PROCESS_INFORMATION child;
    WCHAR path[32768], *cmd;
    DWORD n, status;
    size_t len;
    n = GetEnvironmentVariableW(L"COMSPEC", path, 32768);
    if (n == 0 || n >= 32768) wcscpy(path, L"cmd.exe");
    len = wcslen(path);
    if (len > 32760) return -1;
    cmd = (WCHAR *)malloc((len + 4) * sizeof *cmd);
    if (!cmd) return -1;
    swprintf(cmd, len + 4, L"\"%ls\"", path);
    memset(&start, 0, sizeof start); start.cb = sizeof start;
    memset(&child, 0, sizeof child);
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, 0,
                        NULL, NULL, &start, &child)) {
        free(cmd); return -1;
    }
    free(cmd);
    status = WaitForSingleObject(child.hProcess, INFINITE);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return status == WAIT_OBJECT_0 ? 0 : -1;
}

void jec_win_wait_before_exit(void)
{
    int key;
    if (!jec_win_is_direct_launch()) return;
    printf("\n%s", JSTR("［リターンを押してください］", "[Press return to exit]"));
    fflush(stdout);
    do {
        key = _getwch();
        if (key == 0 || key == 0xe0) (void)_getwch();
    } while (key != '\r' && key != '\n' && key != 4);
    putchar('\n');
}
