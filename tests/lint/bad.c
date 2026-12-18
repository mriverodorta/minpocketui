/* SPDX-License-Identifier: LGPL-2.1-only */
/* mpui-lint test input: every rule fires once at the line named in expected.txt. Never compiled. */
static void screen(mp_ui *ui) {
  mp_ui_open(ui, "page", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_PX(52)});
  mp_ui_nav_row(ui, "row", "Label", NULL, NULL);
  mp_ui_focus(ui, mp_ui_last_id(ui));
  mp_ui_open(ui, "tint", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .bg_argb = 0xff112233});
  mp_ui_close(ui);
  mp_ui_open(ui, "corner", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .position = MP_UI_POS_SCREEN, .x = 4});
  mp_ui_close(ui);
  mp_ui_canvas(ui, "art", &(mp_ui_canvas_props){.size = sizeof(mp_ui_canvas_props), .paint = draw}, NULL);
  /* mpui-lint: allow MPUI003 */
  mp_ui_close(ui);
  table.open = dlsym(library, "mp_ui_open");
  /* mpui-lint: allow MPUI003 -- the header row is a fixed size on purpose */
  MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .h = MP_UI_PX(40)) {
    mp_ui_open(ui, "inner", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .h = MP_UI_PX(12)});
    mp_ui_close(ui);
  }
  /* MPUI008: an index where only style fields go (C sets the field after .dir to it), and a bare value */
  MP_UI_COL(ui, "page", 3, .w = MP_UI_GROW(1)) {}
  mp_ui_text(ui, "t", "a", ST(MP_UI_T_SM, .fg = MP_UI_C_FG));
  /* MPUI009: a colour written into pixels, an icon tinted by hand, pixel art in strings */
  pixels[0] = 0xff9ece6au;
  pixels[1] = (alpha << 24) | 0x7aa2f7;
  static const char *const art[] = {"...##", "..##.", "##..."};
  static const char cap[3][7] = {"..hffd", "..hlfm", "...hhm"}; /* palette letters */
  static const uint8_t logo_pixels[64] = {0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1,
                                          2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3,
                                          0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3};
}
