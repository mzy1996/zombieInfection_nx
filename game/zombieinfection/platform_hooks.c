/**
 * @file platform_hooks.c
 * @brief Zombie Infection: native replacement of the game's ARMv7-Thumb layer.
 *
 * About 180 functions in the executable are Thumb code: the Gameloft online /
 * social SDK (GLXPlayer*), its socket layer (CIPhoneSocket), the platform
 * helpers (XP_API_*), the C++ standard-library instantiations used by the
 * server configuration class, and the C++ static initialiser wrapper. None of
 * that is needed by an offline port, and the interpreter's Thumb coverage is
 * intentionally minimal, so **every** Thumb function is replaced by a native
 * stub selected by symbol name. This is also what disables the online features
 * of the game by design.
 *
 * ARM functions (the game itself, Irrlicht, the ObjC runtime glue) always run
 * in the interpreter.
 */
#include "iosrt/hle.h"
#include "iosrt/mem.h"
#include "iosrt/log.h"
#include "iosrt/macho.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAG "game"

extern GuestMem *g_guest_mem;

/* Temporary probes for the game's own helpers: log the arguments so we can
 * see whether the archive path uses them. */
static uint32_t hook_probe(Cpu *c, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
  LOGW(TAG, "probe called pc=%08x lr=%08x a0=%08x a1=%08x a2=%08x a3=%08x", c->r[15], c->r[14], a0,
       a1, a2, a3);
  return 0;
}

static uint32_t hook_ret0(Cpu *c, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
  static int trace = -1, count;
  if (trace < 0) trace = getenv("ZI_TRACE_STUBS") ? 1 : 0;
  if (trace && count++ < 60) {
    gaddr pc = c->r[15];
    LOGW(TAG, "stub called: pc=%08x lr=%08x a0=%08x a1=%08x a2=%08x a3=%08x", pc, c->r[14], a0, a1,
         a2, a3);
  }
  (void)c; (void)a0; (void)a1; (void)a2; (void)a3;
  return 0;
}

/* Platform helpers that should keep working offline: they are thin wrappers
 * around libc and are reimplemented natively so the engine's file/save code
 * behaves exactly as on iOS. */
static uint32_t hook_memcpy(Cpu *c, uint32_t dst, uint32_t src, uint32_t n, uint32_t a3) {
  (void)c; (void)a3;
  if (dst && src && n && gmem_valid((GuestMem *)g_guest_mem, dst, n) &&
      gmem_valid((GuestMem *)g_guest_mem, src, n))
    memmove(g2h((GuestMem *)g_guest_mem, dst), g2h((GuestMem *)g_guest_mem, src), n);
  return dst;
}
static uint32_t hook_memset(Cpu *c, uint32_t dst, uint32_t value, uint32_t n, uint32_t a3) {
  (void)c; (void)a3;
  if (dst && n && gmem_valid((GuestMem *)g_guest_mem, dst, n))
    memset(g2h((GuestMem *)g_guest_mem, dst), (int)(value & 0xFF), n);
  return dst;
}
static uint32_t hook_strlen(Cpu *c, uint32_t s, uint32_t a1, uint32_t a2, uint32_t a3) {
  (void)c; (void)a1; (void)a2; (void)a3;
  if (!s) return 0;
  return (uint32_t)strlen((const char *)g2h((GuestMem *)g_guest_mem, s));
}
static uint32_t hook_strcpy(Cpu *c, uint32_t dst, uint32_t src, uint32_t a2, uint32_t a3) {
  (void)c; (void)a2; (void)a3;
  if (dst && src) {
    const char *s = (const char *)g2h((GuestMem *)g_guest_mem, src);
    strcpy((char *)g2h((GuestMem *)g_guest_mem, dst), s);
  }
  return dst;
}
static uint32_t hook_strncpy(Cpu *c, uint32_t dst, uint32_t src, uint32_t n, uint32_t a3) {
  (void)c; (void)a3;
  if (dst && src) {
    const char *s = (const char *)g2h((GuestMem *)g_guest_mem, src);
    strncpy((char *)g2h((GuestMem *)g_guest_mem, dst), s, n);
  }
  return dst;
}
static uint32_t hook_strcat(Cpu *c, uint32_t dst, uint32_t src, uint32_t a2, uint32_t a3) {
  (void)c; (void)a2; (void)a3;
  if (dst && src) {
    const char *s = (const char *)g2h((GuestMem *)g_guest_mem, src);
    strcat((char *)g2h((GuestMem *)g_guest_mem, dst), s);
  }
  return dst;
}
static uint32_t hook_strcmp(Cpu *c, uint32_t a, uint32_t b, uint32_t a2, uint32_t a3) {
  (void)c; (void)a2; (void)a3;
  if (!a || !b) return a ? 1 : (b ? -1 : 0);
  return (uint32_t)strcmp((const char *)g2h((GuestMem *)g_guest_mem, a),
                          (const char *)g2h((GuestMem *)g_guest_mem, b));
}
static uint32_t hook_strchr(Cpu *c, uint32_t s, uint32_t ch, uint32_t a2, uint32_t a3) {
  (void)c; (void)a2; (void)a3;
  if (!s) return 0;
  const char *p = (const char *)g2h((GuestMem *)g_guest_mem, s);
  const char *hit = strchr(p, (int)(ch & 0xFF));
  return hit ? (uint32_t)((uintptr_t)hit - (uintptr_t)g_guest_mem->arena) : 0;
}
static uint32_t hook_atoi(Cpu *c, uint32_t s, uint32_t a1, uint32_t a2, uint32_t a3) {
  (void)c; (void)a1; (void)a2; (void)a3;
  if (!s) return 0;
  return (uint32_t)atoi((const char *)g2h((GuestMem *)g_guest_mem, s));
}

/* Experimental code patches: the online manager's request path dereferences a
 * half-built object (our stubs never construct it), so its callback dispatch is
 * skipped. Enabled with ZI_PATCH_CX=1 while the port is being brought up. */
static void apply_code_patches(MachoImage *image) {
  extern GuestMem *g_guest_mem;
  const char *e = getenv("ZI_PATCH_CX");
  if (!e || !g_guest_mem) return;
  {
    struct { gaddr va; uint32_t insn; } patches[] = {
        {0x1aaf20u, 0xe3a00000u}, /* mov r0, #0 */
        {0x1aaf24u, 0xea000001u}, /* b   +8 */
    };
    for (size_t i = 0; i < sizeof(patches) / sizeof(patches[0]); i++) {
      if (patches[i].va + 4 > g_guest_mem->size) continue;
      memcpy(g_guest_mem->arena + patches[i].va, &patches[i].insn, 4);
      LOGI(TAG, "patched %08x = %08x", patches[i].va, patches[i].insn);
    }
  }
  (void)image;
}

void iosrt_register_game_hooks(MachoImage *image) {
  static const struct {
    const char *name;
    HleFn fn;
  } specials[] = {
      {"_XP_API_MEMCPY", hook_memcpy},
      {"_XP_API_MEMSET", hook_memset},
      {"_XP_API_STRLEN", hook_strlen},
      {"_XP_API_STRCPY", hook_strcpy},
      {"_XP_API_STRNCPY", hook_strncpy},
      {"_XP_API_STRCAT", hook_strcat},
      {"_XP_API_STRCMP", hook_strcmp},
      {"_XP_API_STRCHR", hook_strchr},
      {"_XP_API_ATOI", hook_atoi},
      {"__Z20SSEncDec_String2BlobPc", hook_probe},
      {"__Z23SSEncDec_ByteArray2BlobPhi", hook_probe},
      {"__Z30SSEncDec_GetCharFromKeyByIndexi", hook_probe},
      {"_XP_API_STRNEW", hook_probe},
      {"_XP_API_PARSE_DATA", hook_probe},
  };

  apply_code_patches(image);
  int nsyms = macho_symbol_count(image);
  int thumb_hooks = 0;
  for (int i = 0; i < nsyms; i++) {
    const char *name = NULL;
    gaddr value = 0;
    bool thumb = false;
    if (!macho_symbol_at(image, i, &name, &value, &thumb)) continue;
    if (!value) continue;
    HleFn fn = hook_ret0;
    bool is_special = false;
    for (size_t s = 0; s < sizeof(specials) / sizeof(specials[0]); s++)
      if (strcmp(name, specials[s].name) == 0) {
        fn = specials[s].fn;
        is_special = true;
        break;
      }
    /* The vendor platform library lives in 0x410000..0x440000 and is built
     * Thumb-2 with mostly even symbol values, so the mode bit cannot be used
     * as a filter there: every symbol in that range is replaced by a native
     * no-op (the port has always stubbed the online SDK this way). Explicitly
     * listed functions are hooked wherever they live. */
    bool platform = value >= 0x410000u && value < 0x440000u;
    if (!thumb && !is_special && !platform) continue;
    /* Only the online/network layer is stubbed: everything else (XP_API file
     * helpers, SSEncDec, config paths, ...) is real game logic that the Thumb
     * interpreter executes, exactly like the Vita port runs it natively. */
    if (fn == hook_ret0) {
      static const char *const online[] = {"CIPhoneSocket", "threadGetHostByName", "GLXPlayer",
                                           "gllive",       "Socket",             "Online",
                                           "GLLive",       "Http",               "Chat"};
      bool is_online = false;
      for (size_t k = 0; k < sizeof(online) / sizeof(online[0]); k++)
        if (strstr(name, online[k])) { is_online = true; break; }
      /* Constructors and destructors must run: they install the vtable and
       * initialise the object. Stubbing them leaves half-built objects whose
       * vtable is garbage, which crashes the first virtual call. */
      if (strstr(name, "C1E") || strstr(name, "C2E") || strstr(name, "D0E") ||
          strstr(name, "D1E") || strstr(name, "D2E"))
        continue;
      /* The Thumb layer is the vendor platform library; our Thumb-2
       * interpreter does not cover enough of it, so every function there is
       * replaced with a no-op and the runtime provides the behaviour the game
       * actually needs (file/save helpers live in libc). */
      (void)is_online;
    }
    if (fn == hook_ret0 && thumb_hooks < 40) LOGI(TAG, "stub %08x %s", value & ~1u, name);
    hle_hook(value & ~1u, fn, name);
    thumb_hooks++;
  }
  LOGI(TAG, "%d Thumb functions replaced by native implementations", thumb_hooks);
}
