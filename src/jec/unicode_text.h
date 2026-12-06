/* Common UTF-8/grapheme display API from Rogue 5.4.5 JEC.
 * Standalone: no curses, OS locale, or game-state dependency. */
#ifndef JROGUE_UNICODE_TEXT_H
#define JROGUE_UNICODE_TEXT_H
#include <stddef.h>
size_t jrogue_text_next(const char *text, size_t pos);
size_t jrogue_text_prev(const char *text, size_t pos);
size_t jrogue_text_prefix(const char *text, size_t max_bytes);
int jrogue_text_width(const char *text);
int mbstrlen(const char *text);
int jrogue_text_width_n(const char *text, size_t max_bytes);
size_t jrogue_text_prefix_cells(const char *text, int max_cells);
void jrogue_text_append_labeled(char *dst, size_t dst_size, int max_cells,
                                const char *before, const char *label,
                                const char *after);
#endif
