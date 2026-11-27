#include "lifepad/text.h"

#include <stddef.h>

/* Each text is its own array, not a bare literal: compilers merge identical literals, and two ids that read the same
 * in one language but not the other ("Commander" the format, "Commander" the way out) must keep apart, since the UI
 * tells which id a label shows from its text pointer. */
#define LP_TEXT_ARRAYS(id, english, spanish)   \
    static const char k_en_##id[] = english;   \
    static const char k_es_##id[] = spanish;
LP_TEXT_LIST(LP_TEXT_ARRAYS)
#undef LP_TEXT_ARRAYS

#define LP_TEXT_ENGLISH(id, english, spanish) [id] = k_en_##id,
#define LP_TEXT_SPANISH(id, english, spanish) [id] = k_es_##id,
static const char *const k_texts[LP_LANGUAGE_COUNT][LP_TEXT_COUNT] = {
    [LP_LANGUAGE_ENGLISH] = {LP_TEXT_LIST(LP_TEXT_ENGLISH)},
    [LP_LANGUAGE_SPANISH] = {LP_TEXT_LIST(LP_TEXT_SPANISH)},
};
#undef LP_TEXT_ENGLISH
#undef LP_TEXT_SPANISH

const char *lp_text(lp_language_t language, lp_text_t id)
{
    if ((unsigned)language >= (unsigned)LP_LANGUAGE_COUNT || (unsigned)id >= (unsigned)LP_TEXT_COUNT) {
        return "";
    }
    return k_texts[language][id];
}

bool lp_text_find(const char *text, lp_text_t *id)
{
    if (text == NULL || id == NULL) {
        return false;
    }
    for (int language = 0; language < LP_LANGUAGE_COUNT; language++) {
        for (int i = 0; i < LP_TEXT_COUNT; i++) {
            if (k_texts[language][i] == text) {
                *id = (lp_text_t)i;
                return true;
            }
        }
    }
    return false;
}
