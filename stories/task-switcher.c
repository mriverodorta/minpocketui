/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Task switcher (MP_UI_FEATURE_OVERLAYS): the open applications as a row of icons, the selected one named above. */
#include "story.h"

#define SWITCHER_PROPS                                                                                                 \
  &(mp_ui_task_switcher_props){.size = sizeof(mp_ui_task_switcher_props), .title = "Application", .accept = "Switch", \
                               .close = "Close", .stop = "Stop", .force = "Force close", .back = "Back"}

MP_STORY(mp_ui_task_switcher, three_tasks, 960, 720, "Three tasks: the first selected, its name and status above, Switch, Close and Stop legends") {
  static bool open = true;
  static unsigned selected;
  static const mp_ui_task tasks[] = {
      {.title = "Harbor Lights", .status = "Playing", .flags = MP_UI_TASK_CLOSABLE},
      {.title = "Library scraper", .status = "45%", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_STOPPABLE},
      {.title = "Settings", .flags = MP_UI_TASK_CLOSABLE}};
  MP_STORY_FRAME(ui) {
    if (mp_story_event("tasks", mp_ui_task_switcher(ui, "tasks", &open, &selected, tasks, 3, SWITCHER_PROPS),
                       "switch|close|stop|force close|back"))
      mp_story_action("tasks", "on %s", tasks[selected].title);
  }
}

MP_STORY(mp_ui_task_switcher, background_job, 960, 720, "The second task selected: it has a background job, so Stop appears beside Close") {
  static bool open = true;
  static unsigned selected;
  static const mp_ui_task tasks[] = {
      {.title = "Harbor Lights", .status = "Playing", .flags = MP_UI_TASK_CLOSABLE},
      {.title = "Library scraper", .status = "45%", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_STOPPABLE},
      {.title = "Settings", .flags = MP_UI_TASK_CLOSABLE}};
  MP_STORY_FRAME(ui) {
    mp_ui_task_switcher(ui, "tasks", &open, &selected, tasks, 3, SWITCHER_PROPS);
  }
}
MP_STORY_SCRIPT(mp_ui_task_switcher, background_job) { mp_story_press(story, MP_UI_ACT_RIGHT); }

static const mp_ui_task many[] = {
    {.title = "Harbor Lights", .status = "Playing", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "Tiny Lantern", .status = "Paused", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "Library scraper", .status = "45%", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_STOPPABLE},
    {.title = "Settings", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "Night Market", .status = "Paused", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "File manager", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "Moon Garden: Bloom", .status = "Paused", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "A Very Long Title About a Small Lantern Keeper Who Travels Across Seven Kingdoms",
     .status = "Not responding", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_FORCEABLE}};

MP_STORY(mp_ui_task_switcher, many_tasks, 960, 720, "Eight open tasks with a long name and status, the row scrolls with the fifth selected") {
  static bool open = true;
  static unsigned selected;
  MP_STORY_FRAME(ui) {
    mp_ui_task_switcher(ui, "tasks", &open, &selected, many, 8, SWITCHER_PROPS);
  }
}
MP_STORY_SCRIPT(mp_ui_task_switcher, many_tasks) {
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_wait(story, 1000);
}

MP_STORY(mp_ui_task_switcher, wrap_to_last, 960, 720, "Left on the first of eight tasks wraps to the last: a full row ends at it") {
  static bool open = true;
  static unsigned selected;
  MP_STORY_FRAME(ui) {
    mp_ui_task_switcher(ui, "tasks", &open, &selected, many, 8, SWITCHER_PROPS);
  }
}
MP_STORY_SCRIPT(mp_ui_task_switcher, wrap_to_last) {
  mp_story_press(story, MP_UI_ACT_LEFT);
  mp_story_wait(story, 1000);
}

MP_STORY(mp_ui_task_switcher, only_one, 960, 720, "One task that cannot be closed: its own Open legend, no Close or Stop") {
  static bool open = true;
  static unsigned selected;
  static const mp_ui_task tasks[] = {{.title = "MinPocket Home", .accept = "Open"}};
  MP_STORY_FRAME(ui) {
    mp_ui_task_switcher(ui, "tasks", &open, &selected, tasks, 1, SWITCHER_PROPS);
  }
}

MP_STORY(mp_ui_task_switcher, select_held, 960, 720, "SELECT held on a task that is not responding: the X legend becomes Force close") {
  static bool open = true;
  static unsigned selected;
  static const mp_ui_task tasks[] = {
      {.title = "Harbor Lights", .status = "Not responding", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_FORCEABLE},
      {.title = "Settings", .flags = MP_UI_TASK_CLOSABLE}};
  MP_STORY_FRAME(ui) {
    mp_ui_task_switcher(ui, "tasks", &open, &selected, tasks, 2,
                        &(mp_ui_task_switcher_props){.size = sizeof(mp_ui_task_switcher_props),
                                                     .title = "Application", .accept = "Switch", .close = "Close",
                                                     .stop = "Stop", .force = "Force close", .back = "Back",
                                                     .select_held = true});
  }
}
