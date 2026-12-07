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
/* WinDbg cannot be launched from this sandbox, so the port installs a vectored
 * exception handler instead: it catches the first-chance fault, prints the
 * faulting address and walks the frame-pointer chain.  The addresses are then
 * resolved with addr2line (the build carries DWARF and keeps frame pointers). */
static LONG WINAPI crash_handler(EXCEPTION_POINTERS *ep) {
  static int busy;
  if (busy) return EXCEPTION_CONTINUE_SEARCH;
  busy = 1;
  void *base = (void *)GetModuleHandleA(NULL);
  unsigned long long addr = (unsigned long long)ep->ExceptionRecord->ExceptionAddress;
  {
    FILE *f = fopen("work/crash.txt", "a");
    if (f) {
      fprintf(f, "exception %08lx at %p (module+0x%llx)\n",
              (unsigned long)ep->ExceptionRecord->ExceptionCode,
              (void *)(uintptr_t)addr, addr - (unsigned long long)(uintptr_t)base);
      fclose(f);
    }
  }
  fprintf(stderr, "\n[host] exception %08lx at %p (module+0x%llx)\n",
          (unsigned long)ep->ExceptionRecord->ExceptionCode, (void *)(uintptr_t)addr,
          addr - (unsigned long long)(uintptr_t)base);
  CONTEXT *c = ep->ContextRecord;
  fprintf(stderr, "[host] rip=%p rsp=%p rbp=%p\n", (void *)(uintptr_t)c->Rip,
          (void *)(uintptr_t)c->Rsp, (void *)(uintptr_t)c->Rbp);
  unsigned long long frame = c->Rbp;
  for (int i = 0; i < 24 && frame; i++) {
    unsigned long long *fp = (unsigned long long *)(uintptr_t)frame;
    unsigned long long next = 0, ret = 0;
    __try {
      next = fp[0];
      ret = fp[1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      break;
    }
    if (!ret) break;
    fprintf(stderr, "[host]   #%d %p (module+0x%llx)\n", i, (void *)(uintptr_t)ret,
            ret - (unsigned long long)(uintptr_t)base);
    if (next <= frame) break;
    frame = next;
  }
  fflush(stderr);
  return EXCEPTION_EXECUTE_HANDLER;
}
/* msys/Cygwin turns the hardware fault into a POSIX signal, so the Win32
 * vectored handler never sees it; catch SIGSEGV/SIGABRT as well and report the
 * faulting address. */
#include <signal.h>
static void posix_crash(int sig, siginfo_t *info, void *ctx) {
  (void)ctx;
  void *base = (void *)GetModuleHandleA(NULL);
  unsigned long long addr = (unsigned long long)(uintptr_t)(info ? info->si_addr : 0);
  /* stderr may be block-buffered when redirected, so write the report straight
   * to a file with unbuffered I/O. */
  FILE *f = fopen("work/crash.txt", "a");
  if (f) {
    fprintf(f, "signal %d at %p (module+0x%llx)\n", sig, (void *)(uintptr_t)addr,
            addr - (unsigned long long)(uintptr_t)base);
    fclose(f);
  }
  _exit(128 + sig);
}
static void install_crash_handler(void) {
  AddVectoredExceptionHandler(1, crash_handler);
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = posix_crash;
  sa.sa_flags = SA_SIGINFO;
  sigaction(SIGSEGV, &sa, NULL);
  sigaction(SIGBUS, &sa, NULL);
  sigaction(SIGABRT, &sa, NULL);
  sigaction(SIGFPE, &sa, NULL);
}
#else
static void install_crash_handler(void) {}
#endif

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  IosrtConfig cfg;
  install_crash_handler();
  if (getenv("ZI_TEST_CRASH")) {
    /* self-test: verify the handler actually reports */
    fprintf(stderr, "[host] deliberate null write\n");
    fflush(stderr);
    *(volatile int *)(uintptr_t)8 = 1;
  }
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
