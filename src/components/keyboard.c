/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* TextField and its Keyboard (PocketKeys): a row that opens a docked on-screen keyboard as a modal layer. The
 * editing rules follow MinPocket's v1 PocketKeys keyboard: four layouts and a PIN pad, accents on a held A, letter
 * suggestions, text focus and selection on L2, copy, cut and paste, X delete with repeat, R2 space, L/R layouts,
 * Start to confirm, Select for help and (held) to reveal a password. One keyboard is open at a time; its state is
 * the engine's and is erased when it closes.
 * Licence: the rules and tables ported from the v1 keyboard (MinPocket native/sdk/keyboard/keyboard.c, GPL-2.0-only)
 * are relicensed to LGPL-2.1-only here by their copyright holder (decision of 2026-12-06). */
#include "components-internal.h"
#include "../core/canvas.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum {
  MAX = 255,        /* bytes of text, as v1 */
  KEY_W = 63,       /* key size and gap at 960x720 */
  KEY_H = 51,
  SYMBOL_W = 53,
  GAP = 6,
  STEP = KEY_W + GAP,
  ROW_STEP = KEY_H + GAP,
  CELL = 53, /* accent picker cell */
  DOCK_W = 716,
  DOCK_H = 240,
  KEYS_TOP = 17, /* first key row below the dock's top */
  FIELD_TOP = 119,
  FIELD_W = 512,
  BOX_W = 474,
  TEXT_W = 445, /* visible text in the box */
};
#define ACCENT_HOLD_US 400000u
#define L2_HOLD_US 300000u
#define REVEAL_HOLD_US 300000u
#define DELETE_DELAY_US 375000u
#define DELETE_INTERVAL_US 65000u
#define DOUBLE_TAP_US 280000u
#define REPEATED_US 200000u /* a direction delivered this long after its press is the engine's hold-to-repeat */
#define NOTICE_US 1500000u

static const char *const layouts[4][3] = {{"qwertyuiop", "asdfghjkl", "zxcvbnm."},
                                          {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM."},
                                          {"789", "456", "1230"},
                                          {"!@#$%^&*()", "-_=+[]{}<>", "`~\\|;:'\",./?"}};
static const char *const accents[26] = {
    ['a' - 'a'] = "áàâäãåæ", ['c' - 'a'] = "çćč",   ['e' - 'a'] = "éèêëē", ['i' - 'a'] = "íìîïī",
    ['l' - 'a'] = "ł",       ['n' - 'a'] = "ñń",    ['o' - 'a'] = "óòôöõøœ", ['s' - 'a'] = "śš",
    ['u' - 'a'] = "úùûüū",   ['y' - 'a'] = "ýÿ",    ['z' - 'a'] = "źżž"};
static const char *const capitals[26] = {
    ['a' - 'a'] = "ÁÀÂÄÃÅÆ", ['c' - 'a'] = "ÇĆČ",   ['e' - 'a'] = "ÉÈÊËĒ", ['i' - 'a'] = "ÍÌÎÏĪ",
    ['l' - 'a'] = "Ł",       ['n' - 'a'] = "ÑŃ",    ['o' - 'a'] = "ÓÒÔÖÕØŒ", ['s' - 'a'] = "ŚŠ",
    ['u' - 'a'] = "ÚÙÛÜŪ",   ['y' - 'a'] = "ÝŸ",    ['z' - 'a'] = "ŹŻŽ"};

struct mp_ui__keyboard {
  mp_ui_id field; /* the open TextField's row, 0 = closed */
  uint8_t kind;
  unsigned limit; /* bytes the field's buffer holds */
  char value[MAX + 1];
  unsigned cursor, anchor;
  bool select_all, selecting, text_focus, collapse, reveal;
  unsigned layout, row, col;
  char predicted[4];
  int suggestion;
  uint64_t suggested_at;
  const char *picker;
  unsigned picker_index;
  char pending; /* letter waiting for A's release or its hold */
  uint64_t pending_since;
  int help; /* page, -1 = closed */
  int last_direction;
  uint64_t word_at;
  unsigned word_origin;
  bool l2_down, select_down, x_down;
  uint64_t l2_since, select_since, x_next;
  char error[128];
  const char *notice;
  uint64_t notice_until;
  char clipboard[MAX + 1]; /* kept between openings, erased with the engine */
  bool floating;   /* 2.7.0 mp_ui_keyboard(): keys only, editing at the end of the text */
  bool leaving;    /* floating, closed: still drawn while it slides down */
  mp_ui_id back;   /* floating: the element focused before it opened */
};
typedef struct mp_ui__keyboard keyboard;

static void erase(void *buffer, size_t bytes) {
  volatile unsigned char *p = buffer;
  while (bytes--)
    *p++ = 0;
}

void mp_ui__keyboard_free(mp_ui *ui) {
  if (!ui->keyboard)
    return;
  erase(ui->keyboard, sizeof(*ui->keyboard));
  free(ui->keyboard);
  ui->keyboard = NULL;
}

/* ---- Editing (v1 PocketKeys rules) ---- */

static unsigned next(const char *value, unsigned offset) {
  if (value[offset])
    while (((unsigned char)value[++offset] & 0xc0) == 0x80) {
    }
  return offset;
}

static unsigned previous(const char *value, unsigned offset) {
  if (offset)
    while (((unsigned char)value[--offset] & 0xc0) == 0x80 && offset) {
    }
  return offset;
}

static unsigned lower(unsigned a, unsigned b) { return a < b ? a : b; }
static unsigned higher(unsigned a, unsigned b) { return a > b ? a : b; }
static bool secret(const keyboard *k) { return k->kind == MP_UI_TEXT_PASSWORD || k->kind == MP_UI_TEXT_PIN; }

static void clear_popups(keyboard *k) {
  memset(k->predicted, 0, sizeof(k->predicted));
  k->suggestion = -1;
  k->picker = NULL;
  k->pending = 0;
}

static void range(const keyboard *k, unsigned *start, unsigned *end) {
  *start = *end = k->cursor;
  if (k->select_all) {
    *start = 0;
    *end = (unsigned)strlen(k->value);
  } else if (k->selecting) {
    *start = lower(k->anchor, k->cursor);
    *end = higher(k->anchor, k->cursor);
  }
}

static bool replace(keyboard *k, unsigned start, unsigned end, const char *input) {
  size_t length = strlen(input), current = strlen(k->value);
  if (current - (end - start) + length > k->limit)
    return false;
  if (k->kind == MP_UI_TEXT_PIN && strspn(input, "0123456789") != length)
    return false;
  memmove(k->value + start + length, k->value + end, current - end + 1);
  memcpy(k->value + start, input, length);
  k->cursor = start + (unsigned)length;
  size_t now = strlen(k->value);
  erase(k->value + now + 1, MAX - now);
  k->anchor = k->cursor;
  k->select_all = false;
  k->last_direction = -1;
  k->error[0] = 0;
  return true;
}

static void insert(keyboard *k, const char *input) {
  unsigned start, end;
  range(k, &start, &end);
  replace(k, start, end, input);
}

static bool word(char c) { return (unsigned char)c >= 128 || isalnum((unsigned char)c) || c == '_'; }

static unsigned word_edge(const char *value, unsigned offset, int direction) {
  if (direction > 0) {
    while (value[offset] && word(value[offset]))
      offset = next(value, offset);
    while (value[offset] && !word(value[offset]))
      offset = next(value, offset);
  } else {
    while (offset && !word(value[previous(value, offset)]))
      offset = previous(value, offset);
    while (offset && word(value[previous(value, offset)]))
      offset = previous(value, offset);
  }
  return offset;
}

static void backspace(keyboard *k) {
  unsigned start, end;
  range(k, &start, &end);
  if (start == end)
    start = k->text_focus || k->selecting ? word_edge(k->value, end, -1) : previous(k->value, end);
  replace(k, start, end, "");
  clear_popups(k);
}

/* Four likely next letters after the word before the cursor (v1's small table, not a dictionary). */
static void predict(keyboard *k) {
  if (k->layout > 1 || secret(k) || !k->cursor)
    return;
  unsigned end = k->cursor, begin = end;
  while (begin && ((k->value[begin - 1] >= 'a' && k->value[begin - 1] <= 'z') ||
                   (k->value[begin - 1] >= 'A' && k->value[begin - 1] <= 'Z')))
    begin--;
  if (begin == end)
    return;
  static const char *const following[] = {"ntrp", "eair", "ohea", "eias", "rnsd", "orea", "heor", "eait", "notsa",
                                          "uoea", "eion", "eail", "eaoi", "gteds", "unrl", "lpre", "ueia", "eiao",
                                          "thei", "hieo", "nrst", "eia",  "hioa", "tpie", "seoa", "eia"};
  static const struct {
    const char *prefix, *letters;
  } context[] = {{"a", "nprst"}, {"ap", "prlo"}, {"app", "lreo"}, {"appl", "eyia"}, {"th", "eair"}, {"the", "irsm"},
                 {"in", "gdat"}, {"re", "sadt"}, {"qu", "ieao"},   {"min", "ieud"},  {"pock", "eist"}};
  int last = tolower((unsigned char)k->value[end - 1]);
  const char *ranking = following[last - 'a'];
  for (unsigned i = 0; i < sizeof(context) / sizeof(context[0]); i++)
    if (strlen(context[i].prefix) == end - begin && !strncasecmp(context[i].prefix, k->value + begin, end - begin))
      ranking = context[i].letters;
  unsigned count = 0;
  const char *sources[] = {ranking, "etaoinshrdlucmfwypvbgkjqxz"};
  for (unsigned i = 0; i < 2 && count < 4; i++)
    for (const char *p = sources[i]; *p && count < 4; p++)
      if (*p != last && !memchr(k->predicted, *p, count))
        k->predicted[count++] = *p;
  if (k->layout == 1)
    for (unsigned i = 0; i < count; i++)
      k->predicted[i] = (char)toupper((unsigned char)k->predicted[i]);
}

static void type(keyboard *k, char letter) {
  char value[] = {letter, 0};
  clear_popups(k);
  insert(k, value);
  if (isalpha((unsigned char)letter))
    predict(k);
}

static unsigned row_length(const keyboard *k, unsigned row) { return (unsigned)strlen(layouts[k->layout][row]); }
static int key_width(unsigned layout) { return layout == 3 ? SYMBOL_W : KEY_W; }

/* Left edge of a key, the row centred in the screen (v1: centred in 960, rounded down). */
static int key_x(const mp_ui *ui, unsigned layout, unsigned row, unsigned col) {
  int count = (int)strlen(layouts[layout][row]), w = key_width(layout);
  int total = count * w + (count - 1) * GAP;
  return (ui->width - total) / 2 + (int)col * (w + GAP);
}

static void move_key(const mp_ui *ui, keyboard *k, mp_ui_action direction) {
  unsigned length = row_length(k, k->row);
  if (direction == MP_UI_ACT_LEFT || direction == MP_UI_ACT_RIGHT) {
    k->col = (k->col + (direction == MP_UI_ACT_LEFT ? length - 1 : 1)) % length;
    return;
  }
  int x = key_x(ui, k->layout, k->row, k->col);
  k->row = (k->row + (direction == MP_UI_ACT_UP ? 2 : 1)) % 3;
  int nearest = 1 << 30;
  for (unsigned col = 0; layouts[k->layout][k->row][col]; col++) {
    int distance = abs(key_x(ui, k->layout, k->row, col) - x);
    if (distance < nearest)
      k->col = col, nearest = distance;
  }
}

static void select_text(keyboard *k) {
  if (k->selecting)
    return;
  k->anchor = k->cursor;
  k->select_all = false;
  k->selecting = true;
  clear_popups(k);
}

static unsigned count_points(const char *s) {
  unsigned total = 0;
  for (unsigned offset = 0; s[offset]; offset = next(s, offset))
    total++;
  return total;
}

static void direction(const mp_ui *ui, keyboard *k, mp_ui_action key, bool repeated, uint64_t now) {
  bool horizontal = key == MP_UI_ACT_LEFT || key == MP_UI_ACT_RIGHT;
  if (k->help >= 0) {
    if (!repeated && horizontal)
      k->help = (k->help + (key == MP_UI_ACT_LEFT ? 4 : 1)) % 5;
    return;
  }
  if (k->l2_down)
    select_text(k);
  if (k->selecting || k->text_focus) {
    if (horizontal) {
      int step = key == MP_UI_ACT_LEFT ? -1 : 1;
      k->select_all = false;
      if (!repeated && !k->selecting && k->last_direction == (int)key && now - k->word_at <= DOUBLE_TAP_US) {
        k->cursor = word_edge(k->value, k->word_origin, step);
        k->last_direction = -1;
      } else {
        k->last_direction = !repeated && !k->selecting ? (int)key : -1;
        k->word_at = now;
        k->word_origin = k->cursor;
        k->cursor = step < 0 ? previous(k->value, k->cursor) : next(k->value, k->cursor);
      }
    }
    return; /* one field: Up/Down have no other field to move to */
  }
  if (k->picker) {
    unsigned total = count_points(k->picker);
    if (horizontal)
      k->picker_index = (k->picker_index + (key == MP_UI_ACT_LEFT ? total - 1 : 1)) % total;
    return;
  }
  k->pending = 0;
  if (k->predicted[0] && !repeated && (k->suggestion != (int)key || now - k->suggested_at > DOUBLE_TAP_US)) {
    k->suggestion = (int)key;
    k->suggested_at = now;
    return;
  }
  clear_popups(k);
  move_key(ui, k, key);
}

static const char *alternatives(const keyboard *k, char letter) {
  if (k->layout > 1)
    return NULL;
  if (letter == '.')
    return ",?!:'-_";
  unsigned index = (unsigned)(tolower((unsigned char)letter) - 'a');
  return index < 26 ? (k->layout ? capitals[index] : accents[index]) : NULL;
}

static void notice(keyboard *k, const char *text, uint64_t now) {
  k->notice = text;
  k->notice_until = now + NOTICE_US;
}

/* A copies, Y cuts, B pastes (the keyboard's clipboard; copy and cut are off in secret fields). */
static void clipboard(keyboard *k, mp_ui_action key, uint64_t now) {
  unsigned start, end;
  range(k, &start, &end);
  if (key == MP_UI_ACT_BACK) {
    if (k->clipboard[0] && replace(k, start, end, k->clipboard))
      notice(k, "Pasted", now);
    return;
  }
  if (secret(k) || start == end)
    return;
  erase(k->clipboard, sizeof(k->clipboard));
  memcpy(k->clipboard, k->value + start, end - start);
  if (key == MP_UI_ACT_INFO)
    replace(k, start, end, "");
  notice(k, key == MP_UI_ACT_INFO ? "Cut" : "Copied", now);
}

static void close_keyboard(keyboard *k) {
  char saved[MAX + 1];
  memcpy(saved, k->clipboard, sizeof(saved));
  erase(k, sizeof(*k));
  memcpy(k->clipboard, saved, sizeof(saved));
  erase(saved, sizeof(saved));
  k->help = -1;
  k->suggestion = -1;
  k->last_direction = -1;
}

static keyboard *open_keyboard(mp_ui *ui, mp_ui_id field, const char *text, size_t capacity,
                               const mp_ui_text_field_props *p) {
  if (!ui->keyboard && !(ui->keyboard = calloc(1, sizeof(*ui->keyboard))))
    return NULL;
  keyboard *k = ui->keyboard;
  close_keyboard(k);
  k->field = field;
  k->kind = p->kind;
  k->limit = (unsigned)(capacity - 1 < MAX ? capacity - 1 : MAX);
  size_t length = strnlen(text, capacity);
  if (length <= k->limit && !(k->kind == MP_UI_TEXT_PIN && strspn(text, "0123456789") != length))
    memcpy(k->value, text, length);
  k->cursor = k->anchor = (unsigned)strlen(k->value);
  k->select_all = p->select_all && k->value[0];
  k->layout = k->kind == MP_UI_TEXT_PIN ? 2 : 0;
  return k;
}

/* Start: check with the field's validate, then commit and close (true), or show its message and stay open. */
static bool confirm(keyboard *k, char *text, const mp_ui_text_field_props *p) {
  const char *message = p->validate ? p->validate(p->user, k->value) : NULL;
  if (message) {
    size_t n = strlen(message);
    n = n < sizeof(k->error) - 1 ? n : sizeof(k->error) - 1;
    memcpy(k->error, message, n);
    k->error[n] = 0;
    return false;
  }
  memcpy(text, k->value, strlen(k->value) + 1);
  close_keyboard(k);
  return true;
}

/* Hold gestures and releases: A held for accents, X held to repeat, L2 held for selection, Select held to reveal. */
static void holds(mp_ui *ui, keyboard *k, uint64_t now) {
  uint64_t since = 0;
  if (k->pending) {
    if (!mp_ui_action_down(ui, MP_UI_ACT_ACCEPT, &since)) {
      type(k, k->pending);
    } else if (now >= k->pending_since + ACCENT_HOLD_US) {
      const char *options = alternatives(k, k->pending);
      clear_popups(k);
      k->picker = options;
      k->picker_index = 0;
    } else {
      mp_ui__wake_at(ui, k->pending_since + ACCENT_HOLD_US);
    }
  }
  if (k->x_down) {
    if (!mp_ui_action_down(ui, MP_UI_ACT_SECONDARY, &since) || k->help >= 0) {
      k->x_down = false;
    } else {
      if (now >= k->x_next) {
        backspace(k);
        k->x_next = now + DELETE_INTERVAL_US;
      }
      mp_ui__wake_at(ui, k->x_next);
    }
  }
  if (k->l2_down) {
    if (!mp_ui_action_down(ui, MP_UI_ACT_L2, &since)) {
      k->l2_down = false;
      if (k->selecting) {
        k->cursor = higher(k->anchor, k->cursor);
        k->selecting = k->text_focus = false;
      } else if (!k->collapse && k->help < 0) {
        k->text_focus = !k->text_focus;
        clear_popups(k);
      }
    } else if (now >= k->l2_since + L2_HOLD_US) {
      if (k->help < 0)
        select_text(k);
    } else {
      mp_ui__wake_at(ui, k->l2_since + L2_HOLD_US);
    }
  }
  if (k->select_down) {
    if (!mp_ui_action_down(ui, MP_UI_ACT_SELECT, &since)) {
      k->select_down = false;
      if (k->reveal)
        k->reveal = false;
      else if (k->help >= 0)
        k->help = -1;
      else
        k->help = k->selecting ? 2 : k->text_focus ? 1 : k->picker || k->predicted[0] ? 3 : secret(k) ? 4 : 0;
    } else if (k->kind == MP_UI_TEXT_PASSWORD && k->help < 0) {
      if (now >= k->select_since + REVEAL_HOLD_US)
        k->reveal = true;
      else
        mp_ui__wake_at(ui, k->select_since + REVEAL_HOLD_US);
    }
  }
  if (k->notice && now >= k->notice_until)
    k->notice = NULL;
  else if (k->notice)
    mp_ui__wake_at(ui, k->notice_until);
}

static const uint8_t keyboard_actions[] = {MP_UI_ACT_UP,        MP_UI_ACT_DOWN,      MP_UI_ACT_LEFT,      MP_UI_ACT_RIGHT,
                                           MP_UI_ACT_ACCEPT,    MP_UI_ACT_BACK,      MP_UI_ACT_SECONDARY, MP_UI_ACT_INFO,
                                           MP_UI_ACT_PAGE_PREV, MP_UI_ACT_PAGE_NEXT, MP_UI_ACT_MENU,      MP_UI_ACT_SELECT,
                                           MP_UI_ACT_L2,        MP_UI_ACT_R2};

/* One button press routed to the keyboard. Returns 1 to commit, -1 to cancel, 0 to stay open. */
static int press(mp_ui *ui, keyboard *k, mp_ui_action key, char *text, const mp_ui_text_field_props *p) {
  uint64_t now = ui->now_us, since = now;
  if (key <= MP_UI_ACT_RIGHT) {
    mp_ui_action_down(ui, key, &since);
    direction(ui, k, key, now >= since + REPEATED_US, now);
    return 0;
  }
  if (key == MP_UI_ACT_SELECT) {
    k->select_down = true;
    k->select_since = now;
    return 0;
  }
  if (k->help >= 0) {
    if (key == MP_UI_ACT_BACK)
      k->help = -1;
    return 0;
  }
  if (k->l2_down && (key == MP_UI_ACT_ACCEPT || key == MP_UI_ACT_BACK || key == MP_UI_ACT_SECONDARY ||
                     key == MP_UI_ACT_INFO))
    select_text(k);
  switch (key) {
  case MP_UI_ACT_ACCEPT:
    if (k->selecting) {
      clipboard(k, key, now);
    } else if (!k->text_focus && k->picker) {
      unsigned offset = 0;
      for (unsigned i = 0; i < k->picker_index; i++)
        offset = next(k->picker, offset);
      char value[5] = {0};
      memcpy(value, k->picker + offset, next(k->picker, offset) - offset);
      insert(k, value);
      clear_popups(k);
    } else if (!k->text_focus) {
      char letter = layouts[k->layout][k->row][k->col];
      if (k->suggestion >= 0) {
        static const uint8_t order[] = {MP_UI_ACT_UP, MP_UI_ACT_DOWN, MP_UI_ACT_LEFT, MP_UI_ACT_RIGHT};
        for (unsigned i = 0; i < 4; i++)
          if (order[i] == k->suggestion)
            letter = k->predicted[i];
        for (unsigned row = 0; row < 3; row++) {
          const char *found = strchr(layouts[k->layout][row], letter);
          if (found) {
            k->row = row;
            k->col = (unsigned)(found - layouts[k->layout][row]);
            break;
          }
        }
        type(k, letter);
      } else if (alternatives(k, letter)) {
        k->pending = letter;
        k->pending_since = now;
        mp_ui_action_down(ui, MP_UI_ACT_ACCEPT, NULL); /* its release types the letter */
        mp_ui__wake_at(ui, now + ACCENT_HOLD_US);
      } else {
        type(k, letter);
      }
    }
    break;
  case MP_UI_ACT_BACK:
    if (k->selecting)
      clipboard(k, key, now);
    else if (k->picker)
      clear_popups(k);
    else
      return -1;
    break;
  case MP_UI_ACT_SECONDARY:
    backspace(k);
    k->x_down = true;
    k->x_next = now + DELETE_DELAY_US;
    mp_ui_action_down(ui, MP_UI_ACT_SECONDARY, NULL);
    mp_ui__wake_at(ui, k->x_next);
    break;
  case MP_UI_ACT_INFO:
    if (k->selecting)
      clipboard(k, key, now);
    break;
  case MP_UI_ACT_PAGE_PREV:
  case MP_UI_ACT_PAGE_NEXT:
    if (!k->text_focus && !k->selecting && k->kind != MP_UI_TEXT_PIN) {
      k->layout = (k->layout + (key == MP_UI_ACT_PAGE_PREV ? 3 : 1)) % 4;
      k->row = k->col = 0;
      clear_popups(k);
    }
    break;
  case MP_UI_ACT_L2:
    if (k->floating)
      break; /* no text focus or selection: the text is the screen's */
    k->collapse = k->select_all;
    k->select_all = false;
    if (k->collapse)
      k->cursor = (unsigned)strlen(k->value);
    k->l2_down = true;
    k->l2_since = now;
    mp_ui_action_down(ui, MP_UI_ACT_L2, NULL);
    mp_ui__wake_at(ui, now + L2_HOLD_US);
    break;
  case MP_UI_ACT_R2:
    if (!k->text_focus && !k->selecting && k->kind != MP_UI_TEXT_PIN) {
      clear_popups(k);
      insert(k, " ");
    }
    break;
  case MP_UI_ACT_MENU:
    if (k->floating)
      return 1;
    return confirm(k, text, p) ? 1 : 0;
  default:
    break;
  }
  return 0;
}

/* ---- Drawing ---- */

static void px_box(mp_ui *ui, const char *key, unsigned index, int w, int h) {
  mp_ui_open(ui, key, index, ST(.w = MP_UI_PX(w > 0 ? w : 0), .h = MP_UI_PX(h > 0 ? h : 0)));
  mp_ui_close(ui);
}

/* A key: its face and a darker edge below, accent when focused, quieter while the keys are not in use. */
static void key_face(mp_ui *ui, const char *key, unsigned index, int w, const char *label, bool active, bool dimmed) {
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(w), .h = MP_UI_PX(KEY_H)));
  mp_ui_open(ui, "face", 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(KEY_H - 2), .justify = MP_UI_ALIGN_CENTER,
                .align = MP_UI_ALIGN_CENTER, .type = MP_UI_T_SM,
                .bg = active ? MP_UI_C_ACCENT : dimmed ? MP_UI_C_BG : MP_UI_C_INPUT,
                .fg = active ? MP_UI_C_ACCENT_FG : dimmed ? MP_UI_C_BORDER_STRONG : MP_UI_C_FG));
  mp_ui_text(ui, "label", label, ST(.lines = 1));
  mp_ui_close(ui);
  mp_ui_open(ui, "edge", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(2), .bg = MP_UI_C_SURFACE_2));
  mp_ui_close(ui);
  mp_ui_close(ui);
}

/* The text as shown: '*' per character for a hidden secret; offsets of the cursor and the range mapped to it. */
static void shown_text(const keyboard *k, char *out, unsigned *cursor, unsigned *start, unsigned *end) {
  range(k, start, end);
  *cursor = k->cursor;
  if (!secret(k) || k->reveal) {
    memcpy(out, k->value, strlen(k->value) + 1);
    return;
  }
  unsigned length = 0, n = (unsigned)strlen(k->value), map_c = 0, map_s = 0, map_e = 0;
  for (unsigned i = 0;; i = next(k->value, i)) {
    if (i == k->cursor)
      map_c = length;
    if (i == *start)
      map_s = length;
    if (i == *end)
      map_e = length;
    if (i >= n)
      break;
    out[length++] = '*';
  }
  out[length] = 0;
  *cursor = map_c, *start = map_s, *end = map_e;
}

static int width_of(const mp_ui *ui, const char *s, unsigned from, unsigned to) {
  char piece[MAX + 1];
  memcpy(piece, s + from, to - from);
  piece[to - from] = 0;
  int w = mp_ui__text_px(ui, piece, MP_UI_T_MD);
  erase(piece, sizeof(piece));
  return w;
}

static void text_piece(mp_ui *ui, const char *key, const char *s, unsigned from, unsigned to, uint8_t bg) {
  if (to <= from)
    return;
  char piece[MAX + 1];
  memcpy(piece, s + from, to - from);
  piece[to - from] = 0;
  /* 2.14.1: as tall as its line (32 px at the field's type), so a selection's highlight covers the text it holds. */
  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_ROW, .align = MP_UI_ALIGN_CENTER, .bg = bg));
  mp_ui_text(ui, "text", piece, ST(.lines = 1));
  mp_ui_close(ui);
  erase(piece, sizeof(piece));
}

static void field_panel(mp_ui *ui, const keyboard *k, const char *title, const char *label) {
  char value[MAX + 1];
  unsigned cursor, start, end;
  shown_text(k, value, &cursor, &start, &end);
  /* Scroll so the cursor stays in view (v1). */
  unsigned first = 0, last = (unsigned)strlen(value);
  while (first < cursor && width_of(ui, value, first, cursor) > TEXT_W)
    first = next(value, first);
  while (last > first && width_of(ui, value, first, last) > TEXT_W + 2)
    last = previous(value, last);
  start = lower(higher(first, start), last);
  end = lower(higher(first, end), last);
  cursor = lower(higher(first, cursor), last);
  MP_UI_ROW(ui, "field", .w = MP_UI_PX(FIELD_W), .bg = MP_UI_C_BG, .border = MP_UI_B_1,
            .border_color = MP_UI_C_BORDER) {
    px_box(ui, "bar", 0, 3, 0);
    mp_ui_open(ui, "bar", 1, ST(.w = MP_UI_PX(3), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT));
    mp_ui_close(ui);
    MP_UI_COL(ui, "body", .w = MP_UI_GROW(1), .pl = MP_UI_SP_4, .pr = MP_UI_SP_4, .pt = MP_UI_SP_3, .pb = MP_UI_SP_4,
              .gap = MP_UI_SP_1) {
      mp_ui_text(ui, "title", title, ST(.type = MP_UI_T_MD, .fg = MP_UI_C_ACCENT, .lines = 1,
                                        .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      mp_ui_text(ui, "label", label,
                 ST(.type = MP_UI_T_XS, .fg = MP_UI_C_FG_MUTED, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      MP_UI_ROW(ui, "box", .w = MP_UI_PX(BOX_W), .h = MP_UI_PX(57), .pl = MP_UI_SP_2_5, .align = MP_UI_ALIGN_CENTER,
                .clip = 1, .bg = MP_UI_C_SURFACE_2, .border = MP_UI_B_1, .border_color = MP_UI_C_ACCENT,
                .type = MP_UI_T_MD) {
        if (start < end) {
          text_piece(ui, "before", value, first, start, MP_UI_C_NONE);
          text_piece(ui, "selected", value, start, end, MP_UI_C_SELECTION);
          text_piece(ui, "after", value, end, last, MP_UI_C_NONE);
        } else {
          text_piece(ui, "before", value, first, cursor, MP_UI_C_NONE);
          mp_ui_open(ui, "caret", 0, ST(.w = MP_UI_PX(2), .h = MP_UI_PX(30), .bg = MP_UI_C_ACCENT));
          mp_ui_close(ui);
          text_piece(ui, "after", value, cursor, last, MP_UI_C_NONE);
        }
      }
      if (k->error[0])
        mp_ui_text(ui, "error", k->error, ST(.fg = MP_UI_C_DANGER, .lines = 2, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      else if (k->notice)
        mp_ui_text(ui, "notice", k->notice, ST(.fg = MP_UI_C_FG_MUTED, .lines = 1));
    }
  }
  erase(value, sizeof(value));
}

typedef struct hint {
  uint16_t glyph;
  const char *label;
} hint;

/* Pixels to move a glyph down so its drawn part, not its box, is centred: the rectangular button glyphs (L2, R2,
 * Start, Select) sit higher in their 28-pixel box than the round ones. */
static int glyph_drop(uint16_t glyph) {
  int w = 0, h = 0;
  const uint32_t *rows = mp_ui__icon_mask(glyph, &w, &h);
  if (!rows || h <= 0)
    return 0;
  int top = 0, bottom = h - 1;
  while (top < h && !rows[top])
    ++top;
  while (bottom > top && !rows[bottom])
    --bottom;
  return top < h ? ((h - 1 - bottom) - top) / 2 : 0;
}

/* Hints: a glyph and its label, centred on one line. The label is raised so its capitals, not its box, sit on the
 * glyph's centre line (the legend bar's rule). spread spaces them evenly across the row's whole width. */
static void hints(mp_ui *ui, const char *key, const hint *items, unsigned count, bool spread) {
  int scale = mp_ui_theme_type_scale(ui->theme, MP_UI_T_XS);
  uint16_t raise = (uint16_t)((2 * MP_UI__GLYPH_BASELINE - MP_UI__CAP_ROWS - MP_UI__GLYPH_HEIGHT) * scale);
  MP_UI_ROW(ui, key, .w = spread ? MP_UI_GROW(1) : MP_UI_FIT, .gap = MP_UI_SP_2, .align = MP_UI_ALIGN_CENTER,
            .type = MP_UI_T_XS) {
    for (unsigned i = 0; i < count; ++i) {
      if (spread && i) {
        mp_ui_open(ui, "between", i, ST(.w = MP_UI_GROW(1)));
        mp_ui_close(ui);
      }
      mp_ui_open(ui, "hint", i, ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_1, .align = MP_UI_ALIGN_CENTER));
      if (items[i].glyph) {
        uint16_t drop = (uint16_t)(2 * glyph_drop(items[i].glyph));
        mp_ui_open(ui, "glyph-box", 0, ST(.exact = MP_UI_PX_PAD, .pad_px = {0, 0, drop, 0}));
        mp_ui_icon(ui, "glyph", items[i].glyph, NULL);
        mp_ui_close(ui);
      }
      mp_ui_text(ui, "label", items[i].label, ST(.lines = 1, .exact = MP_UI_PX_PAD, .pad_px = {0, 0, 0, raise}));
      mp_ui_close(ui);
    }
  }
}

static void legends(mp_ui *ui, const keyboard *k, const char *confirm_label, const char *cancel_label) {
  uint16_t a = mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT), b = mp_ui_action_glyph(ui, MP_UI_ACT_BACK);
  hint items[6];
  unsigned n = 0;
  if (k->selecting) {
    if (!secret(k)) {
      items[n++] = (hint){a, "Copy"};
      items[n++] = (hint){MP_UI_GLYPH_Y, "Cut"};
    }
    items[n++] = (hint){b, "Paste"};
    items[n++] = (hint){MP_UI_GLYPH_X, "Delete"};
    items[n++] = (hint){MP_UI_GLYPH_SELECT, "Help"};
  } else if (k->text_focus) {
    items[n++] = (hint){0, "Left / Right Cursor"};
    items[n++] = (hint){MP_UI_GLYPH_X, "Delete word"};
    items[n++] = (hint){MP_UI_GLYPH_L2, "Keys"};
  } else if (k->picker) {
    items[n++] = (hint){a, "Use character"};
    items[n++] = (hint){MP_UI_GLYPH_SELECT, "Help"};
    items[n++] = (hint){b, "Close"};
  } else {
    items[n++] = (hint){a, "Type"};
    if (k->kind != MP_UI_TEXT_PIN)
      items[n++] = (hint){MP_UI_GLYPH_R2, "Space"};
    items[n++] = (hint){MP_UI_GLYPH_X, "Delete"};
    items[n++] = (hint){MP_UI_GLYPH_START, confirm_label};
    items[n++] = (hint){MP_UI_GLYPH_SELECT, "Help"};
    items[n++] = (hint){b, cancel_label};
  }
  hints(ui, "legends", items, n, true);
}

static void dock(mp_ui *ui, const keyboard *k, const char *confirm_label, const char *cancel_label) {
  bool text_mode = k->text_focus || k->selecting;
  MP_UI_ROW(ui, "dock-row", .w = MP_UI_GROW(1), .justify = MP_UI_ALIGN_CENTER) {
    MP_UI_COL(ui, "dock", .w = MP_UI_PX(DOCK_W), .h = MP_UI_PX(DOCK_H), .bg = MP_UI_C_BG, .border = MP_UI_B_1,
              .border_color = MP_UI_C_BORDER, .align = MP_UI_ALIGN_CENTER) {
      mp_ui_open(ui, "accent", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(2), .bg = MP_UI_C_ACCENT));
      mp_ui_close(ui);
      px_box(ui, "pad", 0, 1, KEYS_TOP - 2);
      MP_UI_COL(ui, "keys", .gap = MP_UI_SP_1_5, .align = MP_UI_ALIGN_CENTER) {
        for (unsigned row = 0; row < 3; ++row) {
          mp_ui_open(ui, "row", row, ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_1_5));
          for (unsigned col = 0; layouts[k->layout][row][col]; ++col) {
            char letter[] = {layouts[k->layout][row][col], 0};
            key_face(ui, "key", col, key_width(k->layout), letter, !text_mode && k->row == row && k->col == col,
                     text_mode || k->picker);
          }
          mp_ui_close(ui);
        }
      }
      mp_ui_spacer(ui, "space");
      /* The legends spread between the outer edges of the top row of letters. */
      uint16_t inset = (uint16_t)((DOCK_W - (10 * KEY_W + 9 * GAP)) / 2);
      MP_UI_ROW(ui, "legend-row", .w = MP_UI_GROW(1), .h = MP_UI_PX(44), .justify = MP_UI_ALIGN_CENTER,
                .align = MP_UI_ALIGN_START, .exact = MP_UI_PX_PAD, .pad_px = {inset, inset, 0, 0}) {
        legends(ui, k, confirm_label, cancel_label);
      }
    }
  }
}

/* Places the open element's content at (x, y) of the screen: call inside a full-screen stack layer. */
static void place(mp_ui *ui, const char *key, int x, int y) {
  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  px_box(ui, "y", 0, 1, y);
  mp_ui_open(ui, "line", 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1)));
  px_box(ui, "x", 0, x, 1);
}

static void place_end(mp_ui *ui) {
  mp_ui_close(ui);
  mp_ui_close(ui);
}

static void popups(mp_ui *ui, const keyboard *k, int dock_top) {
  int x = key_x(ui, k->layout, k->row, k->col), y = dock_top + KEYS_TOP + (int)k->row * ROW_STEP;
  if (k->picker) {
    unsigned count = count_points(k->picker);
    int left = x + KEY_W / 2 - (int)count * CELL / 2;
    int lo = (ui->width - DOCK_W) / 2 + 4, hi = (ui->width + DOCK_W) / 2 - 4;
    if (left < lo)
      left = lo;
    if (left + (int)count * CELL > hi)
      left = hi - (int)count * CELL;
    place(ui, "picker-at", left - 3, y - ROW_STEP);
    MP_UI_ROW(ui, "picker", .pl = MP_UI_SP_1, .py = MP_UI_SP_0, .bg = MP_UI_C_BG, .border = MP_UI_B_1,
              .border_color = MP_UI_C_BORDER, .gap = MP_UI_SP_0) {
      unsigned offset = 0;
      for (unsigned i = 0; i < count; ++i) {
        char value[5] = {0};
        unsigned stop = next(k->picker, offset);
        memcpy(value, k->picker + offset, stop - offset);
        offset = stop;
        mp_ui_open(ui, "cell", i, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_PX(CELL), .pt = MP_UI_SP_1));
        key_face(ui, "key", 0, CELL - 3, value, i == k->picker_index, false);
        mp_ui_close(ui);
      }
    }
    place_end(ui);
  } else if (k->predicted[0]) {
    /* The cross of four suggestions around the focused key, kept clear of the legends: a horizontal and a vertical
     * bar, as v1. */
    int anchor = y < dock_top + 68 ? y : dock_top + 68;
    static const uint8_t order[] = {MP_UI_ACT_UP, MP_UI_ACT_DOWN, MP_UI_ACT_LEFT, MP_UI_ACT_RIGHT};
    char letters[5][2] = {{0}};
    for (unsigned i = 0; i < 4; ++i)
      letters[i][0] = k->predicted[i];
    letters[4][0] = layouts[k->layout][k->row][k->col];
    int lit = 4;
    for (int i = 0; i < 4; ++i)
      if (order[i] == k->suggestion)
        lit = i;
    static const int across[3] = {2, 4, 3}, down[3] = {0, 4, 1};
    place(ui, "across-at", x - STEP - 2, anchor - 2);
    MP_UI_ROW(ui, "across", .gap = MP_UI_SP_1_5, .bg = MP_UI_C_BG, .border = MP_UI_B_2,
              .border_color = MP_UI_C_BORDER) {
      for (int i = 0; i < 3; ++i)
        key_face(ui, "key", (unsigned)across[i], KEY_W, letters[across[i]], lit == across[i], false);
    }
    place_end(ui);
    place(ui, "down-at", x - 2, anchor - ROW_STEP - 2);
    MP_UI_COL(ui, "down", .gap = MP_UI_SP_1_5, .bg = MP_UI_C_BG, .border = MP_UI_B_2,
              .border_color = MP_UI_C_BORDER) {
      for (int i = 0; i < 3; ++i)
        key_face(ui, "key", (unsigned)down[i], KEY_W, letters[down[i]], lit == down[i], false);
    }
    place_end(ui);
  }
}

typedef struct help_line {
  const char *buttons, *action;
} help_line;
typedef struct help_page {
  const char *name;
  help_line items[8];
} help_page;
static const help_page help_pages[] = {
    {"Keyboard focus",
     {{"D-pad", "Move between keys. Hold to repeat."},
      {"A", "Type the focused character."},
      {"Hold A", "Open accents or symbols on the period key."},
      {"L / R", "Cycle letters, numbers, and symbols."},
      {"R2", "Insert a space. Keep the same key focused."},
      {"X", "Delete a character. Hold to repeat."},
      {"Start", "Use the action shown in the legend."},
      {"B", "Leave the keyboard: the action shown in the legend."}}},
    {"Text focus",
     {{"Tap L2", "Switch between the keys and the text."},
      {"Left / Right", "Move the cursor one character."},
      {"Double-tap", "Tap Left or Right twice to move one word."},
      {"X", "Delete the previous word."},
      {"Tap L2", "When all text starts selected, move to the end."}}},
    {"Selection mode",
     {{"Hold L2", "Enter selection mode."},
      {"Left / Right", "Extend or shrink the selection."},
      {"A / Y", "Copy or cut the selected text."},
      {"B", "Paste from the keyboard clipboard."},
      {"X", "Delete the selection or previous word."},
      {"Release L2", "Clear the selection and resume typing."},
      {"Password / PIN", "Copy and cut are unavailable in these fields."}}},
    {"Suggestions and pickers",
     {{"D-pad", "Highlight one of the letter suggestions."},
      {"Double-tap", "Tap the same direction twice to move between keys."},
      {"Left / Right", "Browse accents or symbols."},
      {"A", "Use the highlighted character."},
      {"B", "Close the picker."}}},
    {"Passwords and PINs",
     {{"Hold Select", "Reveal a password until you release Select."},
      {"Tap Select", "Open help with the password masked."},
      {"Password", "Letter suggestions are unavailable."},
      {"PIN", "Opens the number pad."}}}};

/* The help names A and B as the buttons that confirm and go back, swapped when B confirms. */
static void help_text(const mp_ui *ui, const char *in, char *out, size_t size) {
  bool swap = mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT) == MP_UI_GLYPH_B;
  size_t n = 0;
  for (size_t i = 0; in[i] && n + 1 < size; ++i) {
    char c = in[i];
    bool alone = (i == 0 || in[i - 1] == ' ') && (in[i + 1] == 0 || in[i + 1] == ' ');
    if (swap && alone && (c == 'A' || c == 'B'))
      c = c == 'A' ? 'B' : 'A';
    out[n++] = c;
  }
  out[n] = 0;
}

static void help(mp_ui *ui, const keyboard *k) {
  const help_page *page = &help_pages[k->help];
  MP_UI_COL(ui, "help", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SCRIM, .align = MP_UI_ALIGN_CENTER,
            .justify = MP_UI_ALIGN_CENTER) {
    MP_UI_COL(ui, "panel", .w = MP_UI_PX(788), .h = MP_UI_PX(620), .bg = MP_UI_C_BG, .border = MP_UI_B_1,
              .border_color = MP_UI_C_BORDER, .px = MP_UI_SP_6, .pb = MP_UI_SP_3) {
      mp_ui_open(ui, "accent", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(2), .bg = MP_UI_C_ACCENT));
      mp_ui_close(ui);
      MP_UI_ROW(ui, "head", .w = MP_UI_GROW(1), .h = MP_UI_PX(60), .align = MP_UI_ALIGN_CENTER) {
        mp_ui_text(ui, "title", "PocketKeys help", ST(.type = MP_UI_T_MD, .fg = MP_UI_C_ACCENT, .lines = 1));
        mp_ui_spacer(ui, "space");
        char number[] = {(char)('1' + k->help), ' ', '/', ' ', '5', 0};
        mp_ui_text(ui, "page", number, ST(.type = MP_UI_T_XS, .fg = MP_UI_C_FG_MUTED, .lines = 1));
      }
      mp_ui_open(ui, "rule", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(1), .bg = MP_UI_C_BORDER));
      mp_ui_close(ui);
      MP_UI_ROW(ui, "name", .w = MP_UI_GROW(1), .h = MP_UI_PX(50), .align = MP_UI_ALIGN_CENTER) {
        mp_ui_text(ui, "text", page->name, ST(.type = MP_UI_T_SM, .lines = 1));
      }
      for (unsigned i = 0; i < 8 && page->items[i].buttons; ++i) {
        char buttons[64], action[128];
        help_text(ui, page->items[i].buttons, buttons, sizeof(buttons));
        help_text(ui, page->items[i].action, action, sizeof(action));
        mp_ui_open(ui, "line", i,
                   ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(52), .align = MP_UI_ALIGN_CENTER,
                      .gap = MP_UI_SP_4, .type = MP_UI_T_XS));
        MP_UI_ROW(ui, "buttons", .w = MP_UI_PX(202), .justify = MP_UI_ALIGN_END) {
          mp_ui_text(ui, "text", buttons, ST(.fg = MP_UI_C_ACCENT, .lines = 1));
        }
        mp_ui_open(ui, "rule", 0, ST(.w = MP_UI_PX(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER));
        mp_ui_close(ui);
        mp_ui_text(ui, "action", action, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
        mp_ui_close(ui);
      }
      mp_ui_spacer(ui, "space");
      mp_ui_open(ui, "rule", 1, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(1), .bg = MP_UI_C_BORDER));
      mp_ui_close(ui);
      MP_UI_ROW(ui, "foot", .w = MP_UI_GROW(1), .pt = MP_UI_SP_3, .align = MP_UI_ALIGN_CENTER) {
        const hint pages[] = {{0, "Left Previous"}, {0, "Right Next"}};
        hints(ui, "pages", pages, 2, false);
        mp_ui_spacer(ui, "space");
        const hint close[] = {{mp_ui_action_glyph(ui, MP_UI_ACT_BACK), "Close"}};
        hints(ui, "close", close, 1, false);
      }
    }
  }
}

/* The open keyboard as a modal layer. Returns 1 when committed, -1 when cancelled. */
static int keyboard_layer(mp_ui *ui, keyboard *k, char *text, const char *label, const mp_ui_text_field_props *p) {
  int result = 0;
  holds(ui, k, ui->now_us);
  mp_ui_open_stack(ui, "keyboard", 0,
                   ST(.layer = MP_UI_LAYER_MODAL, .presence = MP_UI_PRESENCE_FADE, .bg = MP_UI_C_SCRIM_LIGHT,
                      .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  int dock_top = ui->height - DOCK_H;
  MP_UI_COL(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = MP_UI_FOCUSABLE) {
    for (unsigned i = 0; i < sizeof(keyboard_actions); ++i)
      mp_ui_handles(ui, (mp_ui_action)keyboard_actions[i], NULL);
    for (unsigned i = 0; i < sizeof(keyboard_actions) && !result; ++i)
      if (mp_ui_took(ui, (mp_ui_action)keyboard_actions[i]))
        result = press(ui, k, (mp_ui_action)keyboard_actions[i], text, p);
    if (!result) {
      px_box(ui, "top", 0, 1, FIELD_TOP);
      MP_UI_ROW(ui, "field-row", .w = MP_UI_GROW(1), .justify = MP_UI_ALIGN_CENTER) {
        field_panel(ui, k, p->title ? p->title : "PocketKeys", label ? label : "");
      }
      mp_ui_spacer(ui, "space");
      dock(ui, k, p->confirm ? p->confirm : "Done", p->cancel ? p->cancel : "Cancel");
    }
  }
  if (!result) {
    popups(ui, k, dock_top);
    if (k->help >= 0)
      help(ui, k);
  }
  mp_ui_close(ui);
  return result;
}

/* ---- Text dialog: the keyboard without a row ---- */

bool mp_ui_text_dialog(mp_ui *ui, const char *key, bool *open, const char *label, char *text, size_t capacity,
                       const mp_ui_text_field_props *props_in) {
  if (!ui || !open || !text || !capacity)
    return false;
  mp_ui_text_field_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  /* An empty box in the flow carries the dialog's identity; the keyboard itself is a modal layer. */
  mp_ui_open(ui, key, 0, ST(.w = MP_UI_PX(0), .h = MP_UI_PX(0)));
  mp_ui_id id = mp_ui_last_id(ui);
  keyboard *k = ui->keyboard && ui->keyboard->field == id ? ui->keyboard : NULL;
  bool committed = false;
  if (!*open) {
    if (k)
      close_keyboard(k); /* closed by the screen */
  } else {
    if (!k)
      k = open_keyboard(ui, id, text, capacity, &p);
    int result = k ? keyboard_layer(ui, k, text, label, &p) : -1;
    if (result > 0)
      committed = true;
    else if (result < 0 && k)
      close_keyboard(k);
    if (result)
      *open = false;
  }
  mp_ui_close(ui);
  return committed;
}

/* ---- TextField ---- */

bool mp_ui_text_field(mp_ui *ui, const char *key, const char *label, char *text, size_t capacity,
                      const mp_ui_text_field_props *props_in) {
  if (!ui || !text || !capacity)
    return false;
  mp_ui_text_field_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  mp_ui_row_props row_props = {.size = sizeof(row_props), .info = p.info, .disabled = p.disabled};
  bool lit = mp_ui__row_begin(ui, key, &row_props);
  mp_ui_id row = mp_ui_last_id(ui);
  keyboard *k = ui->keyboard && ui->keyboard->field == row ? ui->keyboard : NULL;
  if (!p.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Edit");
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && !k)
      k = open_keyboard(ui, row, text, capacity, &p);
  }
  bool *info = mp_ui__row_info(ui, &row_props);
  mp_ui__row_label(ui, label);
  char shown[MAX + 1];
  size_t length = strnlen(text, capacity - 1);
  if (length > MAX)
    length = MAX;
  if (p.kind != MP_UI_TEXT_PLAIN) {
    unsigned n = 0;
    for (size_t i = 0; i < length; i = next(text, (unsigned)i))
      shown[n++] = '*';
    shown[n] = 0;
  } else {
    memcpy(shown, text, length);
    shown[length] = 0;
  }
  bool empty = !shown[0];
  MP_UI_ROW(ui, "trail", .align = MP_UI_ALIGN_CENTER,
            .fg = empty ? MP_UI_C_FG_SUBTLE : mp_ui__row_value_color(lit, &row_props)) {
    mp_ui_text(ui, "value", empty ? (p.placeholder ? p.placeholder : "") : shown,
               ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .max_w = MP_UI_SZ_FIELD));
  }
  erase(shown, sizeof(shown));
  bool committed = false;
  if (k) {
    int result = keyboard_layer(ui, k, text, label, &p);
    if (result > 0)
      committed = true;
    else if (result < 0)
      close_keyboard(k);
  }
  mp_ui__row_end(ui, label, &row_props, info);
  return committed;
}

/* ---- Floating keyboard (2.7.0, MP_UI_FEATURE_SEARCH): the keys alone, editing the screen's text live ---- */

/* The keys docked drop pixels below their place (sliding), as a modal layer while interactive. Returns 1 on Start,
 * -1 on B, 0 otherwise; *changed when the text changed. */
static int floating_layer(mp_ui *ui, keyboard *k, char *text, const char *confirm_label, const char *cancel_label, int drop,
                          bool interactive,
                          bool *changed) {
  int result = 0;
  if (interactive)
    holds(ui, k, ui->now_us);
  mp_ui_open_stack(ui, "keyboard", 0,
                   ST(.layer = interactive ? MP_UI_LAYER_MODAL : MP_UI_LAYER_TOAST, .clip = 1, .fg = MP_UI_C_FG,
                      .type = MP_UI_T_SM));
  int dock_top = ui->height - DOCK_H + drop;
  MP_UI_COL(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = interactive ? MP_UI_FOCUSABLE : 0) {
    if (interactive) {
      mp_ui_text_field_props none = {.size = sizeof(none)};
      for (unsigned i = 0; i < sizeof(keyboard_actions); ++i)
        mp_ui_handles(ui, (mp_ui_action)keyboard_actions[i], NULL);
      for (unsigned i = 0; i < sizeof(keyboard_actions) && !result; ++i)
        if (mp_ui_took(ui, (mp_ui_action)keyboard_actions[i]))
          result = press(ui, k, (mp_ui_action)keyboard_actions[i], text, &none);
      if (strcmp(text, k->value)) {
        memcpy(text, k->value, strlen(k->value) + 1); /* k->limit keeps it inside the screen's buffer */
        *changed = true;
      }
    }
    px_box(ui, "top", 0, 1, dock_top);
    dock(ui, k, confirm_label, cancel_label);
  }
  if (!result && interactive) {
    popups(ui, k, dock_top);
    if (k->help >= 0)
      help(ui, k);
  }
  mp_ui_close(ui);
  return result;
}

int mp_ui_keyboard(mp_ui *ui, const char *key, bool *shown, char *text, size_t capacity,
                   const mp_ui_keyboard_props *props_in) {
  if (!ui || !shown || !text || !capacity)
    return MP_UI_KEYBOARD_IDLE;
  mp_ui_keyboard_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  const char *confirm_label = p.confirm ? p.confirm : "Done", *cancel_label = p.cancel ? p.cancel : "Cancel";
  /* An empty box in the flow carries the keyboard's identity; the keys are a layer. */
  mp_ui_open(ui, key, 0, ST(.w = MP_UI_PX(0), .h = MP_UI_PX(0)));
  mp_ui_id id = mp_ui_last_id(ui);
  keyboard *k = ui->keyboard && ui->keyboard->field == id ? ui->keyboard : NULL;
  float up = mp_ui_animate(ui, "slide", 0, *shown ? 1.0f : 0.0f, MP_UI_SPRING_SNAPPY);
  if (up < 0)
    up = 0;
  if (up > 1)
    up = 1;
  int drop = (int)((1.0f - up) * (DOCK_H + 8) + 0.5f);
  int event = MP_UI_KEYBOARD_IDLE;
  if (*shown) {
    if (k && k->leaving) {
      close_keyboard(k); /* shown again while it slid down: start over from the screen's text */
      k = NULL;
    }
    if (!k) {
      mp_ui_id back = mp_ui_focused(ui);
      mp_ui_text_field_props none = {.size = sizeof(none)};
      if ((k = open_keyboard(ui, id, text, capacity, &none))) {
        k->floating = true;
        k->back = back;
      }
    }
    if (k) {
      if (strcmp(text, k->value)) { /* the screen changed its text: take it, editing at its end */
        size_t n = strnlen(text, k->limit);
        memcpy(k->value, text, n);
        k->value[n] = 0;
        k->cursor = k->anchor = (unsigned)n;
        clear_popups(k);
      }
      bool changed = false;
      int result = floating_layer(ui, k, text, confirm_label, cancel_label, drop, true, &changed);
      if (changed)
        event = MP_UI_KEYBOARD_CHANGED;
      if (result) {
        event = result > 0 ? MP_UI_KEYBOARD_CONFIRMED : MP_UI_KEYBOARD_CANCELLED;
        *shown = false;
        k->leaving = true;
        k->help = -1;
        clear_popups(k);
        if (k->back)
          mp_ui_focus(ui, k->back);
      }
    }
  } else if (k) {
    k->leaving = true;
    if (drop < DOCK_H + 8) {
      bool changed = false;
      floating_layer(ui, k, text, confirm_label, cancel_label, drop, false, &changed);
    } else {
      close_keyboard(k);
    }
  }
  mp_ui_close(ui);
  return event;
}
