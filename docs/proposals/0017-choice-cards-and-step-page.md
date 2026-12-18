# 0017: choice cards and step page (2.10.0)

Status: accepted by the owner (2026-12-17) for release 2.10.0, for the MinPocket first-run wizard.

The first-run wizard built two pieces from loose boxes, text and images, which UI 2 does not allow in an OS screen:
the two big cards of "Where to run" and the page frame every wizard page shares (a header, a centred column, the step
dots and the legends in the footer). Both become components, with the look the owner approved on the device (wizard
pictures of 2026-12-17 and the sketches of this proposal's request).

## Goal and exit

- `mp_ui_choice_cards()` (`MP_UI_FEATURE_CHOICE_CARDS`, 44) and `mp_ui_step_page_begin()`/`_end()` with the
  `MP_UI_STEP_PAGE` block (`MP_UI_FEATURE_STEP_PAGE`, 45), in the symbol node `MINPOCKET_UI_2.10`.
- Exit: release 2.10.0 with docs, the steps example rebuilt on them, the unit tests `choice-cards` and `step-page`,
  and the goldens `step-page-rows`, `step-page-cards` and `step-page-centred`.

## Choice cards

A centred row of 2 to 4 square cards: picture (or `image_focused` on the focused card) or a 48-pixel icon, title
(`md`), up to two lines (`sm`, info colour) and a tag (`sm`). The focused card is the light block, the others the
surface colour, a disabled card's text subtle and never focused (proposal 0016). The row is one focusable element that
keeps `*focused`, as the List does, so the screen always knows the card it shows lit: Left/Right between enabled cards,
no wrap; Up/Down by the engine's spatial move; Accept (legend `accept`, default "Choose") returns true. The side is
`edge` or the largest square the row's room fits, at most 400 (the row clips, so its room and not the cards decides).
More than four choices are a list; a gallery of pictures is a grid.

## Step page

Header (icon or picture, `lg` title in the info colour) when an icon is given; a centred column (logo, title without a
header, busy dots, picture, lines with a type and a colour role, status); an optional body the screen declares between
begin and end; a footer with the step dots and the legend bar. Begin returns the action the page took (Accept, Back,
Info, each only with its legend), so a body element that takes an action itself wins. The page is a focus group that
wraps Up/Down; it is focusable only while its body has nothing to focus, so a wrap never lands on the page, and focus
moves into a body that gains something focusable and back to the page when it loses it.

## Compatibility

New symbols, structs and enum only; nothing existing changes. `mp_ui_page` stays the Settings page.

## The wizard after 2.10.0

`setup_cards()` becomes one `mp_ui_choice_cards()` call and `setup_page()` one step page whose body is the list, the
settings rows or the cards; the host's own focus bookkeeping (refocus on a list that appears) goes, and its pictures
stay as they are.
