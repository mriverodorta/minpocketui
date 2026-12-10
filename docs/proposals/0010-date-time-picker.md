# 0010: a date and time picker (2.4.0)

MinPocket's Settings > System > Date & Time gains manual entry when "Set time automatically" is off (OS task T132).
UI 2 has no way to enter a date or a time: the PIN keyboard masks its digits and types free text, which the OS would
have to parse and reject. A picker that only ever holds a valid date and time is the standard answer (iOS wheels,
Android's spinner mode, game-console clock settings): each part of the value is a field the D-pad steps through.

## Goal and exit

- A date and time picker in UI 2 with a public API, for any app: a settings row that opens it, and a dialog variant
  without a row, as TextField and the text dialog do.
- UI 2 handles only the value. No time zone, no clock and no saved time: the OS converts and sets the clock.
- Exit: release 2.4.0 with `MP_UI_FEATURE_DATETIME` and the symbol node `MINPOCKET_UI_2.4` (ABI check passes), docs in
  `docs/COMPONENTS.md`, an example, a headless test and goldens. The OS rows stay with the T132 session.

## Design

### Value

```c
typedef struct mp_ui_datetime {
  int16_t year;   /* 1970..9999 */
  uint8_t month;  /* 1..12 */
  uint8_t day;    /* 1..days in the month */
  uint8_t hour;   /* 0..23, always 24-hour; 12-hour is display only */
  uint8_t minute; /* 0..59 */
} mp_ui_datetime;
```

A plain value with no `size` field: it is data, like `mp_ui_rect`, and never grows. Seconds are not part of it; the OS
sets them to 0 on commit. Calendar rules are proleptic Gregorian (leap years every 4, except centuries not divisible
by 400).

### Props

```c
typedef enum mp_ui_datetime_mode {
  MP_UI_DATETIME_DATE = 0, /* year, month, day; hour and minute are kept as they are */
  MP_UI_DATETIME_TIME,     /* hour, minute (and AM/PM); the date is kept as it is */
} mp_ui_datetime_mode;

typedef struct mp_ui_datetime_props {
  uint32_t size;          /* sizeof(mp_ui_datetime_props); 0 is accepted for literals */
  uint8_t mode;           /* mp_ui_datetime_mode */
  bool hour12;            /* 12-hour display with an AM/PM field; the value stays 24-hour */
  bool disabled;          /* the row is shown and focusable but does not open */
  const char *title;      /* over the fields; NULL = "Date" or "Time" by mode */
  const char *confirm;    /* Start's legend; NULL = "Set" */
  const char *info;       /* text of the row's Info dialog (Y); NULL = no Info */
  mp_ui_datetime min;     /* earliest value; all zero = 1970-01-01 00:00 */
  mp_ui_datetime max;     /* latest value; all zero = 9999-12-31 23:59 */
  /* Called on commit with the value: NULL commits it; a message keeps the picker open and shows it. */
  const char *(*validate)(void *user, const mp_ui_datetime *value);
  void *user;
} mp_ui_datetime_props;
```

### Functions

```c
/* A settings row with the formatted value. Accept opens the picker as a modal layer; A or Start commits (after the
 * range and validate), B cancels, and focus returns to the row. *value is written only when committed. Returns true
 * once, when it was committed. */
MP_UI_API bool mp_ui_datetime_field(mp_ui *ui, const char *key, const char *label, mp_ui_datetime *value,
                                    const mp_ui_datetime_props *props);

/* The picker without a row: while *open it shows the picker; commit returns true once; commit and cancel clear
 * *open and give focus back. *value is read when it opens and written only when committed. props may be NULL. */
MP_UI_API bool mp_ui_datetime_dialog(mp_ui *ui, const char *key, bool *open, mp_ui_datetime *value,
                                     const mp_ui_datetime_props *props);

/* The text the row shows, for a host that shows the value elsewhere: "2026-12-10" (date mode), "14:05" or "2:05 PM"
 * (time mode). Returns the length written (snprintf rules). */
MP_UI_API int mp_ui_datetime_format(const mp_ui_datetime *value, const mp_ui_datetime_props *props, char *out,
                                    size_t capacity);
```

### Look

A modal panel over the scrim, as the edit dialogs: the title, then the fields in one row, then the message line and
the legends. Each field is a column: the previous value (muted) above, the current value in an input box, the next
value (muted) below. The focused field's box uses the accent colours and its neighbours are brighter. Separators
between the fields: `-` in the date and `:` in the time; the date and time groups have a wider gap. Text at type `lg`
for the current values and `sm` for the neighbours, sized to fit like the 2.2.1 keyboard keys. A value step slides
the column by one line with the motion tokens (none with reduced motion). Legends bottom right: D-pad Up/Down (new
glyphs `MP_UI_GLYPH_UP` and `MP_UI_GLYPH_DOWN`) "Change", Left/Right "Field", A "Set", B "Cancel" (A and B follow the action swap like the other dialogs).

Field order: year, month, day (ISO order, as the row shows it), then hour, minute and AM/PM. Months show as numbers
01..12, as the row does.

### Input

- Left/Right move between fields and stop at the ends. Up/Down add or remove 1 and repeat while held (the engine's
  hold-to-repeat); values wrap inside their field (minute 59 -> 00, month 12 -> 01) without carrying into the next
  field. AM/PM toggles.
- The day clamps to the month length whenever the year or month changes (31 March -> February gives 28 or 29).
- The year field steps between `min.year` and `max.year` and wraps there. A value outside min..max is clamped to the
  range when the picker opens and on every step, so the picker never shows a value it would refuse.
- A or Start commits: the range is checked, then `validate`; a message stays on the message line and the picker stays
  open. B cancels. The picker holds focus while open.

## Tests

- `tests/test-datetime.c` (headless): wrap per field, leap years (2028-02-29, 2100-02-28, 2000-02-29), day clamp on
  month and year change, min/max clamp on open and on steps, 12-hour AM/PM mapping (00:xx = 12 AM, 12:xx = 12 PM),
  hold-to-repeat, validate message, cancel leaves the value untouched, the row returns true once, `mp_ui_datetime_format`.
- Goldens: the date picker, and the time picker at 24 and 12 hours, at 960x720.
- An example in `examples/` and the ABI check with the new node.

## Order of work

1. Owner approves this proposal (answers below).
2. Milestone 1, library: component, API, docs, example, test, goldens, local commits; host renders for the owner.
3. Release 2.4.0: a local commit; tag and push on the owner's yes. The T132 session then takes it into the OS
   (the Date and Time rows, and setting the clock through minpocket-clock).

## Questions for the owner

1. Release: a separate 2.4.0 (proposed), or folded into the unreleased 2.3.0 that carries the recovery's rail list?
2. Date order: always ISO year-month-day (proposed), or a `date_order` prop (day-month-year, month-day-year) for the
   row and the picker?
3. Month as numbers 01..12 (proposed) or as short names (Jan..Dec)?
4. Where this goes in the plan: the request mentioned "milestone 2a"; which milestone is meant, and should this come
   before or after it?

## Owner answers (2026-12-10)

1. A separate release, 2.4.0.
2. Dates always year-month-day.
3. Months as numbers 01..12.
4. No dependency on other plans: build the component and release it; the owner tells the other sessions when it is
   done.
5. Mockups of the design before any build.

## Mockups (2026-12-10)

Drawn with UI 2's own tokens, Monogram and dialog layer (a scratch program, not the component), kept with
the owner's review notes: the Settings rows, the date, 24-hour time, 12-hour time, and date and time with
a message. The panel is 700 pixels wide (860 with date and time) so the four legends fit; values sit in 68-pixel
boxes at type `lg`, neighbours at `sm`.

### Owner decision on the mockups (2026-12-10)

Date and time are two separate dialogs, opened from two independent Settings rows; there is no combined date-and-time
dialog. The mode is DATE or TIME only, and each edits its own part of the value and keeps the rest. Otherwise the
design is as the mockups show.

### Milestone 1 as built (2026-12-10, library only)

- `src/components/datetime.c`, API in `components.h`, `MP_UI_FEATURE_DATETIME` (36), node `MINPOCKET_UI_2.4`, glyphs
  `MP_UI_GLYPH_UP`/`DOWN` (Left/Right mirrored on the diagonal). Version 2.4.0, not released.
- Differences from the design above: no slide animation on a step (the value changes in place); Up selects the
  value drawn above (one less) and Down the one below (one more), so the picture and the buttons agree; at the
  range's edge a field that cannot move shows no neighbour; the validate message is one line of at most 39 bytes
  (the picker's state lives in one 48-byte engine state entry). The panel is 700 px for both pickers.
- Checks: test `datetime` (fields, wrap, leap years, range, 12-hour, repeat, cancel, validate, dialog, format),
  goldens `datetime-date`, `datetime-time`, `datetime-time12` (720x360, the 1 MiB golden limit), smoke
  `settings-headless-datetime`, ABI check. 80/80 with -Werror; static builds 82/82 on glibc and musl.
