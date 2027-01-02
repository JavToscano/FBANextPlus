#ifndef FBA_LANG_H
#define FBA_LANG_H

// The menu's texts in the language chosen. They're written in English where they're used, and looked up in the
// languages' files: lang/*.txt, built in, and the console's own in a lang folder beside the program. UTF-8.

// Reads them all. English is always the first, at 0, and chosen until lang_set.
void lang_load();
int lang_count();
void lang_set(int language);
int lang_get();
// Its name, as it writes it itself, and its code, which is its file's name.
const char *lang_name(int language);
const char *lang_code(int language);
// The language with that code, or the one for the console's language number. -1 without one.
int lang_find(const char *code);
int lang_for_console(unsigned number);
// The text in the language chosen, or else as it came.
const char *tr(const char *english);

#endif
