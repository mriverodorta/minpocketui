/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Levels (2.8.0, MP_UI_FEATURE_LEVELS): a host that composes images itself (pictures of each level, then the level's
 * UI, level over level) gets the same frame the software renderer draws: opaque and translucent images, images over
 * UI, fills under images handed to the host, a modal dialog with an image over the page, more split points than
 * MP_UI_MAX_LEVELS (images over text), and moving content, with
 * one persistent buffer per level repainted by damage only. Images placed on the CPU are never listed; a screen with
 * no UI under its images is one level; mp_ui_set_external_pictures() keeps its 2.0 meaning. */
#include <minpocket/ui/ui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

#define ST(...) (&(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__})

enum { W = 320, H = 240, TOL = 3 };

static uint32_t art_opaque[32 * 32], art_alpha[64 * 48], icon[8 * 8];

typedef struct model {
  bool background; /* a page background under everything */
  bool modal;
  int selected, shift, rows;
  uint8_t fade_alpha; /* style.opacity of the translucent picture's box */
} model;

static mp_ui_image img(const uint32_t *p, int w, int h, bool opaque) {
  return (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = p, .width = w, .height = h, .opaque = opaque};
}

static void declare(mp_ui *ui, void *user) {
  const model *m = user;
  mp_ui_image a = img(art_alpha, 64, 48, false), o = img(art_opaque, 32, 32, true), ic = img(icon, 8, 8, false);
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_2, .gap = MP_UI_SP_1,
            .bg = m->background ? MP_UI_C_BG : 0, .fg = MP_UI_C_FG, .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "head", .gap = MP_UI_SP_1) {
      mp_ui_open(ui, "shift", 0, ST(.w = MP_UI_PX(m->shift), .h = MP_UI_PX(1)));
      mp_ui_close(ui);
      MP_UI_BOX(ui, "glass", .opacity = m->fade_alpha) {
        mp_ui_image_element(ui, "art", &a, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(64), .h = MP_UI_PX(48)));
      }
      mp_ui_text(ui, "title", "Translucent art", NULL);
      mp_ui_image_element(ui, "icon", &ic, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(8), .h = MP_UI_PX(8)));
      mp_ui_set_placement(ui, MP_UI_PLACE_CPU);
    }
    for (int i = 0; i < m->rows; ++i) {
      bool on = i == m->selected;
      mp_ui_open(ui, "row", (unsigned)i,
                 ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_1, .p = MP_UI_SP_1, .bg = on ? MP_UI_C_ACCENT : MP_UI_C_SURFACE,
                    .fg = on ? MP_UI_C_BG : MP_UI_C_FG));
      mp_ui_image_element(ui, "thumb", &o, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(32), .h = MP_UI_PX(32)));
      mp_ui_text(ui, "label", i & 1 ? "Odd row" : "Even row", NULL);
      if (i >= 2) { /* a translucent picture over text: a level each, past the last one drawn by the CPU */
        mp_ui_open_stack(ui, "over", 0, NULL);
        mp_ui_text(ui, "under", "Under the badge", NULL);
        mp_ui_image_element(ui, "badge", &a, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(64), .h = MP_UI_PX(16)));
        mp_ui_close(ui);
      }
      mp_ui_close(ui);
    }
    if (m->modal) {
      MP_UI_COL(ui, "modal", .layer = MP_UI_LAYER_MODAL, .bg = MP_UI_C_SCRIM, .align = MP_UI_ALIGN_CENTER,
                .justify = MP_UI_ALIGN_CENTER) {
        MP_UI_COL(ui, "panel", .p = MP_UI_SP_2, .gap = MP_UI_SP_1, .bg = MP_UI_C_SURFACE) {
          mp_ui_text(ui, "q", "Dialog", NULL);
          mp_ui_image_element(ui, "cover", &o, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(32), .h = MP_UI_PX(32)));
        }
      }
    }
  }
}

static uint32_t over(uint32_t d, uint32_t s, uint32_t a) {
  uint32_t out = 0xff000000u;
  for (int sh = 0; sh < 24; sh += 8) {
    uint32_t sc = s >> sh & 255, dc = d >> sh & 255;
    out |= ((sc * a + dc * (255 - a) + 127) / 255) << sh;
  }
  return out;
}

/* The host's part: the theme's background, then for each level its pictures (1:1, stretched to a box of the image's
 * size) and its UI. */
static void compose(mp_ui *ui, uint32_t *const levels[], uint32_t *out) {
  uint32_t bg = mp_ui_role_color(ui, MP_UI_C_BG); /* what the software renderer fills the output with */
  for (int i = 0; i < W * H; ++i)
    out[i] = bg;
  mp_ui_placed_picture pics[64];
  for (int l = 0; l < mp_ui_levels(ui); ++l) {
    int n = mp_ui_level_pictures(ui, l, pics, 64);
    for (int k = 0; k < n && k < 64; ++k) {
      const mp_ui_placed_picture *p = &pics[k];
      for (int y = p->clip.y; y < p->clip.y + p->clip.h; ++y)
        for (int x = p->clip.x; x < p->clip.x + p->clip.w; ++x) {
          int sx = (x - p->box.x) * p->image.width / p->box.w, sy = (y - p->box.y) * p->image.height / p->box.h;
          uint32_t s = p->image.pixels[sy * (p->image.stride ? p->image.stride : p->image.width) + sx];
          uint32_t a = (p->image.opaque ? 255u : s >> 24) * p->alpha / 255u;
          out[y * W + x] = over(out[y * W + x], s, a);
        }
    }
    for (int i = 0; i < W * H; ++i)
      out[i] = over(out[i], levels[l][i], levels[l][i] >> 24);
  }
}

static int differs(const uint32_t *a, const uint32_t *b) {
  int bad = 0;
  for (int i = 0; i < W * H; ++i)
    for (int sh = 0; sh < 24; sh += 8) {
      int d = (int)(a[i] >> sh & 255) - (int)(b[i] >> sh & 255);
      if (d > TOL || d < -TOL) {
        if (!bad)
          fprintf(stderr, "first difference at %d,%d: %08x vs %08x\n", i % W, i / W, a[i], b[i]);
        bad++;
        break;
      }
    }
  return bad;
}

static bool listed_icon(mp_ui *ui) {
  mp_ui_placed_picture pics[64];
  for (int l = 0; l < mp_ui_levels(ui); ++l) {
    int n = mp_ui_level_pictures(ui, l, pics, 64);
    for (int k = 0; k < n && k < 64; ++k)
      if (pics[k].image.pixels == icon)
        return true;
  }
  return false;
}

static int listed_fills(mp_ui *ui) {
  mp_ui_placed_picture pics[64];
  int fills = 0;
  for (int l = 0; l < mp_ui_levels(ui); ++l) {
    int n = mp_ui_level_pictures(ui, l, pics, 64);
    for (int k = 0; k < n && k < 64; ++k)
      fills += pics[k].image.width == 1 && pics[k].image.height == 1 && !pics[k].handle;
  }
  return fills;
}

static int run_script(bool background) {
  mp_ui *cpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  mp_ui *gpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(cpu && gpu);
  mp_ui_set_external(gpu, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  uint32_t *ref = calloc(W * H, 4), *out = calloc(W * H, 4), *levels[MP_UI_MAX_LEVELS];
  unsigned age[MP_UI_MAX_LEVELS] = {0};
  CHECK(ref && out);
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    CHECK((levels[l] = calloc(W * H, 4)) != NULL);
  model mc = {.background = background, .rows = 2, .fade_alpha = 255}, mg = mc;
  int max_levels = 0, prev_levels = 0;
  uint64_t now = 1000000;
  for (int step = 0; step < 60; ++step) {
    model *ms[2] = {&mc, &mg};
    for (int i = 0; i < 2; ++i) {
      model *m = ms[i];
      bool change = true;
      if (step == 5)
        m->selected = 1;
      else if (step == 10)
        m->rows = 6;
      else if (step >= 15 && step < 25)
        m->shift = (step - 14) * 7; /* moving pictures */
      else if (step == 28)
        m->fade_alpha = 128;
      else if (step == 32)
        m->modal = true;
      else if (step == 40)
        m->selected = 4;
      else if (step == 45)
        m->modal = false;
      else if (step == 50)
        m->rows = 2;
      else
        change = false;
      if (change)
        mp_ui_invalidate(i ? gpu : cpu);
    }
    mp_ui_step(cpu, declare, &mc, now);
    mp_ui_step(gpu, declare, &mg, now);
    mp_ui_target t = {.size = sizeof(t), .pixels = ref, .width = W, .height = H};
    CHECK(mp_ui_render(cpu, &t, NULL, 0) >= 0);
    int n = mp_ui_levels(gpu);
    CHECK(n >= 1 && n <= MP_UI_MAX_LEVELS);
    for (int l = prev_levels; l < n; ++l)
      age[l] = 0; /* a level that appears gets a fresh buffer */
    for (int l = 0; l < n; ++l) {
      mp_ui_target lt = {.size = sizeof(lt), .pixels = levels[l], .width = W, .height = H, .age = age[l]};
      CHECK(mp_ui_render_level(gpu, l, &lt, NULL, 0) >= 0);
      age[l] = 1;
    }
    CHECK(mp_ui_render_level(gpu, n, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = out, .width = W,
                                                       .height = H}, NULL, 0) == -1);
    prev_levels = n;
    if (n > max_levels)
      max_levels = n;
    compose(gpu, levels, out);
    if (differs(ref, out)) {
      fprintf(stderr, "step %d, %d levels, background %d\n", step, n, background);
      return 1;
    }
    CHECK(!listed_icon(gpu));
    if (step == 12) /* row and page backgrounds under the thumbnails are handed to the host, not split into levels */
      CHECK(listed_fills(gpu) >= 2);
    now += 33333;
  }
  if (background)
    CHECK(max_levels == MP_UI_MAX_LEVELS); /* rows over the page: more split points than levels */
  else
    CHECK(max_levels >= 2); /* the modal's picture over the page */
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    free(levels[l]);
  free(ref), free(out);
  mp_ui_destroy(cpu), mp_ui_destroy(gpu);
  return 0;
}

/* Images on a page without UI under them: one level, every image listed, nothing cleared. */
static void declare_plain(mp_ui *ui, void *user) {
  (void)user;
  mp_ui_image o = img(art_opaque, 32, 32, true);
  MP_UI_ROW(ui, "root", .gap = MP_UI_SP_2) {
    for (int i = 0; i < 3; ++i) {
      mp_ui_open(ui, "cell", (unsigned)i, NULL);
      mp_ui_image_element(ui, "thumb", &o, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(32), .h = MP_UI_PX(32)));
      mp_ui_close(ui);
    }
  }
}

static int run_plain(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  mp_ui_set_external(ui, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  mp_ui_step(ui, declare_plain, NULL, 1000);
  CHECK(mp_ui_levels(ui) == 1);
  CHECK(mp_ui_level_pictures(ui, 0, NULL, 0) == 3);
  CHECK(mp_ui_pictures(ui, NULL, 0) == 3);
  CHECK(mp_ui_level_pictures(ui, 1, NULL, 0) == -1);
  /* 2.0 meaning: only pictures are external, plain images stay in the UI */
  mp_ui_set_external_pictures(ui, true);
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_plain, NULL, 2000);
  CHECK(mp_ui_levels(ui) == 1 && mp_ui_pictures(ui, NULL, 0) == 0);
  mp_ui_set_external(ui, 0);
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_plain, NULL, 3000);
  CHECK(mp_ui_pictures(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  return 0;
}

/* A system dialog over the screen below (the OS power dialog and task switcher): the Backdrop's sharp-to-blurred
 * crossfade composed by the host from its two copies equals the CPU's blended copy, and the copies keep their identity
 * (uploaded once) while the weight changes. */
static uint32_t screen[W * H];
static bool dialog_open;
static void declare_dialog(mp_ui *ui, void *user) {
  (void)user;
  mp_ui_image below = {.size = sizeof below, .pixels = screen, .width = W, .height = H, .generation = 1};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_image_element(ui, "below", &below, MP_UI_FIT_STRETCH, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    mp_ui_backdrop_props backdrop = {.size = sizeof backdrop, .source = &below};
    bool open = dialog_open;
    if (open)
      mp_ui_action_dialog(ui, "power", &open,
                          &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props), .title = "Power",
                                                       .message = "Choose", .accept = "Power off", .back = "Cancel",
                                                       .backdrop = &backdrop});
  }
}

static int run_backdrop(void) {
  mp_ui *cpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  mp_ui *gpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(cpu && gpu);
  mp_ui_set_external(gpu, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
      screen[y * W + x] = 0xff000000u | (uint32_t)((x * 7) ^ (y * 13)) << 16 | (uint32_t)(x * 3) << 8 | (uint32_t)(y * 5);
  uint32_t *ref = calloc(W * H, 4), *out = calloc(W * H, 4), *levels[MP_UI_MAX_LEVELS];
  CHECK(ref && out);
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    CHECK((levels[l] = calloc(W * H, 4)) != NULL);
  uint64_t now = 1000000;
  int both = 0;
  const uint32_t *sharp = NULL, *blurred = NULL;
  uint32_t generation = 0;
  for (int step = 0; step < 50; ++step, now += 16000) {
    if (step == 2 || step == 40) {
      dialog_open = step == 2;
      mp_ui_invalidate(cpu), mp_ui_invalidate(gpu);
    }
    mp_ui_step(cpu, declare_dialog, NULL, now);
    mp_ui_step(gpu, declare_dialog, NULL, now);
    CHECK(mp_ui_render(cpu, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = ref, .width = W, .height = H},
                       NULL, 0) >= 0);
    int n = mp_ui_levels(gpu);
    for (int l = 0; l < n; ++l)
      CHECK(mp_ui_render_level(gpu, l, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = levels[l], .width = W,
                                                        .height = H}, NULL, 0) >= 0);
    compose(gpu, levels, out);
    if (differs(ref, out)) {
      fprintf(stderr, "backdrop step %d, %d levels\n", step, n);
      return 1;
    }
    mp_ui_placed_picture pics[8];
    int count = mp_ui_pictures(gpu, pics, 8), whole = 0;
    for (int k = 0; k < count && k < 8; ++k)
      if (pics[k].image.width == W && pics[k].image.pixels != screen && pics[k].alpha < 255) {
        /* the blurred copy at the crossfade's weight, over the sharp one: both keep their pixels and generation */
        CHECK(!blurred || (pics[k].image.pixels == blurred && pics[k].image.generation == generation));
        blurred = pics[k].image.pixels, generation = pics[k].image.generation;
        CHECK(k > 0 && pics[k - 1].image.width == W && pics[k - 1].image.generation == generation);
        CHECK(!sharp || pics[k - 1].image.pixels == sharp);
        sharp = pics[k - 1].image.pixels;
        whole = 1;
      }
    both += whole;
  }
  CHECK(both >= 10); /* the crossfade ran as two composed copies for most of its 500 ms */
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    free(levels[l]);
  free(ref), free(out);
  mp_ui_destroy(cpu), mp_ui_destroy(gpu);
  return 0;
}

/* The host made both copies (the OS's GPU snapshot): the Backdrop lists its pictures by handle, the blurred one over
 * the sharp one with a rising opacity, then alone; without external pictures it declares nothing from them. */
static int hosted_dialog; /* 0 no dialog, 1 the dialog over the copies, 2 the engine with nothing open yet */
static void declare_hosted(mp_ui *ui, void *user) {
  (void)user;
  mp_ui_backdrop_props backdrop = {.size = sizeof(mp_ui_backdrop_props), .sharp = 7, .blurred = 8};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    if (!hosted_dialog)
      mp_ui_backdrop(ui, "backdrop", &backdrop);
    else if (hosted_dialog == 1) { /* as the OS power dialog declares it: the copies under the dialog, no scrim over them */
      bool open = true;
      mp_ui_action_dialog(ui, "power", &open,
                          &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props), .title = "Power",
                                                       .message = "Choose", .accept = "Power off", .back = "Cancel",
                                                       .backdrop = &backdrop});
    }
  }
}

static int run_hosted(void) {
  mp_ui *gpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  mp_ui *cpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(gpu && cpu);
  mp_ui_set_external(gpu, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  uint64_t now = 1000000;
  int last = -1, fading = 0;
  for (int step = 0; step < 45; ++step, now += 16000) {
    mp_ui_step(gpu, declare_hosted, NULL, now);
    mp_ui_step(cpu, declare_hosted, NULL, now);
    CHECK(mp_ui_pictures(cpu, NULL, 0) == 0);
    mp_ui_placed_picture pics[4];
    int n = mp_ui_pictures(gpu, pics, 4);
    CHECK(n >= 1 && n <= 2);
    const mp_ui_placed_picture *top = &pics[n - 1];
    CHECK(top->handle == (n == 2 || step > 0 ? 8u : 7u) && top->box.w == W && top->box.h == H && !top->image.pixels);
    if (n == 2) {
      CHECK(pics[0].handle == 7 && pics[0].alpha == 255 && (int)top->alpha >= last);
      last = top->alpha, fading++;
    } else if (step > 0)
      CHECK(top->alpha == 255);
  }
  CHECK(fading >= 20 && last > 200 && mp_ui_pictures(gpu, NULL, 0) == 1); /* about 500 ms, then the blurred copy */
  mp_ui_destroy(gpu), mp_ui_destroy(cpu);
  return 0;
}

/* The same copies inside a dialog: listed under it, and while the dialog fades in only its own box is painted (a
 * scrim over the whole screen would be repainted by the CPU every frame). */
static int run_hosted_dialog(void) {
  mp_ui *gpu = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(gpu);
  mp_ui_set_external(gpu, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  hosted_dialog = 2; /* as on the device, the engine runs before the dialog opens */
  mp_ui_step(gpu, declare_hosted, NULL, 984000);
  hosted_dialog = 1;
  mp_ui_invalidate(gpu); /* the host opens it */
  uint32_t *layer = calloc(960 * 720, 4);
  CHECK(layer);
  uint64_t now = 1000000;
  int most = 0, saw_blurred = 0;
  for (int step = 0; step < 40; ++step, now += 16000) {
    mp_ui_step(gpu, declare_hosted, NULL, now);
    mp_ui_placed_picture pics[4];
    int n = mp_ui_pictures(gpu, pics, 4);
    CHECK(n >= 1 && n <= 2 && mp_ui_levels(gpu) == 1);
    if (step == 0)
      CHECK(pics[0].handle == 7); /* opens on the sharp copy */
    saw_blurred |= pics[n - 1].handle == 8;
    mp_ui_stats before = {.size = sizeof before}, after = {.size = sizeof after};
    CHECK(!mp_ui_stats_get(gpu, &before));
    CHECK(mp_ui_render_level(gpu, 0, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = layer, .width = 960,
                                                      .height = 720, .age = step ? 1 : 0}, NULL, 0) >= 0);
    CHECK(!mp_ui_stats_get(gpu, &after));
    if (step > 0 && (int)after.painted_px > most)
      most = (int)after.painted_px;
  }
  CHECK(saw_blurred && most <= 100800); /* the panel (600 x 168) at most; the copies never damage the UI */
  free(layer);
  hosted_dialog = 0;
  mp_ui_destroy(gpu);
  return 0;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_LEVELS));
  CHECK(mp_ui_role_color(NULL, MP_UI_C_BG) == 0);
  for (int i = 0; i < 32 * 32; ++i)
    art_opaque[i] = 0xff000000u | (uint32_t)(i * 2654435761u >> 8 & 0xffffffu);
  for (int y = 0; y < 48; ++y)
    for (int x = 0; x < 64; ++x)
      art_alpha[y * 64 + x] = (uint32_t)(x * 4) << 24 | (uint32_t)(y * 5) << 16 | 0x40a0u;
  for (int i = 0; i < 64; ++i)
    icon[i] = (i % 3) ? 0xffffffffu : 0;
  if (run_script(true) || run_script(false) || run_plain() || run_backdrop() || run_hosted() || run_hosted_dialog())
    return 1;
  printf("levels ok\n");
  return 0;
}
