/* 5.4.5-style language state, UI refresh and standard fruit synchronization. */
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <locale.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "language.h"
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
int jrogue_lang_is_japanese = DEFAULT_JAPANESE;

static int lang_equals(const char *value, const char *expected)
{
    if (value == NULL) return FALSE;
    while (*value && *expected) {
        if (tolower((unsigned char)*value) !=
            tolower((unsigned char)*expected)) return FALSE;
        ++value;
        ++expected;
    }
    return *value == '\0' && *expected == '\0';
}
#ifndef _WIN32
static int locale_is_ja(const char *locale)
{
    if (locale == NULL ||
        tolower((unsigned char)locale[0]) != 'j' ||
        tolower((unsigned char)locale[1]) != 'a') return FALSE;
    return locale[2] == '\0' || locale[2] == '_' ||
           locale[2] == '-' || locale[2] == '.' || locale[2] == '@';
}
#endif
void jrogue_init_locale(void)
{
#ifdef _WIN32
    if (setlocale(LC_ALL, ".UTF8") == NULL)
        (void)setlocale(LC_ALL, "");
#else
    (void)setlocale(LC_ALL, "");
#endif
}
static int jrogue_os_language_is_japanese(void)
{
#ifdef _WIN32
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE;
#else
    const char *locale = getenv("LC_ALL");
    if (locale == NULL || !*locale) locale = getenv("LC_MESSAGES");
    if (locale == NULL || !*locale) locale = getenv("LANG");
    return locale_is_ja(locale);
#endif
}
void jrogue_detect_language(void)
{
#if DEFAULT_LANGUAGE == 1
    jrogue_lang_is_japanese = TRUE;
#elif DEFAULT_LANGUAGE == 2
    jrogue_lang_is_japanese = FALSE;
#else
    jrogue_lang_is_japanese = jrogue_os_language_is_japanese();
#endif
}
const char *jrogue_str(const char *ja, const char *en)
{
    return jrogue_lang_is_japanese ? ja : en;
}
int jrogue_chr(int ja, int en)
{
    return jrogue_lang_is_japanese ? ja : en;
}
const char *jrogue_language_code(void)
{
    return jrogue_lang_is_japanese ? "ja" : "en";
}
int jrogue_set_language(const char *lang)
{
    if (lang_equals(lang, "ja")) {
        jrogue_lang_is_japanese = TRUE; return TRUE;
    }
    if (lang_equals(lang, "en")) {
        jrogue_lang_is_japanese = FALSE; return TRUE;
    }
    if (lang_equals(lang, "auto")) {
        jrogue_lang_is_japanese = jrogue_os_language_is_japanese(); return TRUE;
    }
    return FALSE;
}

/* Apply explicit display names when changing language (no text dictionary). */
extern char Fruit[];
extern void jrogue_apply_object_names(void);
extern void jrogue_apply_init_language(void);
extern void jrogue_apply_help_language(void);
extern int jrogue_rebuild_scroll_names(void);
void
jrogue_apply_language(void)
{
    jrogue_apply_options_language();
    jrogue_apply_object_names();
    jrogue_apply_init_language();
    jrogue_apply_help_language();
    /* IDs are language-independent: rebuild current-language titles without RNG.
     * Safe even before the first init_names(): zero word counts are skipped. */
    (void) jrogue_rebuild_scroll_names();
    if (strcmp(Fruit, "slime-mold") == 0 ||
        strcmp(Fruit, "ネバネバかび") == 0)
        strcpy(Fruit, JSTR("ネバネバかび", "slime-mold"));
}
