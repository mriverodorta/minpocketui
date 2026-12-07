/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-home-proto: the MinPocket default Home declared with the public UI 2 API, timed while a direction is held
 * (proposal 0006, milestone 1). Headless; synthetic pictures of the real sizes.
 *
 *   mp-ui-home-proto [--path 1|3] [--seconds S] [--quick] [--ppm FILE] [--instant] [--no-cache] [--settle N]
 *
 * --path 1: UI 2 draws everything but the video (background art, cards, text) into an opaque buffer.
 * --path 3: UI 2 draws only its layer (rail, text, captions, focus borders, legend) into a transparent buffer; the
 *           pictures are left to a GPU compositor and are not drawn here (their boxes stay empty).
 * The run holds Right (400 ms delay, 80 ms repeat; Left back at the end of the shelf) for S simulated seconds at
 * 30 frames per second and reports, per frame, the step (declare + layout + diff) and render cost, the damaged
 * area, the copy of the damage into a second buffer (a stand-in for presenting), and the frames over 33 ms.
 * --ppm writes the shown frame after N more untimed frames (--settle, default 20); --no-cache turns off the layer
 * cache on the rail, details, cards and consoles; --instant ends every transition at once (Artwork transitions:
 * Instant). --paced runs in real time (each frame waits for its 33 ms slot, so the CPU governor sees the real
 * duty cycle) and adds the process CPU time over the wall time. --art-settle changes the background only once the
 * shelf has rested for 220 ms (v1 changes it on every step). --upright renders into an unrotated 960x720 buffer
 * (for measuring what the MP1's 270 degree target costs); --ppm then writes nothing useful.
 *
 * The shelf scrolls as in v1: focus stays on the third card, the row slides 248 px per step with a 220 ms ease-out,
 * the focused card grows to 108 % with a 3 px border, captions fade on unfocused cards, and the background art
 * switches with the focused game. UI 2 has no horizontal scroll container yet (milestone 2 adds the Shelf), so the
 * prototype places the cards itself: a leading spacer, and for the card leaving on the left a cropped view of its
 * picture, which is what clipping at the content edge would draw. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <minpocket/ui/ui.h>

#include <math.h>
#include <sys/resource.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
  W = 960,
  H = 720,
  GAMES = 11,
  CONSOLES = 5,
  ARTS = 6, /* background pictures, cycled through the games */
  CARD_W = 224,
  CARD_H = 160,
  GAP = 24,
  STRIDE = CARD_W + GAP,
  FOCUS_PCT = 108,
  ANIM_US = 220000,
  FRAME_US = 33333,
  RAIL_W = 60,
  INSET = 40,
  SHELF_W = W - RAIL_W - INSET,
};

typedef struct proto {
  int path;
  bool instant;
  uint8_t cache; /* MP_UI_CACHE_AUTO, or NONE with --no-cache */
  bool art_settle; /* --art-settle: the background follows focus only after 220 ms without a step */
  int art_shown;   /* background shown */
  mp_ui_image art[ARTS], card[GAMES], console[CONSOLES], logo;
  mp_ui_image crop; /* cropped view of the card leaving on the left */
  char title[GAMES][64], meta[GAMES][48], about[GAMES][200];
  /* motion */
  int focus, previous;
  uint64_t moved_at;              /* time of the last focus change */
  double offset, from, to;        /* shelf scroll in pixels */
  uint64_t scroll_at;
} proto;

static uint64_t now_us(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

static double ease_out(double t) {
  if (t >= 1)
    return 1;
  double u = 1 - t;
  return 1 - u * u * u;
}

/* ---- synthetic pictures ---- */

static uint32_t mix(uint32_t a, uint32_t b, unsigned t /* 0..255 toward b */) {
  uint32_t out = 0xff000000u;
  for (int s = 0; s < 24; s += 8) {
    unsigned x = (a >> s) & 255, y = (b >> s) & 255;
    out |= ((x * (255 - t) + y * t + 127) / 255) << s;
  }
  return out;
}

/* A background as v1 stores it: opaque, the theme background already blended in over the left quarter and a thin
 * top and bottom band (the curved mask is baked into the picture). */
static void make_art(mp_ui_image *im, unsigned seed, uint32_t bg) {
  uint32_t *p = malloc((size_t)W * H * 4);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      unsigned r = 40 + (unsigned)x * 200 / W, g = 30 + (unsigned)y * 180 / H, hue = (seed * 41) & 255;
      unsigned b = (((x / 16) ^ (y / 16)) & 1) ? 180 : 90;
      uint32_t c = 0xff000000u | ((r + hue) / 2) << 16 | g << 8 | ((b + hue) / 2);
      unsigned t = 0;
      if (x < W / 4)
        t = 255 - (unsigned)(x * 255 / (W / 4));
      int band = H * 4 / 100;
      if (y < band)
        t = t > (unsigned)(255 - y * 255 / band) ? t : (unsigned)(255 - y * 255 / band);
      if (y >= H - band)
        t = t > (unsigned)((y - (H - band)) * 255 / band) ? t : (unsigned)((y - (H - band)) * 255 / band);
      p[y * W + x] = mix(c, bg, t);
    }
  *im = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = p, .width = W, .height = H, .generation = 1,
                      .opaque = 1};
}

static void make_card(mp_ui_image *im, unsigned seed, int w, int h) {
  uint32_t *p = malloc((size_t)w * h * 4);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      unsigned v = (unsigned)((x / 8 * 7 + y / 8 * 13 + seed * 29) % 64);
      p[y * w + x] = 0xff000000u | (v * 4) << 16 | ((seed * 37 + y) & 255) << 8 | ((seed * 91 + x) & 255);
    }
  *im = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = p, .width = w, .height = h, .generation = 1, .opaque = 1};
}

static void make_logo(mp_ui_image *im) {
  uint32_t *p = malloc(32 * 32 * 4);
  for (int i = 0; i < 32 * 32; ++i) {
    int x = i % 32, y = i / 32;
    p[i] = (x > 4 && x < 28 && y > 6 && y < 28) ? 0xff5fd7ffu : 0;
  }
  *im = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = p, .width = 32, .height = 32, .generation = 1};
}

/* ---- the scene ---- */

#define ST(...) (&(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__})

static double growth(const proto *m, int index, uint64_t now) {
  double t = m->instant ? 1 : (double)(now - m->moved_at) / ANIM_US;
  double e = ease_out(t < 0 ? 0 : t);
  if (index == m->focus)
    return e;
  if (index == m->previous)
    return 1 - e;
  return 0;
}

static void card(mp_ui *ui, proto *m, unsigned index, const mp_ui_image *picture, int visible_w, double grow,
                 bool caption) {
  int gw = CARD_W * (FOCUS_PCT - 100) / 100, gh = CARD_H * (FOCUS_PCT - 100) / 100;
  int w = visible_w + (int)lround(gw * grow), h = CARD_H + (int)lround(gh * grow);
  /* The slot keeps the row's spacing; the card grows around its centre over the neighbours' gaps. */
  MP_UI__BLOCK(ui, mp_ui_open(ui, "slot", index,
                              ST(.w = MP_UI_PX(visible_w), .h = MP_UI_PX(CARD_H), .align = MP_UI_ALIGN_CENTER,
                                 .justify = MP_UI_ALIGN_CENTER))) {
    MP_UI__BLOCK(ui, mp_ui_open_stack(ui, "card", index,
                                      ST(.w = MP_UI_PX(w), .h = MP_UI_PX(h), .cache = m->cache,
                                         .border = grow > 0.5 ? MP_UI_B_3 : 0,
                                         .border_color = grow > 0.5 ? MP_UI_C_FOCUS : 0))) {
      if (m->path == 1)
        mp_ui_image_element(ui, "picture", picture, MP_UI_FIT_STRETCH, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
      else
        mp_ui_spacer(ui, "picture"); /* the GPU draws the picture under this layer */
      if (caption) {
        MP_UI_COL(ui, "captionArea", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .justify = MP_UI_ALIGN_END) {
          MP_UI_BOX(ui, "caption", .w = MP_UI_GROW(1), .px = MP_UI_SP_2, .py = MP_UI_SP_1, .bg = MP_UI_C_GLASS,
                    .presence = MP_UI_PRESENCE_FADE) {
            mp_ui_text(ui, "name", m->title[index % GAMES],
                       ST(.type = MP_UI_T_XS, .lines = 2, .w = MP_UI_GROW(1), .fg = MP_UI_C_FG));
          }
        }
      }
    }
  }
}

static void shelf(mp_ui *ui, proto *m, uint64_t now) {
  int first = (int)floor(m->offset / STRIDE);
  if (first < 0)
    first = 0;
  MP_UI_ROW(ui, "games", .w = MP_UI_PX(SHELF_W), .h = MP_UI_PX(CARD_H * FOCUS_PCT / 100 + 4), .gap = 0, .clip = 1,
            .align = MP_UI_ALIGN_CENTER) {
    bool placed = false;
    for (int i = first; i < GAMES; ++i) {
      double x = i * STRIDE - m->offset;
      if (x >= SHELF_W)
        break;
      if (x + CARD_W <= 0)
        continue;
      if (x < 0) {
        int crop = (int)lround(-x);
        if (crop >= CARD_W)
          continue;
        m->crop = m->card[i];
        m->crop.pixels = m->card[i].pixels + crop;
        m->crop.width = CARD_W - crop;
        m->crop.stride = CARD_W;
        card(ui, m, (unsigned)i, &m->crop, CARD_W - crop, growth(m, i, now), i != m->focus);
      } else {
        int lead = placed ? GAP : (int)lround(x);
        if (lead > 0)
          MP_UI__BLOCK(ui, mp_ui_open(ui, "lead", (unsigned)i, ST(.w = MP_UI_PX(lead)))) {}
        card(ui, m, (unsigned)i, &m->card[i], CARD_W, growth(m, i, now), i != m->focus);
      }
      placed = true;
    }
  }
}

/* The declare callback gets the model and the frame time. */
typedef struct run {
  proto m;
  uint64_t now;
} run;

static void declare(mp_ui *ui, void *user) {
  run *r = user;
  proto *m = &r->m;
  uint64_t now = r->now;
  static const uint16_t icons[] = {MP_UI_ICON_INFO,  MP_UI_ICON_GRID,  MP_UI_ICON_BOOK_OPEN, MP_UI_ICON_CHECK,
                                   MP_UI_ICON_ALBUM, MP_UI_ICON_GLOBE, MP_UI_ICON_TOOLS,     MP_UI_ICON_SLIDERS};
  MP_UI_STACK(ui, "home", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = m->path == 1 ? MP_UI_C_BG : 0) {
    if (m->path == 1)
      mp_ui_image_element(ui, "art", &m->art[m->art_shown % ARTS], MP_UI_FIT_STRETCH,
                          ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    else
      mp_ui_spacer(ui, "art");
    MP_UI_ROW(ui, "body", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      MP_UI_COL(ui, "rail", .w = MP_UI_PX(RAIL_W), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER, .pt = MP_UI_SP_6,
                .gap = MP_UI_SP_4, .cache = m->cache) {
        mp_ui_image_element(ui, "logo", &m->logo, MP_UI_FIT_CONTAIN, NULL);
        mp_ui_spacer(ui, "push");
        for (unsigned i = 0; i < sizeof(icons) / sizeof(icons[0]); ++i)
          MP_UI__BLOCK(ui, mp_ui_open(ui, "nav", i, ST(.h = MP_UI_PX(32), .align = MP_UI_ALIGN_CENTER))) {
            mp_ui_icon(ui, "icon", icons[i], ST(.fg = MP_UI_C_ACCENT));
          }
        MP_UI_BOX(ui, "navEnd", .h = MP_UI_PX(8)) {}
      }
      MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_10, .gap = MP_UI_SP_0) {
        MP_UI_ROW(ui, "status", .w = MP_UI_GROW(1), .h = MP_UI_PX(48), .justify = MP_UI_ALIGN_END,
                  .align = MP_UI_ALIGN_CENTER, .pr = MP_UI_SP_2, .gap = MP_UI_SP_4) {
          mp_ui_text(ui, "battery", "100%", ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG));
          mp_ui_text(ui, "clock", "15:09", ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG));
        }
        MP_UI_COL(ui, "details", .w = MP_UI_PCT(90), .h = MP_UI_PX(352), .justify = MP_UI_ALIGN_END,
                  .gap = MP_UI_SP_1, .cache = m->cache) {
          mp_ui_text(ui, "title", m->title[m->focus], ST(.type = MP_UI_T_XL, .lines = 2, .w = MP_UI_GROW(1)));
          mp_ui_text(ui, "meta", m->meta[m->focus], ST(.type = MP_UI_T_XS, .lines = 1, .fg = MP_UI_C_ACCENT));
          mp_ui_text(ui, "about", m->about[m->focus],
                     ST(.type = MP_UI_T_XS, .lines = 4, .w = MP_UI_PCT(85), .fg = MP_UI_C_FG_MUTED));
          MP_UI_BOX(ui, "below", .h = MP_UI_PX(36)) {}
        }
        shelf(ui, m, now);
        MP_UI_BOX(ui, "heading", .pt = MP_UI_SP_6, .pb = MP_UI_SP_3) {
          mp_ui_text(ui, "label", "Recently added", ST(.type = MP_UI_T_SM));
        }
        MP_UI_ROW(ui, "consoles", .w = MP_UI_PX(SHELF_W), .h = MP_UI_GROW(1), .gap = MP_UI_SP_6, .clip = 1,
                  .cache = m->cache) {
          for (unsigned i = 0; i < CONSOLES; ++i)
            MP_UI__BLOCK(ui, mp_ui_open(ui, "console", i, ST(.w = MP_UI_PX(CARD_W), .h = MP_UI_PX(CARD_H)))) {
              if (m->path == 1)
                mp_ui_image_element(ui, "picture", &m->console[i], MP_UI_FIT_STRETCH,
                                    ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
            }
        }
      }
    }
    MP_UI_COL(ui, "legendArea", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_END,
              .justify = MP_UI_ALIGN_END, .p = MP_UI_SP_4) {
      MP_UI_ROW(ui, "legend", .gap = MP_UI_SP_2, .px = MP_UI_SP_2, .py = MP_UI_SP_1, .bg = MP_UI_C_GLASS) {
        mp_ui_text(ui, "button", "R2", ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED));
        mp_ui_icon(ui, "play", MP_UI_ICON_CHEVRON_RIGHT, ST(.fg = MP_UI_C_FG_MUTED));
      }
    }
  }
}

static void press(proto *m, int dir, uint64_t now) {
  int next = m->focus + dir;
  if (next < 0 || next >= GAMES)
    return;
  m->previous = m->focus;
  m->focus = next;
  m->moved_at = now;
  int start = m->focus > 2 ? m->focus - 2 : 0;
  m->from = m->offset;
  m->to = start * STRIDE;
  m->scroll_at = now;
}

static void advance(proto *m, uint64_t now) {
  if (!m->art_settle || now - m->moved_at >= ANIM_US)
    m->art_shown = m->focus;
  double t = m->instant ? 1 : (double)(now - m->scroll_at) / ANIM_US;
  m->offset = m->from + (m->to - m->from) * ease_out(t);
}

/* Copies the damage of the buffer just rendered into its scanout stand-in; returns the damaged area. */
static uint64_t present(const mp_ui_target *target, uint32_t *scan, const mp_ui_rect *rects, int n) {
  uint64_t px = 0;
  for (int i = 0; i < n; ++i) {
    mp_ui_rect br = mp_ui_target_rect(target, rects[i]);
    for (int y = br.y; y < br.y + br.h; ++y) {
      size_t at = (size_t)y * (size_t)target->width + (size_t)br.x;
      memcpy(scan + at, target->pixels + at, (size_t)br.w * 4);
    }
    px += (uint64_t)rects[i].w * (uint64_t)rects[i].h;
  }
  return px;
}

static double cpu_us(const struct rusage *ru) {
  return (double)(ru->ru_utime.tv_sec + ru->ru_stime.tv_sec) * 1e6 +
         (double)(ru->ru_utime.tv_usec + ru->ru_stime.tv_usec);
}

static int cmp_u64(const void *a, const void *b) {
  uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
  return x < y ? -1 : x > y;
}

static void report(const char *name, uint64_t *v, int n) {
  uint64_t sum = 0;
  for (int i = 0; i < n; ++i)
    sum += v[i];
  qsort(v, (size_t)n, sizeof(*v), cmp_u64);
  printf("  %-16s mean %7.0f  median %7llu  p95 %7llu  max %7llu\n", name, (double)sum / n,
         (unsigned long long)v[n / 2], (unsigned long long)v[(n * 95) / 100 < n ? (n * 95) / 100 : n - 1],
         (unsigned long long)v[n - 1]);
}

static void write_ppm(const char *path, const uint32_t *buf) {
  /* The buffer is stored as the MP1 panel takes it (270 degrees); write it upright. */
  FILE *f = fopen(path, "wb");
  if (!f)
    return;
  fprintf(f, "P6 %d %d 255\n", W, H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      uint32_t p = buf[(W - 1 - x) * H + y];
      unsigned char rgb[3] = {(unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
}

int main(int argc, char **argv) {
  static run r;
  proto *m = &r.m;
  double seconds = 10;
  const char *ppm = NULL;
  int settle = 20;
  bool paced = false, upright = false;
  m->path = 1;
  m->cache = MP_UI_CACHE_AUTO;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--path") && i + 1 < argc)
      m->path = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
      seconds = atof(argv[++i]);
    else if (!strcmp(argv[i], "--quick"))
      seconds = 1;
    else if (!strcmp(argv[i], "--ppm") && i + 1 < argc)
      ppm = argv[++i];
    else if (!strcmp(argv[i], "--instant"))
      m->instant = true;
    else if (!strcmp(argv[i], "--settle") && i + 1 < argc)
      settle = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--upright"))
      upright = true;
    else if (!strcmp(argv[i], "--art-settle"))
      m->art_settle = true;
    else if (!strcmp(argv[i], "--paced"))
      paced = true;
    else if (!strcmp(argv[i], "--no-cache"))
      m->cache = MP_UI_CACHE_NONE;
    else {
      fprintf(stderr,
              "usage: %s [--path 1|3] [--seconds S] [--quick] [--ppm FILE] [--instant] [--no-cache]\n"
              "       [--settle FRAMES] [--paced] [--art-settle] [--upright]\n",
              argv[0]);
      return 2;
    }
  }
  if ((m->path != 1 && m->path != 3) || seconds <= 0)
    return 2;

  uint32_t bg = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_BG);
  for (unsigned i = 0; i < ARTS; ++i)
    make_art(&m->art[i], i, bg);
  for (unsigned i = 0; i < GAMES; ++i) {
    make_card(&m->card[i], i, CARD_W, CARD_H);
    snprintf(m->title[i], sizeof(m->title[i]), i % 3 == 2 ? "Game %u: A Longer Name That Wraps Twice" : "Game %u",
             i + 1);
    snprintf(m->meta[i], sizeof(m->meta[i]), "%u / SYS / Genre", 1990 + i);
    snprintf(m->about[i], sizeof(m->about[i]),
             "Synthetic description %u of about four lines, long enough to wrap across the width of the details "
             "column and end with an ellipsis like the real ones do.",
             i + 1);
  }
  for (unsigned i = 0; i < CONSOLES; ++i)
    make_card(&m->console[i], 40 + i, CARD_W, CARD_H);
  make_logo(&m->logo);

  /* Two render buffers in cached memory, stored as the 720x960 panel takes them, each with its own scanout buffer
   * that receives its damage (a stand-in for the copy into the display's buffers); the display flips between them. */
  uint32_t *buf[2], *scan[2];
  for (int b = 0; b < 2; ++b) {
    buf[b] = calloc((size_t)W * H, 4);
    scan[b] = calloc((size_t)W * H, 4);
  }
  int frames = (int)(seconds * 1000000 / FRAME_US);
  uint64_t *step = calloc((size_t)frames, 8), *render = calloc((size_t)frames, 8), *copy = calloc((size_t)frames, 8),
           *total = calloc((size_t)frames, 8), *area = calloc((size_t)frames, 8), *layout = calloc((size_t)frames, 8);
  if (!buf[0] || !buf[1] || !scan[0] || !scan[1] || !step || !render || !copy || !total || !area || !layout)
    return 1;

  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  if (!ui)
    return 1;
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  mp_ui_target target = {.size = sizeof(mp_ui_target), .width = upright ? W : H, .height = upright ? H : W,
                         .orientation = upright ? MP_UI_ORIENT_0 : MP_UI_ORIENT_270,
                         .flags = m->path == 3 ? MP_UI_TARGET_TRANSPARENT : 0};
  printf("mp-ui-home-proto %s: path %d, %dx%d at 270 degrees, %.1f s held at 30 fps (%d frames)%s\n",
         mp_ui_version(), m->path, W, H, seconds, frames, m->instant ? ", instant transitions" : "");

  /* Settled first frame (the screen as it opens), then the hold. Simulated time; real cost. */
  uint64_t sim = 1000000;
  r.now = sim;
  uint64_t a = now_us();
  mp_ui_step(ui, declare, &r, sim);
  uint64_t b = now_us();
  target.pixels = buf[0];
  target.age = 0;
  int n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  uint64_t c = now_us();
  if (mp_ui_last_error(ui) || n < 1) {
    fprintf(stderr, "engine error %d\n", mp_ui_last_error(ui));
    return 1;
  }
  printf("first frame: step %llu us, render %llu us\n", (unsigned long long)(b - a), (unsigned long long)(c - b));
  memcpy(scan[0], buf[0], (size_t)W * H * 4);

  uint64_t hold = sim + FRAME_US, next_key = hold, wall0 = now_us();
  struct rusage ru0, ru1;
  getrusage(RUSAGE_SELF, &ru0);
  int dir = 1, over = 0, steps = 0, flip = 1;
  for (int f = 0; f < frames; ++f) {
    sim = hold + (uint64_t)f * FRAME_US;
    while (next_key <= sim) {
      if ((dir > 0 && m->focus == GAMES - 1) || (dir < 0 && m->focus == 0))
        dir = -dir;
      press(m, dir, next_key);
      steps++;
      next_key += next_key == hold ? 400000 : 80000;
    }
    advance(m, sim);
    r.now = sim;
    mp_ui_invalidate(ui);
    a = now_us();
    mp_ui_step(ui, declare, &r, sim);
    b = now_us();
    target.pixels = buf[flip];
    target.age = f == 0 ? 0 : 2;
    n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
    c = now_us();
    uint64_t px = present(&target, scan[flip], rects, n);
    uint64_t d = now_us();
    mp_ui_stats st = {.size = sizeof(st)};
    mp_ui_stats_get(ui, &st);
    step[f] = b - a;
    render[f] = c - b;
    copy[f] = d - c;
    total[f] = d - a;
    area[f] = px;
    layout[f] = st.layout_us;
    if (total[f] > FRAME_US)
      over++;
    flip ^= 1;
    if (paced) {
      uint64_t due = wall0 + (uint64_t)(f + 1) * FRAME_US, t = now_us();
      if (due > t) {
        struct timespec ts = {.tv_sec = (time_t)((due - t) / 1000000u), .tv_nsec = (long)((due - t) % 1000000u) * 1000};
        nanosleep(&ts, NULL);
      }
    }
  }
  if (mp_ui_last_error(ui)) {
    fprintf(stderr, "engine error %d\n", mp_ui_last_error(ui));
    return 1;
  }
  uint64_t cpu = 0;
  for (int f = 0; f < frames; ++f)
    cpu += total[f];
  getrusage(RUSAGE_SELF, &ru1);
  uint64_t wall = now_us() - wall0;
  double used = cpu_us(&ru1) - cpu_us(&ru0);
  printf("hold: %d steps, %d frames over 33 ms, CPU %.1f %% of one core at 30 fps", steps, over,
         100.0 * (double)cpu / ((double)frames * FRAME_US));
  if (paced)
    printf("; paced: wall %.2f s, process CPU %.1f %% of one core", (double)wall / 1e6, 100.0 * used / (double)wall);
  printf("\n");
  report("step (us)", step, frames);
  report("  layout (us)", layout, frames);
  report("render (us)", render, frames);
  report("copy (us)", copy, frames);
  report("total (us)", total, frames);
  report("damage (px)", area, frames);
  mp_ui_stats st = {.size = sizeof(st)};
  mp_ui_stats_get(ui, &st);
  printf("elements %u, commands %u, layers %u (%u KiB), layer hits %u, misses %u\n", st.elements, st.commands,
         st.layers, st.layer_bytes / 1024, st.layer_hits, st.layer_misses);
  if (ppm) {
    /* Let the motion and fades settle (untimed), then write what the display shows. */
    for (int f = 0; f < settle; ++f) {
      sim += FRAME_US;
      advance(m, sim);
      r.now = sim;
      mp_ui_invalidate(ui);
      mp_ui_step(ui, declare, &r, sim);
      target.pixels = buf[flip];
      n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
      present(&target, scan[flip], rects, n);
      flip ^= 1;
    }
    write_ppm(ppm, scan[flip ^ 1]); /* the buffer flipped to last */
  }
  mp_ui_destroy(ui);
  for (unsigned i = 0; i < ARTS; ++i)
    free((void *)m->art[i].pixels);
  for (unsigned i = 0; i < GAMES; ++i)
    free((void *)m->card[i].pixels);
  for (unsigned i = 0; i < CONSOLES; ++i)
    free((void *)m->console[i].pixels);
  free((void *)m->logo.pixels);
  for (int k = 0; k < 2; ++k) {
    free(buf[k]);
    free(scan[k]);
  }
  free(step);
  free(render);
  free(copy);
  free(total);
  free(area);
  free(layout);
  return 0;
}
