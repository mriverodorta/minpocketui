/* SPDX-License-Identifier: LGPL-2.1-only */
/* mpui-lint test input: nothing here is a finding. Never compiled. */
static void screen(mp_ui *ui, const mp_ui_image *logo) {
  mp_ui_open_stack(ui, "root", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
  mp_ui_id root = mp_ui_last_id(ui); /* the element just opened: fine */
  mp_ui_image_element(ui, "logo", logo, MP_UI_FIT_CONTAIN,
                      &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(logo->width), .h = MP_UI_PX(logo->height)});
  const mp_ui_id row = mp_ui_id_of(ui, "row", 0);
  mp_ui_nav_row(ui, "row", "Label", "a \"quoted\" .bg_argb = 0xff000000 in a string", NULL);
  mp_ui_focus(ui, row);
  /* mpui-lint: allow MPUI003 -- the frame matches the camera's fixed preview size */
  mp_ui_open(ui, "frame", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(320),
                                            .h = MP_UI_PX(240), .bg = MP_UI_C_SURFACE});
  mp_ui_close(ui);
  for (unsigned i = 0; i < 3; ++i) { /* an index goes to mp_ui_open; the block macros take key and fields */
    mp_ui_open(ui, "card", i, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1)});
    mp_ui_close(ui);
  }
  MP_UI_COL(ui, "list", .w = MP_UI_GROW(1), .gap = MP_UI_SP_2, .scroll = MP_UI_SCROLL_Y) {}
  mp_ui_close(ui);
  uint32_t opaque = colour | 0xff000000u, rgb = argb & 0xffffffu; /* masks are not colours */
  (void)opaque, (void)rgb;
  static const char *const extensions[] = {".gb", ".gbc", ".gba", ".nes", ".sfc"}; /* short dotted strings: not art */
  static const unsigned systems[64] = {0}; /* a table that is not named for pixels */
  (void)extensions, (void)systems;
  (void)root;
}
