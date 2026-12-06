/* Legacy wizard authentication only; never linked into a normal build. */
#ifndef ROGUE53_WINDOWS_WIZARD_H
#define ROGUE53_WINDOWS_WIZARD_H
#if defined(_WIN32) && defined(MASTER)
char *jec_win_wizard_getpass(const char *prompt);
char *jec_win_wizard_crypt(const char *plain, const char *salt);
#endif
#endif
