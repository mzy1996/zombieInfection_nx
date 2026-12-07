/**
 * @file main_host.c
 * @brief Host (Windows/Linux) launcher used for automated bring-up and tests.
 *
 * It runs the same runtime as the Nintendo Switch build, headless: frames are
 * dumped as PPM snapshots and audio as WAV. Paths can be overridden with
 * environment variables:
 *   ZI_APP_DIR  extracted .app directory
 *   ZI_EXE      Mach-O executable (defaults to <app>/ZombieInfectioniPadUS)
 *   ZI_DATA     writable directory for saves/logs/frames
 *   ZI_ARENA_MB guest address space size
 *   ZI_FRAMES   stop after N presented frames
 */
#include "iosrt/runtime.h"
#include "iosrt/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void env_str(const char *name, char *out, size_t n, const char *def) {
  const char *v = getenv(name);
  snprintf(out, n, "%s", (v && *v) ? v : def);
}

/* ZI_BACKTRACE: report host-side crashes with the faulting address.  Windows
 * has no execinfo.h here, but a vectored handler still tells us where the
 * runtime died, which is enough to find the offending routine. */
#if defined(_WIN32)
#include <windows.h>
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
  fprintf(stderr, "[host] exception %08lx at %p\n", (unsigned long)ep->ExceptionRecord->ExceptionCode,
          ep->ExceptionRecord->ExceptionAddress);
  return EXCEPTION_EXECUTE_HANDLER;
}
static void install_crash_handler(void) {
  SetUnhandledExceptionFilter(crash_filter);
}
#else
static void install_crash_handler(void) {}
#endif

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  IosrtConfig cfg;
  if (getenv("ZI_BACKTRACE")) install_crash_handler();
  iosrt_config_defaults(&cfg);

  static char app_dir[512], exe_path[1024], data_dir[512];
  env_str("ZI_APP_DIR", app_dir, sizeof(app_dir),
          "work\\app\\Payload\\ZombieInfectioniPadUS.app");
  env_str("ZI_DATA", data_dir, sizeof(data_dir), "work\\hostdata");
  char default_exe[1024];
  snprintf(default_exe, sizeof(default_exe), "%s\\ZombieInfectioniPadUS", app_dir);
  env_str("ZI_EXE", exe_path, sizeof(exe_path), default_exe);

  cfg.app_dir = app_dir;
  cfg.data_dir = data_dir;
  cfg.executable = exe_path;
  cfg.arena_size = 512u * 1024u * 1024u;
  const char *mb = getenv("ZI_ARENA_MB");
  if (mb && atoi(mb) > 0) cfg.arena_size = (uint32_t)atoi(mb) * 1024u * 1024u;
  const char *frames = getenv("ZI_FRAMES");
  if (frames && atoi(frames) > 0) cfg.max_frames = atoi(frames);
  const char *insns = getenv("ZI_INSNS");
  if (insns && atoi(insns) > 0) cfg.max_instructions = (uint64_t)atoll(insns);
  cfg.width = 768;
  cfg.height = 1024;
  cfg.present_rotate = 270;
  /* Overrides so the same launcher can run the iPhone build (320x480). */
  const char *wenv = getenv("ZI_WIDTH");
  const char *henv = getenv("ZI_HEIGHT");
  const char *renv = getenv("ZI_ROTATE");
  if (wenv && atoi(wenv) > 0) cfg.width = atoi(wenv);
  if (henv && atoi(henv) > 0) cfg.height = atoi(henv);
  if (renv) cfg.present_rotate = atoi(renv);
  cfg.trace_boot = true;

  printf("[host] app=%s\n[host] exe=%s\n[host] data=%s\n", cfg.app_dir, cfg.executable, cfg.data_dir);
  int rc = iosrt_run(&cfg);
  printf("[host] runtime exited with %d\n", rc);
  return rc;
}
