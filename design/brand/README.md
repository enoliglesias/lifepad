# Brand files

The Lifepad logo and wordmark as files to use outside the app, for example to engrave on the enclosure.

| File | Use |
|---|---|
| `lifepad_engrave.svg` | Logo with "Lifepad" under it, one color, for engraving or cutting |
| `lifepad_engrave_logo_only.svg` | The logo alone, one color |
| `lifepad_color.svg` | Logo and wordmark in color on the dark background, as on the boot screen |
| `*.png` | Previews of the SVGs |

- **Paths only.** The SVGs hold no fonts, masks or transforms. "Lifepad" is already converted to outlines, and the one-color files use the even-odd fill rule, so the signs, the gaps and the ring around the hub are real holes. In `lifepad_engrave.svg` the logo and the wordmark are separate groups (`logo`, `wordmark`).
- **Geometry.** The logo is the one `tools/gen_icons.py` draws (a 100x100 unit grid). The wordmark and the gap below the logo keep the boot screen's proportions: a 150 px logo, a 26 px gap and "Lifepad" in Montserrat ExtraBold at 46 px. The files have no physical scale; size them where they are used.
- **Smallest detail.** The signs' bars are 6 units wide, 6 % of the logo's width: about 1.8 mm on a 30 mm logo.
- **License.** The logo is the project's own drawing. The wordmark is Montserrat ExtraBold turned into outlines, under the SIL Open Font License 1.1 (`core/assets/OFL.txt`).
