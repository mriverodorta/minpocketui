/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Dialogs: modal layers over a scrim that fade in and out and hold focus. */
#include "components-internal.h"
#include "../core/canvas.h"

#include <string.h>

void mp_ui__layer_open(mp_ui *ui, const char *key) {
  mp_ui_open(ui, key, 0,
             /* 2.15.0: 32 px above and below, so a dialog taller than the screen (30 choices) keeps a margin; one that
              * fits stays centred where it was */
             ST(.dir = MP_UI_DIR_COL, .layer = MP_UI_LAYER_MODAL, .bg = MP_UI_C_SCRIM, .presence = MP_UI_PRESENCE_FADE,
                .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER, .py = MP_UI_SP_8, .fg = MP_UI_C_FG,
                .type = MP_UI_T_SM));
}

/* True the first time a dialog is declared after it was closed. */
static bool first_frame(mp_ui *ui, mp_ui_id id) {
  bool created = false;
  mp_ui__state_get(ui, mp_ui__hash_bytes(id, "opened", 6), 1, &created);
  return created;
}

void mp_ui_info_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text) {
  if (!ui || !open || !*open)
    return;
  title = title ? title : "";
  text = text ? text : "";
  size_t length = strlen(text);
  int lines = length > 90 ? 3 : length > 45 ? 2 : 1;
  int pad = 2 * (mp_ui_theme_space(ui->theme, MP_UI_SP_6) + mp_ui__border_px(ui, MP_UI_B_2) / ui->scale) /* logical */;
  int width = mp_ui__text_px(ui, text, MP_UI_T_SM) / lines + pad;
  int title_width = mp_ui__text_px(ui, title, MP_UI_T_MD) + pad;
  if (title_width > width)
    width = title_width;
  int lo = mp_ui_theme_size(ui->theme, MP_UI_SZ_DIALOG_MIN), hi = mp_ui_theme_size(ui->theme, MP_UI_SZ_DIALOG_MAX);
  width = width < lo ? lo : width > hi ? hi : width;
  mp_ui__layer_open(ui, key);
  MP_UI_COL(ui, "panel", .w = MP_UI_PX(width), .px = MP_UI_SP_6, .pt = MP_UI_SP_3, .pb = MP_UI_SP_5,
            .gap = MP_UI_SP_2, .bg = MP_UI_C_SURFACE, .border = MP_UI_B_2, .border_color = MP_UI_C_BORDER,
            .focus = MP_UI_FOCUSABLE) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Close");
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_INFO, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_BACK) || mp_ui_took(ui, MP_UI_ACT_ACCEPT) || mp_ui_took(ui, MP_UI_ACT_INFO))
      *open = false;
    mp_ui_text(ui, "title", title, ST(.type = MP_UI_T_MD, .lines = 2, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    mp_ui_text(ui, "text", text, ST(.fg = MP_UI_C_FG_SUBTLE, .lines = 5, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    MP_UI_ROW(ui, "close", .w = MP_UI_GROW(1), .h = MP_UI_PX(40), .pt = MP_UI_SP_5, .gap = MP_UI_SP_2_5,
              .justify = MP_UI_ALIGN_END, .align = MP_UI_ALIGN_CENTER) {
      mp_ui_icon(ui, "glyph", mp_ui_action_glyph(ui, MP_UI_ACT_BACK), NULL);
      mp_ui_text(ui, "label", "Close", NULL);
    }
  }
  mp_ui_close(ui);
}

/* menu: every pick counts (a command); otherwise only a pick that changes *value (a setting). */
static bool choices_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                           const mp_ui_choice *choices, const uint16_t *glyphs, unsigned count, bool menu) {
  if (!ui || !open || !*open || !value || !choices || !count)
    return false;
  bool chosen = false;
  mp_ui__layer_open(ui, key);
  bool first = first_frame(ui, mp_ui_last_id(ui));
  /* 2.14.1: the title is a fixed band above the panel and the panel scrolls the choices, so a list longer than the
   * screen (11 priorities) stays on it. The choices keep their path, modal/panel/choice, which hosts focus by. */
  MP_UI_COL(ui, "heading", .w = MP_UI_FIXED(MP_UI_SZ_DIALOG), .px = MP_UI_SP_4, .pt = MP_UI_SP_3,
            .bg = MP_UI_C_SURFACE) {
    MP_UI_ROW(ui, "title", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_MD), .pl = MP_UI_SP_2,
              .align = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "text", title ? title : "",
                 ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
  }
  MP_UI_COL(ui, "panel", .w = MP_UI_FIXED(MP_UI_SZ_DIALOG), .px = MP_UI_SP_4, .pt = MP_UI_SP_1_5, .pb = MP_UI_SP_8,
            .gap = MP_UI_SP_1_5, .bg = MP_UI_C_SURFACE, .scroll = MP_UI_SCROLL_Y) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      *open = false;
    for (unsigned i = 0; i < count; ++i) {
      mp_ui_id id = mp_ui_id_of(ui, "choice", i);
      bool lit = mp_ui_has_focus(ui, id, false);
      mp_ui_open(ui, "choice", i,
                 ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SM), .px = MP_UI_SP_2,
                    .align = MP_UI_ALIGN_CENTER, .focus = MP_UI_FOCUSABLE,
                    .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_SURFACE, .fg = lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG,
                    .transition = MP_UI__FOCUS_SPRING));
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, NULL);
      if (mp_ui_took(ui, MP_UI_ACT_ACCEPT)) {
        chosen = menu || *value != choices[i].value;
        *value = choices[i].value;
        *open = false;
      }
      if (first && choices[i].value == *value)
        mp_ui_focus(ui, id);
      if (glyphs && glyphs[i])
        MP_UI_ROW(ui, "glyph", .w = MP_UI_PX(48), .align = MP_UI_ALIGN_CENTER) {
          mp_ui_icon(ui, "icon", glyphs[i], NULL);
        }
      /* 2.15.0: a label longer than the dialog ends in dots inside the highlight (it ran past both) */
      mp_ui_text(ui, "label", choices[i].label ? choices[i].label : "",
                 ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      mp_ui_close(ui);
    }
  }
  mp_ui_close(ui);
  return chosen;
}

bool mp_ui_choice_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                         const mp_ui_choice *choices, unsigned count) {
  return choices_dialog(ui, key, open, title, value, choices, NULL, count, false);
}

bool mp_ui_choice_dialog_glyphs(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                                const mp_ui_choice *choices, const uint16_t *glyphs, unsigned count) {
  return choices_dialog(ui, key, open, title, value, choices, glyphs, count, false);
}

bool mp_ui_menu_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                       const mp_ui_choice *choices, unsigned count) {
  return choices_dialog(ui, key, open, title, value, choices, NULL, count, true);
}

static void toggle_focus(mp_ui *ui, mp_ui_id a, mp_ui_id b) { mp_ui_focus(ui, mp_ui_has_focus(ui, a, false) ? b : a); }

int mp_ui__edit_dialog(mp_ui *ui, const char *key, const char *title, const char *body, bool body_large,
                       const char *accept, void (*adjust)(void *user, int direction), void *user) {
  int result = 0;
  /* 0008: the panel was sized for three body lines and a title in the built-in glyphs; a text face with a taller
   * line box adds its extra height (whole lines, rounded up to UI pixels) so the body never runs into the buttons.
   * Without a face the extra is 0 and the panel stays 280. */
  int extra = 0;
  const mp_ui_text_face *face = mp_ui__face_of(ui);
  if (face) {
    int sc = mp_ui__type_scale(ui, body_large ? MP_UI_T_MD : MP_UI_T_SM);
    int grow = 3 * (mp_ui__face_line(face, MP_UI__GLYPH_HEIGHT, sc) - MP_UI__GLYPH_HEIGHT * sc);
    if (grow > 0)
      extra = (grow + ui->scale - 1) / ui->scale;
  }
  mp_ui__layer_open(ui, key);
  MP_UI_COL(ui, "panel", .w = MP_UI_FIXED(MP_UI_SZ_DIALOG), .h = MP_UI_PX(280 + extra), .px = MP_UI_SP_4, .pt = MP_UI_SP_3,
            .pb = MP_UI_SP_5, .bg = MP_UI_C_SURFACE) {
    mp_ui_id cancel = mp_ui_id_of(ui, "buttons", 0);
    cancel = mp_ui__make_id(cancel, "button", 0);
    mp_ui_id ok = mp_ui__make_id(mp_ui_id_of(ui, "buttons", 0), "button", 1);
    mp_ui_handles(ui, MP_UI_ACT_BACK, NULL);
    mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
    mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      result = -1;
    if (mp_ui_took(ui, MP_UI_ACT_UP) || mp_ui_took(ui, MP_UI_ACT_DOWN))
      toggle_focus(ui, cancel, ok);
    if (adjust) {
      mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
      mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
      if (mp_ui_took(ui, MP_UI_ACT_LEFT))
        adjust(user, -1);
      if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
        adjust(user, 1);
    }
    MP_UI_ROW(ui, "title", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_MD), .pl = MP_UI_SP_2,
              .align = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "text", title ? title : "",
                 ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
    MP_UI_ROW(ui, "body", .w = MP_UI_GROW(1), .px = MP_UI_SP_2, .pt = body_large ? MP_UI_SP_6 : MP_UI_SP_4,
              .fg = MP_UI_C_FG_MUTED) {
      mp_ui_text(ui, "text", body ? body : "",
                 ST(.type = body_large ? MP_UI_T_MD : MP_UI_T_SM, .lines = 3, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
    mp_ui_spacer(ui, "space");
    MP_UI_ROW(ui, "buttons", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SM), .gap = MP_UI_SP_4) {
      const char *labels[2] = {"Cancel", accept && *accept ? accept : "Apply"};
      for (unsigned i = 0; i < 2; ++i) {
        bool lit = mp_ui_has_focus(ui, mp_ui_id_of(ui, "button", i), false);
        mp_ui_open(ui, "button", i,
                   ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .justify = MP_UI_ALIGN_CENTER,
                      .align = MP_UI_ALIGN_CENTER, .focus = MP_UI_FOCUSABLE,
                      .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_SURFACE, .fg = lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG,
                      .transition = MP_UI__FOCUS_SPRING));
        mp_ui_handles(ui, MP_UI_ACT_ACCEPT, NULL);
        if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
          result = i ? 1 : -1;
        mp_ui_text(ui, "label", labels[i], ST(.lines = 1));
        mp_ui_close(ui);
      }
    }
  }
  mp_ui_close(ui);
  return result;
}

bool mp_ui_confirm_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text,
                          const char *accept) {
  if (!ui || !open || !*open)
    return false;
  int result = mp_ui__edit_dialog(ui, key, title, text, false, accept, NULL, NULL);
  if (result != 0)
    *open = false;
  return result > 0;
}

/* ---- Overlay dialogs (phase 4): over a Backdrop or the usual scrim. ---- */

void mp_ui__overlay_open(mp_ui *ui, const char *key, const mp_ui_backdrop_props *backdrop) {
  if (!mp_ui__backdrop_declares(ui, backdrop)) {
    mp_ui__layer_open(ui, key);
    return;
  }
  /* The backdrop is opaque and starts as the screen below, so only the dialog fades, and only its own box: a fading
   * full-screen layer would be repainted (and blended over the whole output) every frame of the fade. */
  mp_ui_open_stack(ui, key, 0, ST(.layer = MP_UI_LAYER_MODAL, .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  mp_ui_backdrop(ui, "backdrop", backdrop);
  mp_ui_open(ui, "center", 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER,
                .justify = MP_UI_ALIGN_CENTER));
  mp_ui_open(ui, "fade", 0, ST(.dir = MP_UI_DIR_COL, .align = MP_UI_ALIGN_CENTER, .presence = MP_UI_PRESENCE_FADE));
}

void mp_ui__overlay_close(mp_ui *ui, const mp_ui_backdrop_props *backdrop) {
  if (mp_ui__backdrop_declares(ui, backdrop))
    mp_ui_close(ui), mp_ui_close(ui);
  mp_ui_close(ui);
}

void mp_ui__legend(mp_ui *ui, const char *key, unsigned index, uint16_t glyph, uint16_t glyph2, const char *label) {
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_2, .align = MP_UI_ALIGN_CENTER));
  mp_ui_icon(ui, "glyph", glyph, NULL);
  if (glyph2)
    mp_ui_icon(ui, "glyph2", glyph2, NULL);
  mp_ui_text(ui, "label", label, ST(.lines = 1));
  mp_ui_close(ui);
}

int mp_ui_action_dialog(mp_ui *ui, const char *key, bool *open, const mp_ui_action_dialog_props *props) {
  if (!ui || !open || !*open || !props)
    return MP_UI_DIALOG_NONE;
  mp_ui_action_dialog_props p = {0};
  memcpy(&p, props, props->size && props->size < sizeof(p) ? props->size : sizeof(p));
  int result = MP_UI_DIALOG_NONE;
  /* The v1 panel: 600 wide (less on a narrow screen), 24 padding, the title, the message and the legends. */
  int width = ui->width - 2 * mp_ui_theme_space(ui->theme, MP_UI_SP_6);
  if (width > 600)
    width = 600;
  mp_ui__overlay_open(ui, key, p.backdrop);
  MP_UI_COL(ui, "panel", .w = MP_UI_PX(width), .px = MP_UI_SP_6, .pt = MP_UI_SP_4, .pb = MP_UI_SP_3, .gap = MP_UI_SP_1,
            .bg = MP_UI_C_SURFACE,
            .border = MP_UI_B_1, .border_color = MP_UI_C_BORDER, .focus = MP_UI_FOCUSABLE) {
    static const struct { uint8_t act; int choice; } buttons[] = {
        {MP_UI_ACT_ACCEPT, MP_UI_DIALOG_ACCEPT}, {MP_UI_ACT_SECONDARY, MP_UI_DIALOG_ALTERNATE},
        {MP_UI_ACT_BACK, MP_UI_DIALOG_BACK}};
    const char *labels[3] = {p.accept, p.alternate, p.back};
    for (unsigned i = 0; i < 3; ++i) {
      if (!labels[i] && !p.pending)
        continue;
      mp_ui_handles(ui, (mp_ui_action)buttons[i].act, NULL); /* while pending: held, so nothing below acts */
      if (mp_ui_took(ui, (mp_ui_action)buttons[i].act) && !p.pending && labels[i])
        result = buttons[i].choice;
    }
    if (result == MP_UI_DIALOG_BACK)
      *open = false;
    mp_ui_text(ui, "title", p.title ? p.title : "",
               ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    mp_ui_text(ui, "message", p.message ? p.message : "", ST(.fg = MP_UI_C_FG_MUTED, .lines = 8, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    if (!p.pending && (p.accept || p.alternate || p.back)) {
      /* 12 more above the legends (16 from the message, as the panel's top padding) so they do not crowd it. */
      MP_UI_ROW(ui, "legends", .w = MP_UI_GROW(1), .pt = MP_UI_SP_3, .gap = MP_UI_SP_6, .justify = MP_UI_ALIGN_END,
                .align = MP_UI_ALIGN_CENTER) {
        static const uint8_t acts[3] = {MP_UI_ACT_ACCEPT, MP_UI_ACT_SECONDARY, MP_UI_ACT_BACK};
        for (unsigned i = 0; i < 3; ++i)
          if (labels[i])
            mp_ui__legend(ui, "legend", i, mp_ui_action_glyph(ui, (mp_ui_action)acts[i]), 0, labels[i]);
      }
    }
  }
  mp_ui__overlay_close(ui, p.backdrop);
  return result;
}
