#ifndef LANG_H
#define LANG_H

#include <wchar.h>

typedef enum {
    LANG_EN = 0, // Mặc định: Tiếng Anh
    LANG_VI = 1  // Tiếng Việt
} AppLang;

extern AppLang g_lang;

static inline const wchar_t *Tr(const wchar_t *en, const wchar_t *vi) {
    return (g_lang == LANG_VI) ? vi : en;
}

#endif // LANG_H