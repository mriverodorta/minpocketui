# Proposal 0001: public API for 2.0.0-pre.2 (foundations)

Status: **accepted** (2026-12-04), implemented in 2.0.0-pre.2. Scope: roadmap phase 1 in `docs/DESIGN.md` §12.
Breaking changes stay allowed until 2.0.0, but this is the shape every later component builds on, so it was reviewed
first. The headers in `include/minpocket/ui/` are the reference; the implementation differs from this draft in:

- `mp_ui_config` has `max_elements` and `text_bytes` instead of `arena_bytes` (still no per-frame allocation);
- the image primitive is `mp_ui_image_element()`, because `mp_ui_image` names the image struct;
- `mp_ui_style` has `clip` but not yet `wrap`, `opacity`, `elevation` or `layer`, which arrive with the features that
  use them (appended fields);
- additions: `mp_ui_spacer()`, `mp_ui_id_of()`, `mp_ui_element_box()`, `mp_ui_last_error()`, `mp_ui_resize()`,
  `mp_ui_output_size()`, the theme lookups for sizes, type scales and durations, and the perf HUD
  (`mp_ui_stats_get()`, `mp_ui_set_perf_hud()`) from the roadmap's phase 1 list.

## Principles

- One opaque engine object, `mp_ui`. Screens declare a tree each time they are invalidated; the engine keeps IDs,
  state, layout, the render list and damage.
- Styles use **tokens only** (enums), never raw pixels. Raw pixels exist only in tokens and, later, in `Canvas`.
- Every public struct is a configuration struct: zero means "default / inherit", fields are only appended.
- Every config struct starts with `uint32_t size`, set by the `MP_UI_*_CONFIG(...)` / designated-initializer macros, so
  a newer app works with an older library and the other way round. (Alternative: fixed reserved padding. `size` is
  recommended: it is what Vulkan and Win32 do and costs nothing.)
- No Clay type or name anywhere in the public headers.
- Each new capability gets an `mp_ui_has()` feature ID.

## Headers

```
<minpocket/ui/ui.h>        umbrella
<minpocket/ui/tokens.h>    token enums, theme object
<minpocket/ui/style.h>     mp_ui_style, lengths, recipes
<minpocket/ui/engine.h>    mp_ui, frames, ids, declaration, primitives
<minpocket/ui/render.h>    output: render to pixels, damage rects
<minpocket/ui/run.h>       frame scheduler / host loop integration
```

## Tokens and theme (`tokens.h`)

```c
typedef enum mp_ui_color { MP_UI_C_NONE = 0, MP_UI_C_BG, MP_UI_C_SURFACE, MP_UI_C_SURFACE_2, MP_UI_C_OVERLAY,
  MP_UI_C_BORDER, MP_UI_C_BORDER_STRONG, MP_UI_C_FG, MP_UI_C_FG_MUTED, MP_UI_C_FG_SUBTLE, MP_UI_C_ACCENT,
  MP_UI_C_ACCENT_FG, MP_UI_C_FOCUS, MP_UI_C_FOCUS_BG, MP_UI_C_FOCUS_FG, MP_UI_C_SELECTION, MP_UI_C_INFO,
  MP_UI_C_DANGER, MP_UI_C_WARNING, MP_UI_C_SUCCESS } mp_ui_color;
typedef enum mp_ui_space { MP_UI_SP_UNSET = 0, MP_UI_SP_0, MP_UI_SP_1, MP_UI_SP_1_5, MP_UI_SP_2, MP_UI_SP_2_5,
  MP_UI_SP_3, MP_UI_SP_4, MP_UI_SP_5, MP_UI_SP_6, MP_UI_SP_8, MP_UI_SP_10, MP_UI_SP_12, MP_UI_SP_16 } mp_ui_space;
typedef enum mp_ui_type { MP_UI_T_UNSET = 0, MP_UI_T_XS, MP_UI_T_SM, MP_UI_T_MD, MP_UI_T_LG, MP_UI_T_XL,
  MP_UI_T_2XL } mp_ui_type;
/* likewise mp_ui_radius (MP_UI_R_*), mp_ui_border (MP_UI_B_*), mp_ui_size (MP_UI_SZ_*), mp_ui_duration,
   mp_ui_spring */

typedef struct mp_ui_theme mp_ui_theme;                       /* opaque, immutable */
const mp_ui_theme *mp_ui_theme_default(void);                 /* built in, no I/O */
mp_ui_theme *mp_ui_theme_load(const char *path, int *error);  /* compiled token blob (.mpt) */
void mp_ui_theme_free(mp_ui_theme *theme);
uint32_t mp_ui_theme_color(const mp_ui_theme *t, mp_ui_color role);   /* 0xAARRGGBB */
int mp_ui_theme_space(const mp_ui_theme *t, mp_ui_space step);        /* px at scale 1 */
```

Zero (`UNSET`) in every enum means "inherit or default", which is what makes zero-initialised styles valid.

## Style and recipes (`style.h`)

```c
typedef struct mp_ui_len { uint8_t kind; uint8_t token; uint16_t value; } mp_ui_len;
#define MP_UI_FIT        ((mp_ui_len){0})
#define MP_UI_GROW(n)    ((mp_ui_len){MP_UI_LEN_GROW, 0, (n)})
#define MP_UI_FIXED(sz)  ((mp_ui_len){MP_UI_LEN_FIXED, (sz), 0})     /* size token */
#define MP_UI_PCT(p)     ((mp_ui_len){MP_UI_LEN_PCT, 0, (p)})

typedef struct mp_ui_style {
  uint32_t size;
  uint8_t dir, align, justify, wrap;                 /* layout */
  mp_ui_space gap, p, px, py, pt, pr, pb, pl;        /* spacing */
  mp_ui_len w, h, min_w, min_h, max_w, max_h;        /* size */
  mp_ui_color bg, fg, border_color;                  /* look */
  uint8_t border, radius, opacity, elevation;
  mp_ui_type type; uint8_t lines, overflow, text_align;  /* text */
  uint8_t clip, layer;                               /* scroll/layer flags */
} mp_ui_style;

typedef struct mp_ui_recipe {
  uint32_t size;
  mp_ui_style base;
  const mp_ui_style *variants; uint8_t variant_count;
  const mp_ui_style *sizes;    uint8_t size_count;
  mp_ui_style focused, pressed, disabled, selected;  /* paint-only overlays */
} mp_ui_recipe;

void mp_ui_recipe_resolve(const mp_ui_recipe *r, unsigned variant, unsigned size_index, unsigned state_flags,
                          mp_ui_style *out);
```

## Engine and declaration (`engine.h`)

```c
typedef struct mp_ui mp_ui;
typedef uint32_t mp_ui_id;

typedef struct mp_ui_config {
  uint32_t size;
  int width, height;           /* logical px */
  int scale;                   /* integer UI scale, 0 = 1 */
  const mp_ui_theme *theme;    /* NULL = default */
  size_t arena_bytes;          /* 0 = default; no per-frame malloc after create */
} mp_ui_config;

mp_ui *mp_ui_create(const mp_ui_config *config);
void mp_ui_destroy(mp_ui *ui);
void mp_ui_invalidate(mp_ui *ui);          /* model changed: declare again next frame */

/* Declaration, called from the screen's declare callback. IDs hash (parent id, key). */
void mp_ui_open(mp_ui *ui, const char *key, unsigned index, const mp_ui_style *style);
void mp_ui_close(mp_ui *ui);
void mp_ui_text(mp_ui *ui, const char *key, const char *utf8, const mp_ui_style *style);
void mp_ui_image(mp_ui *ui, const char *key, const mp_ui_image *image, uint8_t fit, const mp_ui_style *style);
mp_ui_id mp_ui_last_id(const mp_ui *ui);

/* Sugar: block macros over open/close (Clay-style, no Clay inside). */
#define MP_UI_BOX(ui, key, ...)   /* for (open; once; close) */
#define MP_UI_ROW(ui, key, ...)   /* .dir = MP_UI_DIR_ROW */
#define MP_UI_COL(ui, key, ...)
#define MP_UI_STACK(ui, key, ...)
```

Example:

```c
static void declare(mp_ui *ui, void *model) {
  MP_UI_COL(ui, "page", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_8, .gap = MP_UI_SP_3,
            .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "title", "Display", &(mp_ui_style){ .type = MP_UI_T_XL, .fg = MP_UI_C_FG });
    MP_UI_ROW(ui, "row", .h = MP_UI_FIXED(MP_UI_SZ_ROW_SM), .px = MP_UI_SP_4, .bg = MP_UI_C_SURFACE) {
      mp_ui_text(ui, "label", "Brightness", &(mp_ui_style){ .type = MP_UI_T_MD });
    }
  }
}
```

## Output (`render.h`)

```c
typedef struct mp_ui_rect { int x, y, w, h; } mp_ui_rect;
typedef struct mp_ui_target { uint32_t size; uint32_t *pixels; int width, height, stride; unsigned age; }
    mp_ui_target;   /* ARGB8888; age = frames since this buffer was last presented, 0 = unknown */

/* Paints the damage for this target into its pixels; returns the number of rects written to out (<= 16). */
int mp_ui_render(mp_ui *ui, mp_ui_target *target, mp_ui_rect *out, int max_rects);
```

Backends (SDL, headless, later device/RGA) stay internal in pre.2; the public `mp_ui_render` is enough for the headless
goldens and for hosts that own their own buffers.

## Scheduler (`run.h`)

```c
typedef void (*mp_ui_declare_fn)(mp_ui *ui, void *user);
/* One step for hosts with their own loop: declares if invalidated, lays out, diffs. Returns the time in µs until
   the next frame is due, or MP_UI_IDLE when nothing animates (the host may block indefinitely). */
int64_t mp_ui_step(mp_ui *ui, mp_ui_declare_fn declare, void *user, uint64_t now_us);
```

`mp_ui_run()` (library-owned loop with input) arrives with the desktop/device backends, after the input/focus work.

## Not in pre.2

Components (L5), focus and actions, motion, layers/RGA, markup and the theme compiler for `.mpt` blobs (pre.2 loads
only the built-in default theme; `mp_ui_theme_load` returns an error until the compiler lands).

## Questions for review (answered: yes to all four)

1. Block macros over `mp_ui_open/close` as the main authoring style (as above)?
2. `uint32_t size` first in every config struct for forward/backward compatibility?
3. Keys as strings + index (hashed with the parent) rather than caller-computed IDs?
4. Host integration through `mp_ui_step()` + `mp_ui_render()` first, `mp_ui_run()` later?
