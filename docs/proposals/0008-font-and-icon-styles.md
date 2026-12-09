# Proposal 0008: font and icon styles (UI 2 2.1.0)

Status: **draft 2026-12-09, for owner review**. Nothing is built yet. OS task T143 (owner, 2026-12-09): UI 2 honours the
Typeface and Icons settings with the fonts and icon families the OS offered under UI 1.

## Survey (2026-12-09)

**What the OS has (all still present, all in the core SDK `libminpocket.so.1`, never in UI 1):**

| Item | Today |
|---|---|
| Fonts | IDs 0-5: Monogram (compiled-in bitmap), Inter, Roboto, Source Sans 3, Noto Sans, Be Vietnam Pro (static Regular TTFs, OFL, `/usr/share/minpocket/fonts`) |
| Icon families | IDs 0-4: Pixelarticons (compiled in, 32 px), Lucide, Material Symbols Rounded, Phosphor, Tabler (`.mpi` packs, 46 semantic glyphs at 32 and 48 px, 8-bit coverage, `/usr/share/minpocket/icons`) |
| Theme packs | up to 2 fonts and 2 icon families per theme (`catalog.mpr`, `font-N.ttf`, `icons-N.mpi`), IDs `6 + theme*2 + slot` and `5 + theme*2 + slot` |
| Rasterizer | stb_truetype, antialiased, kerning, LRU glyph cache (512 entries, 1 MiB), fallback Inter then Monogram |
| Sizing | by capital height in px; Monogram scale `s` = cap height `7*s` |
| Preference | Settings keys `appearance-typeface`, `appearance-icons`; the writer publishes `/run/minpocket-style`; `mp_client_poll` sends `MP_EVENT_STYLE` (a = font, b = icons) |
| Boot rule | first frame uses Monogram/Pixelarticons with no I/O; the saved style is applied after the second refresh |

Under UI 1 every component drew text with `mp_font_*` and passed icons through `mp_style_resolve_icon`, so both
settings changed the whole interface live, apps included.

**What UI 2 has (2.0.0):** Monogram as a compiled bitmap table (6 px advance, 12 rows, type tokens XS..2XL = integer
scales 2,3,4,5,6,8) and Pixelarticons 2.4.2 as 1-bit 24x24 masks with a numeric `mp_ui_icon_id` enum. There is no API
to choose a font or icon source; text is measured as monospace in four places (Clay measure, ellipsis, HUD, markup).
The host library ignores `MP_EVENT_STYLE`. So the Settings rows save a value that nothing on screen uses.

## Goal and exit

The Typeface and Icons settings change every UI 2 screen and every UI 2 app, live, as under UI 1, including theme pack
fonts and icons. Monogram + Pixelarticons stays the default and stays pixel-identical to 2.0.0. Exit: on the MP1 each
of the 6 fonts and 5 families renders Home, Settings, Apps, dialogs, tray and one app correctly; Home stays < 750 ms;
scroll frame rate and RSS stay within the 7b numbers or the difference is explained.

## Design

**1. UI 2 gets glyph sources, not a rasterizer (minpocketui 2.1.0).** UI 2 stays OS-independent (no file paths, no
TTF code). A host hands it two optional providers:

```c
/* new in node MINPOCKET_UI_2.1; features MP_UI_FEATURE_TEXT_FACE (33), MP_UI_FEATURE_ICON_SOURCE (34) */
typedef struct mp_ui_glyph {
  const uint8_t *coverage;   /* 8-bit alpha, width*height, borrowed until the next call for this face */
  int width, height, left, top; /* bearing relative to the pen and the capital top */
  int advance;               /* pixels, kerning not included */
} mp_ui_glyph;

typedef struct mp_ui_text_face {
  size_t size;                               /* sizeof, zero-value rules as elsewhere */
  void *user;
  unsigned generation;                       /* change it whenever the face changes */
  int (*glyph)(void *user, uint32_t codepoint, int cap_px, mp_ui_glyph *out); /* 0 = not found */
  int (*kern)(void *user, uint32_t left, uint32_t right, int cap_px);         /* optional */
  int (*line_px)(void *user, int cap_px);                                    /* optional */
} mp_ui_text_face;

typedef struct mp_ui_icon_source {
  size_t size;
  void *user;
  unsigned generation;
  /* coverage for a UI 2 icon id at the asked edge; 0 = keep the built-in Pixelarticons glyph */
  int (*icon)(void *user, mp_ui_icon_id id, int edge_px, mp_ui_glyph *out);
} mp_ui_icon_source;

int mp_ui_set_text_face(mp_ui *ui, const mp_ui_text_face *face);     /* NULL = built-in Monogram */
int mp_ui_set_icon_source(mp_ui *ui, const mp_ui_icon_source *src);  /* NULL = built-in Pixelarticons */
```

Inside the library:
- one text path: a single `measure` and `draw` pair used by Clay measurement, ellipsis, the HUD and markup line math
  (the four monospace copies go). Clay's `fontId` carries the face generation so its measure cache cannot serve old
  widths.
- size mapping: type token scale `s` asks the face for cap height `7*s` (UI 1's `mp_font_draw(scale)` rule), so sizes
  match what UI 1 showed for the same setting.
- **line boxes do not change**: line height stays `line_rows x scale` whatever the face (see question 2), so only
  text widths vary; vertical layout, row heights and the tray stay as approved.
- coverage is blended by UI 2's own canvas code, so clipping, oriented canvases and layer buffers keep working. A
  glyph the face lacks falls back to built-in Monogram for that glyph.
- the render command hash includes both generations, so a style change redraws everything once and only once.
- icons: `mp_ui_icon` and markup icon nodes ask the source first, scaled to the icon's box with coverage alpha (the
  existing `icon_fit` path); a 0 answer draws the built-in mask, so unmapped icons keep Pixelarticons, as unmapped
  glyphs inherited a built-in family under UI 1.

**2. The OS feeds it from the core SDK (libminpocket 1.15.0, host 1.1.0).** Core gains one function that returns a
cached glyph's coverage, metrics and kerning from the selected face (`mp_style_glyph`, new symbol node), reusing the
existing stb_truetype cache, fallbacks and theme packs. The UI 2 host adapter:
- builds the text face from `mp_style_glyph` and the icon source from `mp_style_icon` with a fixed table from
  `mp_ui_icon_id` to the 46 semantic ids (`native/icons/semantics.json`);
- applies the saved style after the second refresh (boot rule unchanged), and again on every `MP_EVENT_STYLE`, for the
  launcher contexts (Home, Settings, status tray, overlays, charging) and for every app that uses `mp_ui2_host_run`,
  so apps follow the system style with no code of their own;
- selection Monogram + Pixelarticons sets no providers at all (the 2.0.0 path, zero cost).

**3. No new Settings work.** The Typeface, Icons and Apply theme defaults rows already exist and save the right keys.
The dead static row in `settings-catalog.c:93` is removed.

## Order of work

| Milestone | What | Where |
|---|---|---|
| 1 | providers API, single text path, coverage blend, generations in hash and Clay, test face (proportional, fake) and test icon source in headless tests; goldens for the default path unchanged; docs (COMPONENTS, DESIGN §11/§12), CHANGELOG 2.1.0 | minpocketui |
| 2 | `mp_style_glyph` in core, host adapter, icon id table, launcher wiring, `MP_EVENT_STYLE` in the host loop; OS takes UI 2 2.1.0 as `2.1.0-r1` | minpocket |
| 3 | device: captures of each font and each family on Home, Settings, Apps, a dialog, tray, an app; live switch; theme pack font (if one is installed); speed test, scroll fps, RSS | MP1 |

Each milestone is built, device-tested and confirmed before the next, like phase 7.

## Questions for review

1. **Where the rasterizer lives.** Recommended: UI 2 takes glyph providers and the OS feeds them from the core SDK's
   existing TTF code and packs (one rasterizer, theme packs work, UI 2 stays OS-independent). Alternative: copy
   stb_truetype and the `.mpi` reader into minpocketui so any host gets TTF fonts (bigger library, two copies).
2. **Line boxes.** Recommended: keep UI 2's Monogram line boxes for every face (only widths change, layouts stay as
   approved). Alternative: per-face line height (closer to each font's design, but row heights and lists would shift).
3. **Status tray meters and button badges.** UI 1 icon families also reshaped the battery levels, Wi-Fi states and
   the controller badges, keeping their meanings. Recommended: badges follow the family (as UI 1), but UI 2's drawn
   battery and Wi-Fi meters stay as they are (they show exact levels, and the critical red state is protection).
   Alternative: meters also follow the family's battery and Wi-Fi glyphs.
4. **Boot.** Recommended: the first two refreshes keep Monogram, the saved style applies right after (the UI 1 rule;
   Home may visibly switch face once at boot). Alternative: none without breaking the < 750 ms first-frame rule.
