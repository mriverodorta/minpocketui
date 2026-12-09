# Proposal 0008: font and icon styles (UI 2 2.1.0)

Status: **done 2026-12-09** (approved "Approve, start M1"; milestones 1-3 confirmed by the owner; released as 2.1.0). OS task T143 (owner, 2026-12-09): UI 2 honours the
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
- **line boxes follow the face** (owner answer 2): the line height comes from the face's own metrics at the asked
  cap height (`line_px`: ascent + descent + line gap, rounded to whole pixels), and every component that sizes from
  text (rows, list items, legends, dialogs, headers, wrapped text) takes its height from the measured line box
  instead of fixed Monogram rows. Monogram keeps `line_rows x scale`, so the default stays pixel-identical. Spacing
  tokens (gaps, padding, gutters) stay as they are.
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
- applies the saved style on every `MP_EVENT_STYLE`, for the launcher contexts (Home, Settings, overlays, charging)
  and for every app that uses `mp_ui2_host_run`, so apps follow the system style with no code of their own;
- **the status tray is excluded** (owner answer 3): its text and icons always use built-in Monogram and Pixelarticons
  and its drawn battery and Wi-Fi meters stay as they are, whatever the selection. The tray context never gets
  providers;
- **theme fonts and icons** (owner answer 1): a theme pack's own fonts and icon families (`resources/catalog.mpr`)
  are ordinary selections in the core SDK (IDs `6 + theme*2 + slot`, `5 + theme*2 + slot`), so they reach UI 2
  through the same providers with no extra path. Apply theme defaults selects the theme's recommended font and
  icons, as today. A theme pack font is part of the device test (milestone 3, with a test pack built from an
  OFL font and removed afterwards);
- selection Monogram + Pixelarticons sets no providers at all (the 2.0.0 path, zero cost).

**3. Boot shows the selected font from the first frame (owner answer 4).** The Home first frame comes from the boot
cache, whose fingerprint already includes the theme, typeface and icon settings (`home-cache-policy.h`). The cache is
re-rendered with the selected face and icons when the style changes and on power-off and restart, as for any other
change, so the first frame is already in the right font. The live Home loads the face before its first live frame
(after the second refresh, the existing boot rule), so there is no switch from Monogram to the selected font. If the
cache is missing or stale (for example after a crash), the live Home renders directly with the selected face; that
boot costs the face load, which milestone 3 measures. Boot timing for the default selection does not change.

**4. No new Settings work.** The Typeface, Icons and Apply theme defaults rows already exist and save the right keys.
The dead static row in `settings-catalog.c:93` is removed.

## Order of work

| Milestone | What | Where |
|---|---|---|
| 1 | providers API, single text path, coverage blend, generations in hash and Clay, components sized from the measured line box, test face (proportional, taller line box) and test icon source in headless tests; goldens for the default path unchanged; docs (COMPONENTS, DESIGN §11/§12), CHANGELOG 2.1.0 | minpocketui |
| 2 | `mp_style_glyph` and face metrics in core, host adapter, icon id table, launcher wiring (tray excluded), `MP_EVENT_STYLE` in the host loop, Home boot cache re-rendered with the selected face, face loaded before the live Home's first frame; OS takes UI 2 2.1.0 as `2.1.0-r1` | minpocket |
| 3 | device: captures of each font and each family on Home, Settings, Apps, a dialog, tray, an app; live switch; theme pack font (if one is installed); speed test, scroll fps, RSS | MP1 |

Each milestone is built, device-tested and confirmed before the next, like phase 7.

## Owner answers (2026-12-09)

1. **Theme fonts.** "Themes should be able to bring their own font." Covered by the core SDK theme packs feeding the
   providers (design 2); tested on the device with a theme pack font.
2. **Line height.** "It should be recalculated for the font in use." Line boxes follow the face's metrics (design 1).
3. **Tray.** "Tray bar font and icon should stay the same no matter what font is used." The tray always uses the
   built-in font, icons and meters (design 2). Button badges elsewhere follow the icon family, as under UI 1.
4. **Boot.** "The boot to home cache first frame should be recached with the new font, as when powering off or
   restarting." The cached first frame and the live Home both use the selected face; no Monogram frame is shown
   (design 3).

### Milestone 1 as built (2026-12-09, library only; confirmed)

- `glyphs.h` (installed, in `ui.h`): `mp_ui_glyph`, `mp_ui_face_metrics`, `mp_ui_text_face` (metrics, glyph, kern)
  and `mp_ui_icon_source`; `mp_ui_set_text_face()` and `mp_ui_set_icon_source()` in symbol node `MINPOCKET_UI_2.1`;
  features 33 and 34. Version `2.1.0-pre.1`.
- One text path (`src/core/text.c`: `mp_ui__face_cell/line/width/draw`, `mp_ui__fill_coverage` in `canvas.c`):
  Clay measurement (fontId = face id, so no stale widths), lines limit, line height, descender clip, ellipsis (cut
  by measured width), markup line math, list title scroll, grid captions and `mp_ui__text_px`. The command hash
  carries a glyph serial, so a new face or source redraws everything once.
- The status bar declares its elements with a built-in-glyphs mark: Monogram and Pixelarticons whatever the face.
- `mp_ui_paint_text()` (Canvas painters, used by Input+) stays Monogram: its width function takes no engine.
- Tests 75/75: all goldens identical to 2.0.0; new `glyphs` test (fake proportional face with a 2x line box, fake
  icon source; widths, kerning, fallback, line box, line_rows, ellipsis, redraw, NULL = Monogram pixels, icon
  replace and keep, tray unchanged).
- Visual check with real TTFs through a scratch stb_truetype face (not part of the library): the app template in
  Inter and Roboto lays out, wraps and fits its dialog correctly.

### Milestone 2 as built (2026-12-09, OS; confirmed)

- Core SDK 1.19.0 (`minpocket-font.h`, node `MINPOCKET_1_15`): `mp_font_face_metrics_px`, `mp_font_glyph_px`,
  `mp_font_kern_px` hand out the selected face (built-in or theme pack) by capital height.
- Shared adapter (`native/sdk/ui2-style.h`): face from those calls, icons from the pack masks (32 or 48 px, resampled
  to the asked edge), UI icon id table; Monogram and Pixelarticons set no providers. App host 1.2.0 applies it at
  start, on `MP_EVENT_STYLE` and on focus; Home, Settings, overlays and charging sync it before each step; the tray
  never does.

### Milestone 3 as built (2026-12-09, MP1; confirmed)

- Seven combinations switched live from Settings (five built-in pairs, a theme font with its theme icons, a theme
  font with Pixelarticons): Settings, a dialog, Home, Apps and an app follow; the tray stays pixel style. Scroll 30 fps
  in Monogram and Inter; boot timing unchanged; the boot cache's first frame is in the selected face.
- Found and fixed: the confirm and edit dialogs were fixed at 280 px, so three body lines in a taller face ran into the
  buttons; they now grow by the face's extra line height (2.1.0-pre.2; Monogram unchanged).
