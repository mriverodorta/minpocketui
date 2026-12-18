// SPDX-License-Identifier: LGPL-2.1-only
/* Loading stub (2.18.0, docs/STUB.md): a program linked with libminpocket-ui-stub.a, not with the shared library,
 * calls mp_ui_* directly. Each case runs in its own process (the stub loads once per process):
 *   real    mp_ui_stub_open(the built library) binds all functions; a settings page declares, renders and takes a
 *           Down press through the stub, as linked directly;
 *   early   a function called before the load aborts and names itself;
 *   missing the library cannot be opened: load fails with the dlerror text and calls abort naming the function;
 *   older   a library without some functions (an older UI 2, here a small fake) loads, counts them unbound, and
 *           calling one aborts and names it;
 *   note    the program carries the .note.dlopen note naming libminpocket-ui.so.2.
 * Usage: test-stub LIBRARY FAKE */
#include <minpocket/ui/stub.h>
#include <minpocket/ui/ui.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *library, *fake;
static bool on = true;

static void declare(mp_ui *ui, void *user)
{
  (void)user;
  mp_ui_page_begin(ui, "page", &(mp_ui_page_props){.size = sizeof(mp_ui_page_props), .title = "Stub"}, 0);
  mp_ui_switch_row(ui, "usb", "USB network", &on, NULL);
  mp_ui_nav_row(ui, "logs", "Logs", NULL, NULL);
  mp_ui_page_end(ui);
}

static int real(void)
{
  if (!mp_ui_stub_open(library) || mp_ui_stub_unbound() != 0 || mp_ui_stub_error())
    return 1;
  if (!mp_ui_has(MP_UI_FEATURE_COLLECTIONS) || !mp_ui_stub_load()) /* a second load returns the first result */
    return 2;
  if (!mp_ui_stub_bound("mp_ui_icon") || mp_ui_stub_bound("mp_ui_nothing") || mp_ui_stub_bound(NULL))
    return 5;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 320, .height = 240});
  uint32_t *px = calloc(320 * 240, sizeof *px);
  if (!ui || !px)
    return 3;
  mp_ui_step(ui, declare, NULL, 0);
  mp_ui_target t = {.size = sizeof t, .pixels = px, .width = 320, .height = 240};
  mp_ui_rect r[MP_UI_MAX_DAMAGE_RECTS];
  int first = mp_ui_render(ui, &t, r, MP_UI_MAX_DAMAGE_RECTS);
  mp_ui_input(ui, MP_UI_ACT_DOWN, true, 50000);
  mp_ui_input(ui, MP_UI_ACT_DOWN, false, 60000);
  mp_ui_step(ui, declare, NULL, 100000);
  t.age = 1;
  int moved = mp_ui_render(ui, &t, r, MP_UI_MAX_DAMAGE_RECTS);
  mp_ui_destroy(ui);
  free(px);
  return first > 0 && moved > 0 ? 0 : 4;
}

static int early(void)
{
  mp_ui_has(MP_UI_FEATURE_COLLECTIONS); /* aborts */
  return 0;
}

static int missing(void)
{
  if (mp_ui_stub_open("/nonexistent/libminpocket-ui.so.2") || !mp_ui_stub_error())
    return 1;
  mp_ui_create(NULL); /* aborts */
  return 0;
}

static int older(void)
{
  if (!mp_ui_stub_open(fake) || mp_ui_stub_unbound() == 0 || !mp_ui_stub_bound("mp_ui_has") ||
      mp_ui_stub_bound("mp_ui_create"))
    return 1;
  if (!mp_ui_has(1)) /* the fake has it */
    return 2;
  mp_ui_create(NULL); /* the fake lacks it: aborts */
  return 0;
}

/* Runs a case in a child with stderr in a pipe; returns its stderr and stores how it ended. */
static char *run(int (*fn)(void), int *status)
{
  static char text[1024];
  int p[2];
  if (pipe(p))
    exit(90);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    dup2(p[1], 2);
    close(p[0]);
    _exit(fn());
  }
  close(p[1]);
  size_t n = 0;
  ssize_t got;
  while (n + 1 < sizeof text && (got = read(p[0], text + n, sizeof text - 1 - n)) > 0)
    n += (size_t)got;
  text[n] = 0;
  close(p[0]);
  waitpid(pid, status, 0);
  return text;
}

static bool aborted_naming(int (*fn)(void), const char *name, const char *what)
{
  int status;
  const char *err = run(fn, &status);
  bool ok = WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT && strstr(err, name) && strstr(err, what);
  printf("%-8s %s (%s)\n", ok ? "ok" : "FAIL", name, err[0] ? strtok((char *)err, "\n") : "no message");
  return ok;
}

static bool note(void)
{
  FILE *f = fopen("/proc/self/exe", "rb");
  if (!f)
    return false;
  static char buf[1 << 22];
  size_t n = fread(buf, 1, sizeof buf, f);
  fclose(f);
  const char *want = "\"soname\":[\"libminpocket-ui.so.2\"]";
  for (size_t i = 0; i + strlen(want) < n; i++)
    if (!memcmp(buf + i, want, strlen(want)))
      return true;
  return false;
}

int main(int argc, char **argv)
{
  if (argc != 3)
    return 99;
  library = argv[1];
  fake = argv[2];
  int status;
  run(real, &status);
  bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
  printf("%-8s real library: bound, renders, takes input (exit %d)\n", ok ? "ok" : "FAIL",
         WIFEXITED(status) ? WEXITSTATUS(status) : -1);
  ok &= aborted_naming(early, "mp_ui_has", "before mp_ui_stub_load()");
  ok &= aborted_naming(missing, "mp_ui_create", "nonexistent");
  ok &= aborted_naming(older, "mp_ui_create", "older UI 2");
  bool has_note = note();
  printf("%-8s .note.dlopen names libminpocket-ui.so.2\n", has_note ? "ok" : "FAIL");
  return ok && has_note ? 0 : 1;
}
