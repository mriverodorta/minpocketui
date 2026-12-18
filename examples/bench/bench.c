/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-bench: headless timing of the engine on a settings-like screen, using
 * only the public API.
 *
 *   mp-ui-bench [--quick] [--frames N] [--idle SECONDS] [--width W --height H] [--orientation 0|90|180|270]
 *
 * Reports, in microseconds: create, first step and full render; then for N
 * frames each of "value change" (one row's text), "focus move" (two rows'
 * colours) and "same tree" (invalidate without a change): step and render
 * cost and the damaged area. Then (2.7.0) "media move": the search screen's media list with art in five visible rows,
 * stepped at 60 fps through grow+scroll moves (Down), each frame's step plus render; and (2.8.0) the same with the art
 * composed by the host (MP_UI_EXTERNAL_* with levels: the CPU paints only the UI of each level). Last, the idle loop a host would run
 * (mp_ui_step(), then block until input when it returns MP_UI_IDLE) for the
 * given seconds, counting loop wakeups, context switches and CPU time.
 * --orientation renders into a buffer rotated by that many degrees, as for a
 * panel mounted sideways (the MP1 uses 270). */
#define _DEFAULT_SOURCE /* ru_nvcsw on glibc and musl */
#define _DARWIN_C_SOURCE /* and on macOS */
#include <minpocket/ui/ui.h>

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

enum { ROWS = 8, RAIL = 6 };

typedef struct model {
  int value[ROWS];
  int focus;
} model;

static const char *const labels[ROWS] = {"Brightness", "Volume",     "Sleep after", "Fast forward",
                                         "Shader",     "Frame rate", "Language",    "Clock"};
static const char *const sections[RAIL] = {"Display", "Power", "Network", "Controls", "Sound", "System"};

static void declare(mp_ui *ui, void *user) {
  const model *m = user;
  char text[32];
  MP_UI_ROW(ui, "page", .bg = MP_UI_C_BG) {
    MP_UI_COL(ui, "rail", .w = MP_UI_FIXED(MP_UI_SZ_RAIL_EXPANDED), .h = MP_UI_GROW(1), .p = MP_UI_SP_4,
              .gap = MP_UI_SP_2, .bg = MP_UI_C_SURFACE) {
      for (unsigned i = 0; i < RAIL; ++i) {
        MP_UI__BLOCK(ui, mp_ui_open(ui, "section", i,
                                    &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .px = MP_UI_SP_3,
                                                   .py = MP_UI_SP_2, .bg = i == 0 ? MP_UI_C_SELECTION : 0})) {
          mp_ui_text(ui, "label", sections[i], &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM});
        }
      }
    }
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_8, .gap = MP_UI_SP_2) {
      mp_ui_text(ui, "title", "Display", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XL});
      for (unsigned i = 0; i < ROWS; ++i) {
        bool focused = (int)i == m->focus;
        MP_UI__BLOCK(ui, mp_ui_open(ui, "row", i,
                                    &(mp_ui_style){.size = sizeof(mp_ui_style), .dir = MP_UI_DIR_ROW,
                                                   .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SM),
                                                   .px = MP_UI_SP_4, .align = MP_UI_ALIGN_CENTER,
                                                   .bg = focused ? MP_UI_C_FOCUS_BG : MP_UI_C_SURFACE,
                                                   .fg = focused ? MP_UI_C_FOCUS_FG : 0})) {
          mp_ui_text(ui, "label", labels[i], &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM});
          mp_ui_spacer(ui, "fill");
          snprintf(text, sizeof(text), "%d%%", m->value[i]);
          mp_ui_text(ui, "value", text, &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM});
        }
      }
    }
  }
}

/* 2.7.0: the media list case, five rows in view with art (thumbnail and backdrop) as on MinPocket's game search. */
enum { ART_W = 176, BACK_W = 640, BACK_H = 360, MEDIA_ROWS = 400 };
static uint32_t thumb_px[ART_W * ART_W], back_px[BACK_W * BACK_H];
static mp_ui_image thumb, back;
static unsigned media_focus;

static void media_row(mp_ui *ui, unsigned index, mp_ui_media_row *row, void *user) {
  (void)ui, (void)user;
  static const mp_ui_media_tag tag = {MP_UI_ICON_SD_CARD, 0, "SD card"};
  row->title = index % 3 ? "Moon Garden: Second Bloom" : "A title long enough to wrap onto a second line and be cut short";
  row->detail = "2003 / GBA / RPG";
  row->tags = &tag;
  row->tag_count = 1;
  row->thumb = &thumb;
  row->backdrop = &back;
}

static void media_declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    /* mpui-lint: allow MPUI003 -- benchmark tiles of a fixed size, so frame times compare across runs */
    MP_UI_COL(ui, "top", .w = MP_UI_GROW(1), .h = MP_UI_PX(126)) {}
    mp_ui_media_list(ui, "results", MEDIA_ROWS, &media_focus, media_row, NULL, NULL);
    /* mpui-lint: allow MPUI003 -- benchmark tiles of a fixed size, so frame times compare across runs */
    MP_UI_COL(ui, "bottom", .w = MP_UI_GROW(1), .h = MP_UI_PX(48)) {}
  }
}

static uint64_t now_us(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

static int cmp_u64(const void *a, const void *b) {
  uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
  return x < y ? -1 : x > y;
}

static void report(const char *name, uint64_t *v, int n) {
  qsort(v, (size_t)n, sizeof(*v), cmp_u64);
  printf("%-22s median %6llu  p95 %6llu  max %6llu\n", name, (unsigned long long)v[n / 2],
         (unsigned long long)v[(n * 95) / 100 < n ? (n * 95) / 100 : n - 1], (unsigned long long)v[n - 1]);
}

static volatile sig_atomic_t alarm_fired;
static void on_alarm(int sig) {
  (void)sig;
  alarm_fired = 1;
}

int main(int argc, char **argv) {
  int frames = 300, idle_s = 30, width = 960, height = 720, degrees = 0;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--quick")) {
      frames = 20;
      idle_s = 1;
    } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
      frames = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "--idle") && i + 1 < argc) {
      idle_s = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "--width") && i + 1 < argc) {
      width = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "--height") && i + 1 < argc) {
      height = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "--orientation") && i + 1 < argc) {
      degrees = atoi(argv[++i]);
    } else {
      fprintf(stderr, "usage: %s [--quick] [--frames N] [--idle SECONDS] [--width W --height H] "
                      "[--orientation 0|90|180|270]\n",
              argv[0]);
      return 2;
    }
  }
  if (frames < 1 || idle_s < 0 || width < 1 || height < 1 || degrees % 90 || degrees < 0 || degrees > 270)
    return 2;
  uint32_t orientation = (uint32_t)(degrees / 90);
  bool turned = orientation == MP_UI_ORIENT_90 || orientation == MP_UI_ORIENT_270;

  uint32_t *pixels = calloc((size_t)width * (size_t)height, sizeof(uint32_t));
  uint64_t *step_us = calloc((size_t)frames, sizeof(uint64_t));
  uint64_t *render_us = calloc((size_t)frames, sizeof(uint64_t));
  uint64_t *area = calloc((size_t)frames, sizeof(uint64_t));
  if (!pixels || !step_us || !render_us || !area)
    return 1;
  model m = {.value = {50, 5, 10, 200, 0, 60, 1, 24}, .focus = 0};
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = pixels, .width = turned ? height : width,
                         .height = turned ? width : height, .age = 0, .orientation = orientation};

  printf("mp-ui-bench %s, %dx%d, orientation %d, %d frames per case\n", mp_ui_version(), width, height, degrees,
         frames);
  uint64_t t0 = now_us();
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = width, .height = height});
  uint64_t t1 = now_us();
  if (!ui)
    return 1;
  mp_ui_step(ui, declare, &m, t1);
  uint64_t t2 = now_us();
  int n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  uint64_t t3 = now_us();
  if (mp_ui_last_error(ui) != 0 || n < 1) {
    fprintf(stderr, "engine error %d\n", mp_ui_last_error(ui));
    return 1;
  }
  printf("create %llu us, first step %llu us, first full render %llu us\n", (unsigned long long)(t1 - t0),
         (unsigned long long)(t2 - t1), (unsigned long long)(t3 - t2));
  target.age = 0; /* unknown buffer: full repaint of the retained list, no layout */
  uint64_t t4 = now_us();
  mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  uint64_t t5 = now_us();
  printf("steady full repaint %llu us\n", (unsigned long long)(t5 - t4));

  static const char *const cases[] = {"value change", "focus move", "same tree"};
  for (int c = 0; c < 3; ++c) {
    target.age = 1; /* single buffer: the host presents what was just painted */
    for (int f = 0; f < frames; ++f) {
      if (c == 0)
        m.value[f % ROWS] = (m.value[f % ROWS] + 1) % 100;
      else if (c == 1)
        m.focus = (m.focus + 1) % ROWS;
      mp_ui_invalidate(ui);
      uint64_t a = now_us();
      mp_ui_step(ui, declare, &m, a);
      uint64_t b = now_us();
      n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
      uint64_t d = now_us();
      step_us[f] = b - a;
      render_us[f] = d - b;
      area[f] = 0;
      for (int r = 0; r < n; ++r)
        area[f] += (uint64_t)rects[r].w * (uint64_t)rects[r].h;
    }
    char name[48];
    printf("%s:\n", cases[c]);
    snprintf(name, sizeof(name), "  step (us)");
    report(name, step_us, frames);
    snprintf(name, sizeof(name), "  render (us)");
    report(name, render_us, frames);
    snprintf(name, sizeof(name), "  damage (px)");
    report(name, area, frames);
  }

  /* Media move: Down every 200 ms, frames every 16.7 ms of the UI's clock. */
  for (int i = 0; i < ART_W * ART_W; ++i)
    thumb_px[i] = 0xff000000u | (((i % ART_W) / 22 + (i / ART_W) / 22) % 2 ? 0x3c8c50u : 0x1e4628u);
  for (int i = 0; i < BACK_W * BACK_H; ++i)
    back_px[i] = 0xff000000u | (uint32_t)((i % BACK_W) * 255 / BACK_W) << 16 | (uint32_t)((i / BACK_W) * 255 / BACK_H) << 8 | 0x60u;
  thumb = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = thumb_px, .width = ART_W, .height = ART_W,
                        .generation = 1, .opaque = 1};
  back = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = back_px, .width = BACK_W, .height = BACK_H,
                       .generation = 1, .opaque = 1};
  uint32_t *level_px[MP_UI_MAX_LEVELS] = {NULL};
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    if (!(level_px[l] = calloc((size_t)width * (size_t)height, sizeof(uint32_t))))
      return 1;
  for (int composed = 0; composed < 2; ++composed) {
  media_focus = 0;
  mp_ui *media = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = width, .height = height});
  if (!media)
    return 1;
  if (composed)
    mp_ui_set_external(media, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  int levels_seen = 0;
  unsigned level_age[MP_UI_MAX_LEVELS] = {0};
  uint64_t clock_us = 1000000;
  for (int k = 0; k < 4; ++k) { /* lay out, measure, settle */
    mp_ui_step(media, media_declare, NULL, clock_us += 33333);
    mp_ui_render(media, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  }
  mp_ui_focus(media, mp_ui_id_of(media, "results", 0));
  for (int f = 0; f < frames; ++f) {
    if (f % 12 == 0) {
      mp_ui_input(media, MP_UI_ACT_DOWN, true, clock_us);
      mp_ui_input(media, MP_UI_ACT_DOWN, false, clock_us + 1);
    }
    clock_us += 16667;
    uint64_t a = now_us();
    mp_ui_step(media, media_declare, NULL, clock_us);
    if (!composed) {
      n = mp_ui_render(media, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
    } else {
      int levels = mp_ui_levels(media);
      if (levels > levels_seen)
        levels_seen = levels;
      n = 0;
      for (int l = 0; l < levels; ++l) {
        mp_ui_target lt = target;
        lt.pixels = level_px[l];
        lt.age = level_age[l];
        int got = mp_ui_render_level(media, l, &lt, rects, MP_UI_MAX_DAMAGE_RECTS);
        level_age[l] = 1;
        if (got > n)
          n = got;
      }
    }
    uint64_t b = now_us();
    step_us[f] = b - a;
    area[f] = 0;
    for (int r = 0; r < n; ++r)
      area[f] += (uint64_t)rects[r].w * (uint64_t)rects[r].h;
  }
  if (composed)
    printf("media move, art composed by the host (%d levels at most):\n", levels_seen);
  else
    printf("media move (5 rows with art, grow + scroll):\n");
  report("  step+render (us)", step_us, frames);
  report("  damage (px)", area, frames);
  mp_ui_destroy(media);
  }
  for (int l = 0; l < MP_UI_MAX_LEVELS; ++l)
    free(level_px[l]);

  /* Idle: the host loop with no input arriving. SIGALRM stands in for the
   * first input event after idle_s seconds. */
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_alarm;
  sigaction(SIGALRM, &sa, NULL);
  struct rusage before, after;
  getrusage(RUSAGE_SELF, &before);
  uint64_t start = now_us();
  long wakeups = 0, steps_idle = 0;
  if (idle_s > 0)
    alarm((unsigned)idle_s);
  while (idle_s > 0 && !alarm_fired) {
    int64_t due = mp_ui_step(ui, declare, &m, now_us());
    if (due == MP_UI_IDLE)
      steps_idle++;
    int timeout = due == MP_UI_IDLE ? -1 : (int)((due + 999) / 1000);
    int r = poll(NULL, 0, timeout); /* a host polls its input fds here */
    if (r < 0 && errno != EINTR)
      break;
    wakeups++;
  }
  uint64_t elapsed = now_us() - start;
  getrusage(RUSAGE_SELF, &after);
  long cpu_us = (long)((after.ru_utime.tv_sec - before.ru_utime.tv_sec) * 1000000L +
                       (after.ru_utime.tv_usec - before.ru_utime.tv_usec) +
                       (after.ru_stime.tv_sec - before.ru_stime.tv_sec) * 1000000L +
                       (after.ru_stime.tv_usec - before.ru_stime.tv_usec));
  printf("idle %.1f s: loop wakeups %ld (idle steps %ld), voluntary switches %ld, involuntary %ld, cpu %ld us\n",
         (double)elapsed / 1e6, wakeups, steps_idle, after.ru_nvcsw - before.ru_nvcsw,
         after.ru_nivcsw - before.ru_nivcsw, cpu_us);
  mp_ui_destroy(ui);
  free(pixels);
  free(step_us);
  free(render_us);
  free(area);
  return 0;
}
