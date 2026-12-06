/* Windows-only master-mode password I/O and DES crypt compatibility.
 * Normal Rogue builds never include this translation unit.  Do not
 * replace the historical salt or hashed password with a Windows hash.
 */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <conio.h>
#include <stdio.h>
#include <string.h>
#include "rogue_windows_wizard.h"

/* FreeSec xcrypt.c, also used by Rogue 5.4.5 JEC. */
extern char *xcrypt(const char *key, const char *salt);

char *jec_win_wizard_crypt(const char *plain, const char *salt)
{
    return xcrypt(plain, salt);
}

/* Original crypt(3) handles at most eight seven-bit password characters.
 * _getwch reads without echo, while leaving game input with readchar().
 * Do not let an extended key masquerade as printable text.
 */
char *jec_win_wizard_getpass(const char *prompt)
{
    static char buf[9];
    size_t used = 0;
    int ch;
    memset(buf, 0, sizeof buf);
    if (prompt != NULL) {
        fputs(prompt, stderr);
        fflush(stderr);
    }
    for (;;) {
        ch = _getwch();
        if (ch == '\r' || ch == '\n') break;
        if (ch == 27) { memset(buf, 0, sizeof buf); return NULL; }
        if (ch == 0 || ch == 0xe0) { (void)_getwch(); continue; }
        if (ch == '\b' || ch == 127) {
            if (used > 0) buf[--used] = '\0';
            continue;
        }
        if (ch >= 0x20 && ch <= 0x7e && used < sizeof buf - 1)
            buf[used++] = (char)ch;
    }
    fputc('\n', stderr);
    return buf;
}
#endif
