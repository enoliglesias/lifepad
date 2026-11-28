---
title: "ADR 0005: One text table, and switching language by label pointers"
status: accepted
---

# ADR 0005: One text table, and switching language by label pointers

## Context

The screens get a language setting, English or Spanish, applied at once. There are about 360 texts spread over the UI modules. Every screen is built once at startup and kept, and building them again on a language change would free and allocate about 3,200 objects in the LVGL pool, which the firmware avoids after startup.

## Decision

- **One table.** All texts live in `LP_TEXT_LIST` (`core/include/lifepad/text.h`), each id with its English and Spanish side by side, read through `lp_text`. It is plain C in `lifepad_core`, so host tests check it ([text](../domain/text.md)).
- **Fixed texts point into the table.** A label that shows a fixed text gets the table's own string with `lv_label_set_text_static`, never a copy.
- **Except labels cut with an ellipsis.** In `LV_LABEL_LONG_DOT` mode LVGL writes the dots into the label's text, which a table string cannot take, so such a label gets a copy and keeps the text's id in its `user_data`. Labels enter that mode only through one helper, which first turns a table pointer into a tagged copy, and texts built from numbers or names on such a label go through another, which drops the tag.
- **Switching walks the tree.** On a language change the UI walks every object once. Each label whose text pointer is one of the table's strings (`lp_text_find`), or that carries an id in its `user_data`, gets the same id in the new language. Texts built with numbers or names are rebuilt by the modules' own refresh functions, which the switch calls.
- **The keyboard.** The name keyboard's key map is writable: a switch puts the new language's Clear, space and Save into its bottom row and sets the map again. Those keys are told apart by position, not text.

## Consequences

- **Memory.** No registry and no objects created: a static label costs no copy of its text; only the ellipsis labels and the texts the refreshes rebuild take new copies, as they do on any refresh. The switch's time on the board is still to be measured; it runs once per tap.
- **Ellipsis labels.** A label that took a built text keeps no id, so a switch leaves it to its screen's refresh; the switch also honors an id only on a label still in dot mode.
- **Discipline.** A fixed text set with `lv_label_set_text` (a copy) would stay in the old language after a switch, and a formatted text that no refresh rebuilds would too. New screens use the text helpers, and the switch's list of refreshes grows with them.
- **Formats.** Both languages of a format take the same arguments in the same order, which limits how freely the Spanish can be worded. The compiler cannot check a format read from the table, so the text test lists the arguments of every format and checks both languages against it.
