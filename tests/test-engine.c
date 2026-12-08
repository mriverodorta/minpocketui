/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Engine behaviour through the public API only: theme lookups, recipes,
 * layout boxes, IDs, errors, damage and buffer age. */
#include <minpocket/ui/ui.h>

#include <errno.h>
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

#define RECT_EQ(r, X, Y, W, H) ((r).x == (X) && (r).y == (Y) && (r).w == (W) && (r).h == (H))

typedef struct model {
  const char *label;
  int mode;
  mp_ui_id root, row, label_id, spacer, value, half, dot, child_of_row_probe;
} model;

static void declare_layout(mp_ui *ui, void *user) {
  const model *m = user;
  if (m->mode == 1) { /* unbalanced: missing close */
    mp_ui_open(ui, "root", 0, NULL);
    return;
  }
  if (m->mode == 2) { /* duplicate sibling key */
    MP_UI_COL(ui, "root", .bg = MP_UI_C_BG) {
      mp_ui_text(ui, "same", "a", NULL);
      mp_ui_text(ui, "same", "b", NULL);
    }
    return;
  }
  /* 200x100 output: page padding 8 (SP_2), row with gap 4 (SP_1). */
  model *mm = user;
  MP_UI_COL(ui, "root", .p = MP_UI_SP_2, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG) {
    mm->root = mp_ui_last_id(ui);
    MP_UI_ROW(ui, "row", .w = MP_UI_GROW(1), .gap = MP_UI_SP_1, .bg = MP_UI_C_SURFACE) {
      mm->row = mp_ui_last_id(ui);
      mm->child_of_row_probe = mp_ui_id_of(ui, "label", 0);
      mp_ui_text(ui, "label", m->label, &(mp_ui_style){.type = MP_UI_T_XS});
      mm->label_id = mp_ui_last_id(ui);
      mp_ui_spacer(ui, "spacer");
      mm->spacer = mp_ui_last_id(ui);
      mp_ui_text(ui, "value", "42", &(mp_ui_style){.type = MP_UI_T_XS});
      mm->value = mp_ui_last_id(ui);
    }
    MP_UI_BOX(ui, "half", .w = MP_UI_PCT(50), .h = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .bg = MP_UI_C_ACCENT) {
      mm->half = mp_ui_last_id(ui);
    }
    /* An empty box is as large as its padding on both axes. */
    MP_UI_BOX(ui, "dot", .p = MP_UI_SP_1, .bg = MP_UI_C_FOCUS) {
      mm->dot = mp_ui_last_id(ui);
    }
  }
}

/* 2.0.0-pre.17: line_rows. XS text is scale 2 (12 px advance); 36 px wide, "aa bb cc" wraps to three lines. */
typedef struct lines_model {
  mp_ui_id inherited, own, capped;
} lines_model;

static void declare_lines(mp_ui *ui, void *user) {
  lines_model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_PX(36), .line_rows = 10) {
    mp_ui_text(ui, "inherited", "aa bb cc", &(mp_ui_style){.type = MP_UI_T_XS});
    m->inherited = mp_ui_last_id(ui);
    mp_ui_text(ui, "own", "aa bb cc", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XS, .line_rows = 12});
    m->own = mp_ui_last_id(ui);
    mp_ui_text(ui, "capped", "aa bb cc", &(mp_ui_style){.type = MP_UI_T_XS, .lines = 2});
    m->capped = mp_ui_last_id(ui);
  }
}

/* 2.0.0-pre.18: overflow SENTENCE, style.z, style.hidden, min_h_px, scroll Y_START. XS text: 12 px advance, 24 px
 * lines; 60 px wide holds five letters. "aa bb. cc dd" wraps to "aa", "bb.", "cc dd". */
typedef struct options_model {
  uint8_t overflow;
  const char *text;
  unsigned focus;
  mp_ui_id texts, low, hidden, tall, column, child[3];
} options_model;

static void declare_options(mp_ui *ui, void *user) {
  options_model *m = user;
  MP_UI_ROW(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    MP_UI_COL(ui, "texts", .w = MP_UI_PX(60), .fg = MP_UI_C_FG) { /* x 0..59 */
      mp_ui_text(ui, "t", m->text,
                 &(mp_ui_style){.type = MP_UI_T_XS, .lines = 2, .overflow = m->overflow, .w = MP_UI_GROW(1)});
      m->texts = mp_ui_last_id(ui);
    }
    MP_UI_STACK(ui, "stack", .w = MP_UI_PX(40), .h = MP_UI_PX(40)) { /* x 60..99 */
      MP_UI_BOX(ui, "low", .w = MP_UI_PX(40), .h = MP_UI_PX(40), .bg = MP_UI_C_ACCENT, .z = 5) {
        m->low = mp_ui_last_id(ui);
      }
      MP_UI_BOX(ui, "high", .w = MP_UI_PX(20), .h = MP_UI_PX(40), .bg = MP_UI_C_DANGER) {}
    }
    MP_UI_BOX(ui, "hidden", .w = MP_UI_PX(20), .h = MP_UI_PX(40), .bg = MP_UI_C_ACCENT, .hidden = 1) { /* 100..119 */
      m->hidden = mp_ui_last_id(ui);
    }
    MP_UI_COL(ui, "side", .w = MP_UI_PX(20)) { /* 120..139 */
      MP_UI_BOX(ui, "tall", .w = MP_UI_GROW(1), .exact = MP_UI_PX_MIN_H, .min_h_px = 50) {
        m->tall = mp_ui_last_id(ui);
      }
    }
    MP_UI_COL(ui, "column", .w = MP_UI_PX(20), .h = MP_UI_PX(50), .scroll = MP_UI_SCROLL_Y_START) { /* 140..159 */
      m->column = mp_ui_last_id(ui);
      for (unsigned i = 0; i < 3; ++i) {
        mp_ui_open(ui, "row", i,
                   &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_PX(30),
                                  .focus = MP_UI_FOCUSABLE});
        m->child[i] = mp_ui_last_id(ui);
        mp_ui_close(ui);
      }
    }
  }
}

/* Pixels unlike the background in a rectangle of a 200 x 100 frame. */
static int inked(const uint32_t *px, int x0, int y0, int x1, int y1) {
  int n = 0;
  for (int y = y0; y < y1; ++y)
    for (int x = x0; x < x1; ++x)
      n += px[y * 200 + x] != 0xff24283bu;
  return n;
}

static int test_options(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_MARKUP_OPTIONS));
  uint32_t *px = calloc(200 * 100, sizeof(uint32_t));
  CHECK(px);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = px, .width = 200, .height = 100};
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 200, .height = 100});
  CHECK(ui);
  /* the second line "bb." and more after it: SENTENCE ends there, ELLIPSIS draws "bb..." over five letters */
  options_model m = {.overflow = MP_UI_OVERFLOW_ELLIPSIS, .text = "aa bb. cc dd"};
  uint64_t now = 0;
  mp_ui_step(ui, declare_options, &m, now);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_render(ui, &target, NULL, 0);
  CHECK(inked(px, 36, 24, 60, 48) > 0);
  m.overflow = MP_UI_OVERFLOW_SENTENCE;
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_options, &m, now += 1000);
  mp_ui_render(ui, &target, NULL, 0);
  CHECK(inked(px, 0, 24, 36, 48) > 0 && inked(px, 36, 24, 60, 48) == 0);
  m.text = "aa Dr. cc dd"; /* an abbreviation ends no sentence: "..." as ELLIPSIS */
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_options, &m, now += 1000);
  mp_ui_render(ui, &target, NULL, 0);
  CHECK(inked(px, 36, 24, 60, 48) > 0);
  /* z: the stack's first child floats over its second */
  uint32_t accent = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT);
  CHECK(px[10 * 200 + 70] == accent);
  /* hidden: laid out, not drawn */
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, m.hidden, &box) == 0 && box.x == 100 && box.w == 20);
  CHECK(inked(px, 100, 0, 120, 40) == 0);
  /* min_h_px */
  CHECK(mp_ui_element_box(ui, m.tall, &box) == 0 && box.h == 50);
  /* Y_START: the focused row eases to the top of the column, the last one past the content's end */
  mp_ui_focus(ui, m.child[1]);
  mp_ui_step(ui, declare_options, &m, now += 1000);
  mp_ui_step(ui, declare_options, &m, now += 1000000);
  mp_ui_rect top;
  CHECK(mp_ui_element_box(ui, m.column, &top) == 0);
  CHECK(mp_ui_element_box(ui, m.child[1], &box) == 0 && box.y == top.y);
  mp_ui_focus(ui, m.child[2]);
  mp_ui_step(ui, declare_options, &m, now += 1000);
  int64_t due = mp_ui_step(ui, declare_options, &m, now += 40000);
  CHECK(due != MP_UI_IDLE); /* still easing */
  CHECK(mp_ui_element_box(ui, m.child[2], &box) == 0 && box.y > top.y);
  mp_ui_step(ui, declare_options, &m, now += 1000000);
  CHECK(mp_ui_element_box(ui, m.child[2], &box) == 0 && box.y == top.y);
  mp_ui_destroy(ui);
  free(px);
  return 0;
}

int main(void) {
  /* Theme */
  const mp_ui_theme *theme = mp_ui_theme_default();
  CHECK(theme && theme == mp_ui_theme_default());
  CHECK(mp_ui_theme_color(theme, MP_UI_C_BG) == 0xff24283bu);
  CHECK(mp_ui_theme_color(theme, MP_UI_C_ACCENT) == 0xff7dcfffu);
  CHECK(mp_ui_theme_color(theme, MP_UI_C_NONE) == 0);
  CHECK(mp_ui_theme_color(theme, (mp_ui_color)999) == 0);
  CHECK(mp_ui_theme_space(theme, MP_UI_SP_3) == 12 && mp_ui_theme_space(theme, MP_UI_SP_1_5) == 6);
  CHECK(mp_ui_theme_size(theme, MP_UI_SZ_ROW_SM) == 52 && mp_ui_theme_size(theme, MP_UI_SZ_RAIL_EXPANDED) == 288);
  CHECK(mp_ui_theme_type_scale(theme, MP_UI_T_MD) == 4 && mp_ui_theme_type_scale(theme, MP_UI_T_2XL) == 8);
  CHECK(mp_ui_theme_duration_ms(theme, MP_UI_DUR_BASE) == 167);
  int error = 0;
  CHECK(mp_ui_theme_load("x.mpt", &error) == NULL && error == ENOSYS);
  mp_ui_theme_free(NULL);

  /* Recipes: base < variant < size < states, only set fields override. */
  static const mp_ui_style variants[] = {{.bg = MP_UI_C_ACCENT, .fg = MP_UI_C_ACCENT_FG}, {.bg = MP_UI_C_NONE}};
  static const mp_ui_style sizes[] = {{.py = MP_UI_SP_1}, {.py = MP_UI_SP_3}};
  mp_ui_recipe button = {.base = {.px = MP_UI_SP_4, .py = MP_UI_SP_2, .type = MP_UI_T_MD, .fg = MP_UI_C_FG},
                         .variants = variants, .variant_count = 2, .sizes = sizes, .size_count = 2,
                         .focused = {.border = MP_UI_B_3, .border_color = MP_UI_C_FOCUS},
                         .disabled = {.fg = MP_UI_C_FG_MUTED}};
  mp_ui_style s;
  mp_ui_recipe_resolve(&button, 0, 1, MP_UI_STATE_FOCUSED | MP_UI_STATE_DISABLED, &s);
  CHECK(s.bg == MP_UI_C_ACCENT && s.fg == MP_UI_C_FG_MUTED && s.px == MP_UI_SP_4 && s.py == MP_UI_SP_3);
  CHECK(s.border == MP_UI_B_3 && s.border_color == MP_UI_C_FOCUS && s.type == MP_UI_T_MD);
  mp_ui_recipe_resolve(&button, 9, 9, 0, &s); /* out of range: base only */
  CHECK(s.bg == MP_UI_C_NONE && s.py == MP_UI_SP_2 && s.border == 0);

  /* Bad configurations */
  CHECK(mp_ui_create(NULL) == NULL);
  CHECK(mp_ui_create(&(mp_ui_config){.width = 0, .height = 10}) == NULL);
  CHECK(mp_ui_create(&(mp_ui_config){.width = 10, .height = 10, .scale = 99}) == NULL);

  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 200, .height = 100});
  CHECK(ui);
  int ow, oh;
  mp_ui_output_size(ui, &ow, &oh);
  CHECK(ow == 200 && oh == 100);
  uint32_t *pixels = calloc(200 * 100, sizeof(uint32_t));
  CHECK(pixels);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = pixels, .width = 200, .height = 100, .age = 1};
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];

  /* Render before any step does nothing; a wrong-size target is rejected. */
  CHECK(mp_ui_render(ui, &target, rects, 16) == 0);
  CHECK(mp_ui_render(ui, &(mp_ui_target){.pixels = pixels, .width = 10, .height = 10}, rects, 16) == -1);

  model m = {.label = "Brightness"};
  CHECK(mp_ui_step(ui, declare_layout, &m, 0) == MP_UI_IDLE);
  CHECK(mp_ui_last_error(ui) == 0);
  /* First frame: everything. */
  CHECK(mp_ui_render(ui, &target, rects, 16) == 1 && RECT_EQ(rects[0], 0, 0, 200, 100));
  CHECK(pixels[0] == 0xff24283bu);

  /* Layout boxes. Root fills the output; padding 8; XS text = scale 2 (12 px advance, 24 px line). */
  mp_ui_rect box;
  CHECK(m.root && m.root == mp_ui_id_of(ui, "root", 0)); /* outside declare: top level */
  CHECK(m.child_of_row_probe == m.label_id);
  CHECK(m.root != m.row && m.row != m.label_id && m.label_id != m.value);
  CHECK(mp_ui_element_box(ui, m.root, &box) == 0 && RECT_EQ(box, 0, 0, 200, 100));
  CHECK(mp_ui_element_box(ui, m.row, &box) == 0 && RECT_EQ(box, 8, 8, 184, 24));
  CHECK(mp_ui_element_box(ui, m.label_id, &box) == 0 && RECT_EQ(box, 8, 8, 120, 24));
  CHECK(mp_ui_element_box(ui, m.value, &box) == 0 && RECT_EQ(box, 168, 8, 24, 24));
  CHECK(mp_ui_element_box(ui, m.spacer, &box) == 0 && box.x == 132 && box.w == 32);
  CHECK(mp_ui_element_box(ui, m.half, &box) == 0 && RECT_EQ(box, 8, 36, 92, 30));
  CHECK(mp_ui_element_box(ui, m.dot, &box) == 0 && RECT_EQ(box, 8, 70, 8, 8));
  CHECK(mp_ui_element_box(ui, 12345, &box) == -1);

  /* Nothing invalidated: no damage. */
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_render(ui, &target, rects, 16) == 0);
  /* Same tree declared again: no damage either. */
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_render(ui, &target, rects, 16) == 0);

  /* Change one label to text of the same width: damage is that text only. */
  m.label = "Brightnesz";
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_last_error(ui) == 0);
  int n = mp_ui_render(ui, &target, rects, 16);
  CHECK(n == 1 && RECT_EQ(rects[0], 8, 8, 120, 24));

  /* A buffer two frames old gets the union of both frames. */
  m.label = "Brightnesy";
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  m.label = "Brightnesy";
  mp_ui_step(ui, declare_layout, &m, 0); /* nothing changed */
  target.age = 2;
  CHECK(mp_ui_render(ui, &target, rects, 16) == 1 && RECT_EQ(rects[0], 8, 8, 120, 24));
  target.age = 1;
  CHECK(mp_ui_render(ui, &target, rects, 16) == 0);
  target.age = 0; /* unknown contents: everything */
  CHECK(mp_ui_render(ui, &target, rects, 16) == 1 && RECT_EQ(rects[0], 0, 0, 200, 100));
  target.age = 1;

  /* Incremental painting equals a full repaint. */
  uint32_t *fresh = calloc(200 * 100, sizeof(uint32_t));
  CHECK(fresh);
  CHECK(mp_ui_render(ui, &(mp_ui_target){.pixels = fresh, .width = 200, .height = 100, .age = 0}, NULL, 0) == 1);
  CHECK(memcmp(fresh, pixels, 200 * 100 * sizeof(uint32_t)) == 0);
  free(fresh);

  /* Errors: unbalanced open/close and duplicate keys are reported, not fatal. */
  m.mode = 1;
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_last_error(ui) == EINVAL);
  m.mode = 2;
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_last_error(ui) == EINVAL);
  m.mode = 0;
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_last_error(ui) == 0);
  /* Declaring outside a step is an error and changes nothing. */
  mp_ui_open(ui, "late", 0, NULL);
  CHECK(mp_ui_last_error(ui) == EINVAL);

  /* Resize: full damage at the new size. */
  mp_ui_resize(ui, 100, 50);
  mp_ui_step(ui, declare_layout, &m, 0);
  mp_ui_target small = {.pixels = pixels, .width = 100, .height = 50, .age = 1};
  CHECK(mp_ui_render(ui, &small, rects, 16) == 1 && RECT_EQ(rects[0], 0, 0, 100, 50));
  mp_ui_destroy(ui);

  /* Integer UI scale multiplies every token. */
  ui = mp_ui_create(&(mp_ui_config){.width = 200, .height = 100, .scale = 2});
  CHECK(ui);
  mp_ui_output_size(ui, &ow, &oh);
  CHECK(ow == 400 && oh == 200);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_element_box(ui, m.row, &box) == 0 && RECT_EQ(box, 16, 16, 368, 48));
  mp_ui_destroy(ui);

  /* Line height in font rows is inherited; 0 is the whole 12-row cell. */
  ui = mp_ui_create(&(mp_ui_config){.width = 200, .height = 300});
  CHECK(ui);
  lines_model lm = {0};
  mp_ui_step(ui, declare_lines, &lm, 0);
  CHECK(mp_ui_last_error(ui) == 0);
  CHECK(mp_ui_element_box(ui, lm.inherited, &box) == 0 && box.y == 0 && box.h == 60); /* 3 x 10 rows x 2 */
  CHECK(mp_ui_element_box(ui, lm.own, &box) == 0 && box.y == 60 && box.h == 72);      /* 3 x 12 rows x 2 */
  CHECK(mp_ui_element_box(ui, lm.capped, &box) == 0 && box.y == 132 && box.h == 40);  /* at most 2 lines */
  mp_ui_destroy(ui);

  if (test_options())
    return 1;

  /* Element capacity is enforced. */
  ui = mp_ui_create(&(mp_ui_config){.width = 200, .height = 100, .max_elements = 3});
  CHECK(ui);
  mp_ui_step(ui, declare_layout, &m, 0);
  CHECK(mp_ui_last_error(ui) == ENOSPC);
  mp_ui_destroy(ui);
  mp_ui_destroy(NULL);
  free(pixels);
  return 0;
}
