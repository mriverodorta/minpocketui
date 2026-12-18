# Page templates

Twelve page shapes the MinPocket OS and its apps repeat, each a documented starting file built only from UI 2
components. A template is not a widget and adds no library API: copy the file into your screen, rename its model and
its `*_view()` function, fill in the content, state and actions, and keep the frame as it is.

Each file has three parts:

1. A comment with what the page is for, who uses it, what it is built from and its rules.
2. A model (the content and state a screen supplies) and one `*_view()` function that declares the page from it.
   State lives in the model, so a screen owns it; the view keeps no state of its own.
3. Stories: its usual state and its worst case (most items, longest text, failures, the empty state). They run in
   the stories check, the lint and the Storybook like every component story, so a template that stops fitting its
   worst case fails CI.

| | File | Page | Used by | Built from |
|---|---|---|---|---|
| T1 | [settings-page.c](settings-page.c) | Settings page: header, rows, legend bar | Settings pages | `MP_UI_PAGE`, setting rows |
| T2 | [list-screen.c](list-screen.c) | One long list with position and status line | Library, game lists, File Manager (one pane) | `mp_ui_screen_begin/end`, `mp_ui_list` |
| T3 | [list-details.c](list-details.c) | T2 plus facts in a drawer | Game, file and screenshot details | T2, `mp_ui_drawer_begin/end`, info fields |
| T4 | [picture-grid.c](picture-grid.c) | Pictures in a grid under a compact title | Screenshots, artwork | `mp_ui_screen_begin/end` (compact), `mp_ui_grid` |
| T5 | [search.c](search.c) | Type to find in a long collection | Game search, timezone search | `mp_ui_search_input`, `mp_ui_media_list`, `mp_ui_keyboard` |
| T6 | [wizard-step.c](wizard-step.c) | One step with a list or rows as the body | First-run wizard, installer | `MP_UI_STEP_PAGE` with a body |
| T7 | [task-progress.c](task-progress.c) | A long task, then its result | Restore, update, downloads, copying | `mp_ui_progress_view` |
| T8 | [message-page.c](message-page.c) | A full-screen result or warning | Welcome, no update, storage almost full | `MP_UI_STEP_PAGE` with a picture icon |
| T9 | [choice-page.c](choice-page.c) | A question with 2 to 4 big answers | Where to run, install type | `MP_UI_STEP_PAGE`, `mp_ui_choice_cards` |
| T10 | [two-panes.c](two-panes.c) | Two lists side by side | File Manager | `mp_ui_pane_begin/end`, `mp_ui_list` |
| T11 | [about-page.c](about-page.c) | Read-only facts | About, connection and storage details | `MP_UI_PAGE`, value rows |
| T12 | [home-screen.c](home-screen.c) | Launcher home: rail, focused game, carousels | MinPocket Home | `mp_ui_nav_rail`, `mp_ui_backdrop_art`, `mp_ui_shelf` |

Rules every template keeps (the screen layout rules of the MinPocket UI):

- A fixed frame: header at the top, footer (legends, step dots, status) at the bottom; all variable content in one
  scrolling region between them. Nothing pushes the header or footer, nothing leaves the 960 x 720 screen.
- Designed for the worst case, not the common one: every state, the longest text, the most items.
- Text with a line limit ends in dots; the layout check reports any that is cut without them.
- Short texts on choice cards (T9): see Choice cards in [docs/COMPONENTS.md](../docs/COMPONENTS.md).

A page that fits none of these shapes is not forced into one: more templates, for views that are not lists, come
later. A component a page needs and UI 2 lacks is added to UI 2 with its API, docs, story and checks first.
