# Design rules

Lifepad is a 480x480 touch screen (about 2.8 inches per side, ~170 px per inch) lying flat on a table. Up to four people read it from different sides, at arm's length, often in dim light, and tap it with fingers while doing something else. Every rule below comes from that.

## Workflow

1. **Sketch first.** Draw new or changed screens in `design/mockups.html` at 1:1 (480x480 CSS px = device px), using only the tokens below. Make interactions live in the sketch when they are not obvious from a still (gestures, sheets, animations).
2. **Document as you sketch.** `design/mockups.html` is also the user guide: keep its "How to play with Lifepad" table and figure captions in step with every interaction you add or change.
3. **Agree on the sketch** before writing LVGL code: a sketch is cheap to change, a screen in C is not.
4. **Implement** in the `core/src/ui*.c` module for that screen (see `knowledge/architecture/screens.md`) with shared static `lv_style_t` styles built from the same tokens (one place, created once at startup).
5. **Verify** in the simulator: capture each new screen and compare it with the sketch. Fix differences in the code or update the sketch, so they never disagree.

## Principles

- **Orientation is per seat.** Content that belongs to a player faces that player (their panel, their counters sheet). Shared screens (menus, dice, coin) face the bottom edge; the in-game menu can be turned 90 degrees per tap. Never make a player read upside-down text they need during play.
- **Seats follow the turn order.** Players are numbered clockwise from the bottom-left, and the turn passes clockwise (to the left, as in Magic).
- **Life first.** The life total is the largest element on the table (at least 80 px tall in a quadrant, 110 px in a half). Everything else is secondary and visibly smaller and dimmer.
- **Life zones, not life buttons.** The left half of a player panel is -1 and the right half +1 (in tall columns: lower half -1, upper half +1); holding repeats in steps of the hold-step setting (5 by default; 1, 5 or 10). The minus half is a muted tone of the player's color (black at 10 % over it) and the plus half the plain color, so the split reads at a glance; each half shows only its `-` or `+` glyph, with no button shape. Pressed: the minus half lightens (black at 3 %), the plus half brightens (white at 12 %). Controls that sit on a panel (name pill, chips) are above the zones in z-order and keep their own targets.
- **Show the running change.** Every life change shows a pill with the accumulated delta for 1.5 s after the last tap: `+N` in `gain` or `-N` in `loss`, always on black, never in a player color, placed in the half that matches its sign (losses on the minus half, gains on the plus half), toward the top outer corner without touching it: the hand tapping comes from the player's edge and would cover it lower down. It may briefly cover a long name or the corner crown. In columns the loss pill stays centered, just under the total.
- **Touch targets at least 56x56 px** (about 8.5 mm), with at least 8 px between targets. Pills and chips may be drawn smaller (30-36 px tall) only if their touch area is extended to 56 px (`lv_obj_set_ext_click_area`) and nothing else interactive sits in that extension. Small things may show state but must not be the only way to change it: tapping them opens a sheet with full-size controls. Exception: the TAX chip changes state on a tap (+2 per cast), since casting is when a player wants one touch; its fixes are visible elsewhere (History → Undo, the counters sheet from the other chips) and its hold only adds a shortcut. Exception: options inside a segmented control (and the seat buttons of the Drain sheet, which work like one) are 48 px tall with 4 px between them, inside a 56 px control; they sit on a still sheet, never on a panel being tapped during play.
- **Fast, but never lossy.** Prefer one tap plus a safety net to long presses: leaving a game keeps it (Play offers "Resume game"); a destructive action (Restart) arms on the first tap and fires on a second tap within 3 s. Long presses are not used for anything people need to find.
- **Do not rely on color alone.** Commander damage chips pair the opponent's color with a fixed order; the active player has both an outline and a gold name pill; selected options also change outline, not only hue.
- **Contrast.** White text on any player color must meet 4.5:1 (WCAG AA). Secondary text on surfaces must meet 4.5:1 too; disabled elements use opacity 0.4 and are never the only hint.
- **Vertical swipe belongs to the main menu pager.** A page in the pager must fit 480x480 without scrolling; more content goes to a sub-screen. Each page names its neighbours: a hint at the top for the previous page and at the bottom for the next one.
- **Optional counters stay hidden until enabled.** Poison is off by default; commander damage only appears in Commander games.
- **Calm by default.** Dark neutral background, saturated but deep player colors, one warm accent. No decoration that does not carry information.

## Tokens

| Token | Value | Use |
|---|---|---|
| `bg` | `#0c0d10` | Screen background, gaps between panels |
| `surface` | `#17191e` | Cards, sheets, menu rows, the hub |
| `surface-2` | `#22252c` | Selected or raised surfaces, chips on dark |
| `line` | `#30343d` | Separators, unselected outlines |
| `text` | `#f4f6f8` | Primary text |
| `text-2` | `#a5adb9` | Secondary text and captions |
| `accent` | `#f0b94d` | Primary action, selection, the active player's outline and name pill |
| `on-accent` | `#1a1408` | Text on the accent |
| `danger` | `#ec7a70` | Destructive actions only |
| `gain` | `#4ade80` | `+N` life pill text (on black) |
| `loss` | `#f87171` | `-N` life pill text (on black), lethal commander damage |

Player palette (white text is at least 4.5:1 on all of them); defaults in seat order are red, blue, green, violet, so the four-player table looks like the logo. A game of N players uses the first N, so the 2- and 3-player colors are a subset of the 4-player ones. Red/green and blue/violet are close under color blindness; with four players each pair sits diagonally:

| Name | Value | Name | Value |
|---|---|---|---|
| blue | `#1a6dcc` | amber | `#a16207` |
| red | `#c5483a` | teal | `#0e7490` |
| green | `#15803d` | pink | `#cd3f77` |
| violet | `#7e22ce` | slate | `#475569` |

The accent outline is under 3:1 on some player colors, so the active outline always has a dark inner ring (black at 30 %) and the gold name pill as a second cue.

Shapes and spacing:

- 8 px grid. Gaps between player panels 6 px. Screen margin 24-40 px on menus.
- Radius: panels 18 px, cards, rows and tiles 14 px, sheets 22 px, pills and chips fully round.
- Life glyphs `-` / `+`: rounded bars, white at about 72 % opacity; 22x4 px in quadrants, 28x5 px in halves and columns (no font needed).
- Name pill: 36 px tall, black at 20 % (gold for the active player, reading "Player N ▸"); centered at the top of quadrants and columns, at the outer top-left of wide halves so it never meets the hub.
- Chips: 30 px tall, black at 25 % on player colors or `surface-2` on menus. In the commander damage chip, an opponent's dot and number at 0 are drawn at 40 % opacity, so the chip only stands out once a commander has dealt damage.
- Monarch crown: a solid `accent` icon, no text, placed by Settings → Table → Crown: inside the name pill (default), a chip in the chips row (when the row wraps it starts the bottom line, beside commander damage), or in the top corner away from the hub. The life total keeps all its space.
- Split panels in LVGL: draw the muted half as one rounded rectangle plus one square rectangle covering its inner edge, instead of `clip_corner`, which is expensive in software rendering.
- Hub: 72 px circle in `surface` with a 2 px `line` border, at the screen center above all panels.

Type (Montserrat, SIL OFL): titles 32-34 px weight 800; labels 14-18 px weight 600-700; captions 12-13 px weight 600 in `text-2`; life totals 84-120 px weight 800.

## LVGL constraints

- Built-in Montserrat goes up to 48 px and one weight, and lacks `Ñ`, `·` and the minus sign. Life totals, titles and text use fonts generated by `tools/gen_fonts.py` (Montserrat ExtraBold and Bold, under `core/assets/` with the OFL notice); add any new character there. Keep the built-in fonts for `LV_SYMBOL_*` and plain ASCII captions.
- Icons are A8 images drawn by `tools/gen_icons.py` from our own shapes (ADR 0003); add new ones there, never third-party artwork.
- The ESP32-S3 renders in software: avoid large shadows, blurs and gradients over big areas. Each rotated panel renders through a layer, so keep rotated objects few and sized to their content.
- Animations: 150-250 ms, ease-out, on small areas (pressed states, pills). The dice roll (0.9 s spin of small images plus label updates) and the coin flip are the only longer ones.
- Every pointer handed to LVGL as `user_data` or style must outlive its objects (static storage), and screens are built once at startup.

## Review checklist

- [ ] Each player's info faces that player; shared screens face the bottom edge.
- [ ] Life is the dominant element; nothing else competes with it.
- [ ] Life changes by tapping panel halves; the delta pill uses `gain` / `loss` on black.
- [ ] All interactive targets are at least 56x56 px (drawn or extended) with 8 px spacing.
- [ ] Destructive actions need a second tap; leaving keeps the game; no hidden long presses.
- [ ] Colors come from the tokens; text contrast is AA.
- [ ] Information is not encoded by color alone.
- [ ] Menu pages fit without scrolling and show previous/next hints.
- [ ] `design/mockups.html` documents every interaction the screen has.
- [ ] The simulator capture matches the sketch.
