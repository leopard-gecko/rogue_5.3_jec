#ifndef JROGUE_LANGUAGE_H
#define JROGUE_LANGUAGE_H

/* 5.4.5 JEC-compatible language foundation.
 * Priority: ROGUEOPTS language=ja/en/auto > build default > OS language.
 * Phase 2 connects ROGUEOPTS, interactive options and UTF-8 editing. */
#ifndef DEFAULT_LANGUAGE
#define DEFAULT_LANGUAGE 0
#endif
#ifdef DEFAULT_JAPANESE
#undef DEFAULT_JAPANESE
#endif
#if DEFAULT_LANGUAGE == 1
#define DEFAULT_JAPANESE 1
#else
#define DEFAULT_JAPANESE 0
#endif

extern int jrogue_lang_is_japanese;
void jrogue_init_locale(void);
void jrogue_detect_language(void);
void jrogue_apply_language(void);
void jrogue_apply_options_language(void);
const char *jrogue_str(const char *ja, const char *en);
int jrogue_chr(int ja, int en);
const char *jrogue_language_code(void);
int jrogue_set_language(const char *lang);

#define JSTR(ja, en) jrogue_str((ja), (en))
#define JCHR(ja, en) jrogue_chr((ja), (en))
#if DEFAULT_JAPANESE
#define JSTR_STATIC(ja, en) ja
#define JCHR_STATIC(ja, en) ja
#else
#define JSTR_STATIC(ja, en) en
#define JCHR_STATIC(ja, en) en
#endif
#endif
