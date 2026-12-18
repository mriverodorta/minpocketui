/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Dialogs: modal layers over a scrim, declared after the screen they cover. */
#include "story.h"

/* The screen under every dialog: a Storage page with its legend bar. */
static void storage_screen_begin(mp_ui *ui) {
  static int volume = 5;
  static bool auto_mount = true;
  MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
    MP_UI_PAGE(ui, "page", 0, .title = "Storage", .icon = MP_UI_ICON_SD_CARD) {
      mp_ui_value_row(ui, "card", "Memory card", "58.2 GB free", NULL);
      mp_ui_switch_row(ui, "mount", "Mount card on start", &auto_mount, NULL);
      mp_ui_slider_row(ui, "volume", "Master volume", &volume, 0, 100, 5, NULL);
      mp_ui_nav_row(ui, "format", "Format memory card", NULL, NULL);
    }
  }
}

/* ---- Info dialog ---- */

MP_STORY(mp_ui_info_dialog, short_text, 960, 720, "An info dialog with a short explanation, over the Storage page") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_info_dialog(ui, "info", &open, mp_story_text("title", "Mount card on start"),
                      mp_story_text("text", "Mounts the memory card when the device starts so its games are listed "
                                            "at once."));
  }
}

MP_STORY(mp_ui_info_dialog, long_text, 960, 720, "The longest realistic info text: it wraps over four lines inside the dialog") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_info_dialog(ui, "info", &open, "Format memory card",
                      "Erases everything on the memory card and prepares it for games and saves. Copy anything you want to keep first; formatting can take several minutes.");
  }
}

/* ---- Confirm dialog ---- */

MP_STORY(mp_ui_confirm_dialog, default, 960, 720, "Cancel and an accept button over the page; Cancel holds focus first") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    if (mp_ui_confirm_dialog(ui, "confirm", &open, "Format memory card?",
                             "Everything on the card will be erased. This cannot be undone.", "Format"))
      mp_story_action("confirm", "accepted");
  }
}

MP_STORY(mp_ui_confirm_dialog, accept_focused, 960, 720, "Right moves focus to the accept button") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_confirm_dialog(ui, "confirm", &open, "Reset display?",
                         "Brightness, refresh rate and screen timeout return to their defaults.", "Reset");
  }
}
MP_STORY_SCRIPT(mp_ui_confirm_dialog, accept_focused) {
  mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_confirm_dialog, long_text, 960, 720, "A two-line message and a long accept label (Restore system): all fit inside the dialog") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_confirm_dialog(ui, "confirm", &open, "Restore the system?",
                         "Every setting and saved Wi-Fi network is removed. Saves are kept.",
                         "Restore system");
  }
}

/* ---- Choice dialog ---- */

MP_STORY(mp_ui_choice_dialog, default, 960, 720, "A choice dialog opened on the current choice (1 minute)") {
  static bool open = true;
  static int value = 60;
  static const mp_ui_choice screen_off[] = {{"30 seconds", 30}, {"1 minute", 60}, {"5 minutes", 300},
                                            {"10 minutes", 600}, {"Never", 0}};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    if (mp_ui_choice_dialog(ui, "choice", &open, "Screen off", &value, screen_off, 5))
      mp_story_action("choice", "changed to %d", value);
  }
}

MP_STORY(mp_ui_choice_dialog, many, 960, 720, "Thirty time zones: the list scrolls inside the dialog, focus on the last entry") {
  static bool open = true;
  static int value = 0;
  static const mp_ui_choice zones[] = {
      {"UTC-12:00", 0},  {"UTC-11:00", 1},  {"UTC-10:00", 2},  {"UTC-09:00", 3},  {"UTC-08:00", 4},
      {"UTC-07:00", 5},  {"UTC-06:00", 6},  {"UTC-05:00", 7},  {"UTC-04:00", 8},  {"UTC-03:00", 9},
      {"UTC-02:00", 10}, {"UTC-01:00", 11}, {"UTC+00:00", 12}, {"UTC+01:00", 13}, {"UTC+02:00", 14},
      {"UTC+03:00", 15}, {"UTC+04:00", 16}, {"UTC+05:00", 17}, {"UTC+06:00", 18}, {"UTC+07:00", 19},
      {"UTC+08:00", 20}, {"UTC+09:00", 21}, {"UTC+10:00", 22}, {"UTC+11:00", 23}, {"UTC+12:00", 24},
      {"UTC+13:00", 25}, {"UTC+14:00", 26}, {"UTC+15:00", 27}, {"UTC+16:00", 28}, {"UTC+17:00", 29}};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_choice_dialog(ui, "choice", &open, "Time zone", &value, zones, 30);
  }
}
MP_STORY_SCRIPT(mp_ui_choice_dialog, many) {
  for (int i = 0; i < 29; i++)
    mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_choice_dialog, long_labels, 960, 720, "The longest realistic choice labels that fit the dialog width") {
  static bool open = true;
  static int value = 1;
  static const mp_ui_choice modes[] = {{"Integer scaling", 0},
                                       {"Keep aspect ratio", 1},
                                       {"Stretch to the full screen", 2}};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_choice_dialog(ui, "choice", &open, "Picture scaling", &value, modes, 3);
  }
}

MP_STORY(mp_ui_choice_dialog_glyphs, buttons, 960, 720, "A button assignment: a button glyph before each label") {
  static bool open = true;
  static int value = 2;
  static const mp_ui_choice buttons[] = {{"Quick menu", 0}, {"Screenshot", 1}, {"Fast forward", 2}, {"Disabled", 3}};
  static const uint16_t glyphs[] = {MP_UI_GLYPH_L2, MP_UI_GLYPH_R2, MP_UI_GLYPH_SELECT, 0};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_choice_dialog_glyphs(ui, "choice", &open, "Assign to Start", &value, buttons, glyphs, 4);
  }
}

/* ---- Menu dialog ---- */

MP_STORY(mp_ui_menu_dialog, actions, 960, 720, "A menu of commands: it opens on the first one, Accept returns every pick") {
  static bool open = true;
  static int picked = 0;
  static const mp_ui_choice commands[] = {{"Rename", 0}, {"Copy to memory card", 1}, {"Show details", 2}, {"Delete", 3}};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    if (mp_ui_menu_dialog(ui, "menu", &open, "Screenshot", &picked, commands, 4))
      mp_story_action("menu", "picked %s", commands[picked].label);
  }
}

MP_STORY(mp_ui_menu_dialog, third_command, 960, 720, "Down twice: focus on the third command") {
  static bool open = true;
  static int picked = 0;
  static const mp_ui_choice commands[] = {{"Rename", 0}, {"Copy to memory card", 1}, {"Show details", 2}, {"Delete", 3}};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_menu_dialog(ui, "menu", &open, "Screenshot", &picked, commands, 4);
  }
}
MP_STORY_SCRIPT(mp_ui_menu_dialog, third_command) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_DOWN);
}

/* ---- Action dialog ---- */

MP_STORY(mp_ui_action_dialog, power, 960, 720, "The power dialog: an accept, an alternate and a back button with their legends") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    int choice = mp_ui_action_dialog(
        ui, "power", &open,
        &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props), .title = "Power",
                                     .message = "Choose a power action.", .accept = "Power off",
                                     .alternate = "Restart", .back = "Cancel"});
    mp_story_event("power", choice, "power off|restart|cancel");
  }
}

MP_STORY(mp_ui_action_dialog, back_only, 960, 720, "Only a back button (NULL accept and alternate hide theirs): an error the user can only dismiss") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_action_dialog(ui, "error", &open,
                        &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props),
                                                     .title = "Card not mounted",
                                                     .message = "The memory card is not formatted. Format it in "
                                                                "Storage or insert another card.",
                                                     .back = "Close"});
  }
}

MP_STORY(mp_ui_action_dialog, pending, 960, 720, "An action under way (pending): no legends and every button ignored") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_action_dialog(ui, "format", &open,
                        &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props),
                                                     .title = "Formatting", .message = "Keep the device on.",
                                                     .accept = "Format", .back = "Cancel", .pending = true});
  }
}

/* ---- Text dialog ---- */

MP_STORY(mp_ui_text_dialog, rename, 960, 720, "The keyboard on its own to rename a screenshot, the current name over it") {
  static bool open = true;
  static char name[64] = "screenshot-0042";
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    if (mp_ui_text_dialog(ui, "rename", &open, "Rename screenshot", name, sizeof(name), NULL))
      mp_story_action("rename", "saved as %s", name);
  }
}

MP_STORY(mp_ui_text_dialog, wifi_password, 960, 720, "A Wi-Fi password, shown as asterisks, Connect as the confirm legend") {
  static bool open = true;
  static char password[64] = "correct horse";
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_text_dialog(ui, "password", &open, "Password for Home-5G", password, sizeof(password),
                      &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .kind = MP_UI_TEXT_PASSWORD,
                                                .confirm = "Connect"});
  }
}

MP_STORY(mp_ui_info_dialog, overlong_text, 960, 720, "Text longer than five lines ends in dots inside the dialog (2.17.0)") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_info_dialog(ui, "info", &open, "Format memory card",
                      "The connection to the artwork service was lost three times in a row while downloading. The 123 games "
                       "already done keep their artwork and nothing else on the card was changed. Check that Wi-Fi "
                       "is on and the network reaches the internet, then start the download again from the "
                       "library; it continues where it stopped. If it keeps failing, the service may be busy: try "
                       "again later today, or switch to another network that is not behind a captive portal.");
  }
}

MP_STORY(mp_ui_action_dialog, longest_message, 960, 720, "A message longer than eight lines ends in dots above the buttons (2.17.0)") {
  static bool open = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    storage_screen_begin(ui);
    mp_ui_action_dialog(ui, "error", &open,
                        &(mp_ui_action_dialog_props){.size = sizeof(mp_ui_action_dialog_props),
                                                     .title = "Artwork not downloaded",
                                                     .message = "The connection to the artwork service was lost three times in a row while downloading. The 123 games "
                       "already done keep their artwork and nothing else on the card was changed. Check that Wi-Fi "
                       "is on and the network reaches the internet, then start the download again from the "
                       "library; it continues where it stopped. If it keeps failing, the service may be busy: try "
                       "again later today, or switch to another network that is not behind a captive portal." " " "The connection to the artwork service was lost three times in a row while downloading. The 123 games "
                       "already done keep their artwork and nothing else on the card was changed. Check that Wi-Fi "
                       "is on and the network reaches the internet, then start the download again from the "
                       "library; it continues where it stopped. If it keeps failing, the service may be busy: try "
                       "again later today, or switch to another network that is not behind a captive portal.",
                                                     .back = "Close"});
  }
}
