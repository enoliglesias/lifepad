---
title: Screen text
status: active
---

# Screen text

Every word the screens show comes from one table, in English and Spanish, so the language setting ([settings](settings.md)) can change all of them at once.

## The table

- **One list, both languages.** `core/include/lifepad/text.h` lists each text once in `LP_TEXT_LIST`: an id (`LP_TEXT_...`), the English and the Spanish, side by side. The same list makes the `lp_text_t` enum and, in `core/src/text.c`, one array per language.
- **Lookup.** `lp_text(language, id)` returns the text, or `""` for an invalid language or id; never NULL.
- **Identity.** `lp_text_find(text, &id)` tells whether a pointer is one of the table's own strings, in any language, and which. It compares pointers, not contents, so a copy of a table text is not found. Each text is its own named array, never a bare literal, so two ids that read the same in one language ("Commander" the format and "Commander" the way out, "Comandante" in Spanish) still have different addresses: compilers merge identical literals, not distinct objects. The UI uses it to switch labels from one language to the other ([screens](../architecture/screens.md)).
- **Formats.** Some texts are `printf` formats (`"%u players"`). Both languages of a text take the same conversions in the same order, so the UI passes the same arguments whatever the language; the Spanish wording is arranged around that. The compiler cannot check a format that comes from the table, so the test keeps the list of what each format takes.
- **Plurals.** Where a count changes the word, the table has one text for 1 and one for the rest (`LP_TEXT_GAMES_N_ONE`, `LP_TEXT_GAMES_N_MANY`), and the UI picks one. Signed life changes use the absolute value.
- **What stays as is.** Player names, numbers, `LIFEPAD`, `Standard` and `Commander` (the formats' names, as Spanish players say them), `TAX` on the panel chip (`IMPUESTO` does not fit; the counters sheet says "Impuesto") and Wizards of the Coast's Fan Content notice, which the policy asks for word for word, are the same in both languages. The language names on the setting are each in their own language, so either can be found whichever one shows.
- **Source encoding.** The sources are UTF-8, and MSVC builds with `/utf-8`, so the table writes `á`, `ñ`, `·` and `−` as they are.

## Tests

`core/tests/test_text.c` checks that every id has a non-empty text in both languages, that both texts of every id take exactly the conversions its list of formats gives (none for a text not listed; flags, width and `%%` aside), that invalid input gives `""`, and that `lp_text_find` finds the table's pointers in both languages and nothing else.
