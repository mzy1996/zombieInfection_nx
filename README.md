# Zombie Infection for Nintendo Switch

Native port of **Zombie Infection HD 1.0.0** (Gameloft, iOS/iPad, 2010) to the
Nintendo Switch, built on top of the generic
[**iOSRuntime_nx**](https://github.com/mzy1996/iOSRuntime_nx_Skill) runtime
layer (Mach-O loader, ARMv7 interpreter, HLE for Foundation/UIKit/OpenGL ES/
OpenAL, software GLES renderer).

This repository holds **only the game-specific layer**. The runtime, the debug
tools and the porting skill live in the runtime repository.

```
game/zombieinfection/      the whole game-specific layer
├── main_nx.c              Switch entry point (paths, arena sizing, probing)
├── main_host.c            headless host entry point for development
├── platform_hooks.c       game hooks: online/network layer replaced natively
└── assets/icon.jpg        NRO icon, extracted from the IPA's iTunesArtwork
docs/STATUS.md             boot status, known issues, evidence
```

## Building

The runtime layer is a **pinned git submodule** (`runtime/`), so one clone and
one command are enough — no extra step to fetch the runtime:

```sh
git clone --recurse-submodules https://github.com/mzy1996/zombieInfection_nx.git
cd zombieInfection_nx
./build.sh          # Linux/macOS (DEVKITPRO must point at devkitPro)
```

```powershell
git clone --recurse-submodules https://github.com/mzy1996/zombieInfection_nx.git
cd zombieInfection_nx
.\build.ps1         # Windows; -DevkitPro C:\devkitPro if not in the environment
```

If you forgot `--recurse-submodules`, the build script initialises the
submodule itself. The script passes `-DIOSRT_GAME_DIR=<this repo>/game/zombieinfection`
to the runtime, so nothing is copied into the runtime tree.

Headless development build (host, no devkitPro needed):

```sh
cd runtime && ./tools/build_host_dev.ps1     # Windows
cd runtime && ./tools/build_host_dev.sh      # POSIX (if present)
```

## SD card layout

```
sdmc:/switch/zombieinfection_nx/
├── zombieinfection.nro
├── app/ZombieInfectioniPadUS.app/     extracted, unmodified iOS bundle
└── logs/log.txt                       written by the runtime
```

## Status

The port boots the original iPad binary, runs its 518 static constructors,
launches `UIApplicationMain`, executes the app delegate, parses the game's
`data.pack` and runs the engine main loop (32M+ instructions, hundreds of
thousands of HLE calls). The current blocker is rendering: the engine's
projection matrix comes out as inf/NaN, so every triangle is clipped and the
screen stays black. Details and the full evidence chain are in
[`docs/STATUS.md`](docs/STATUS.md).

## Legal

No game code, binaries or assets are distributed here. You must own a legally
obtained, decrypted copy of the iOS application. *Zombie Infection* is a
trademark of Gameloft; this project is unofficial and not affiliated with or
endorsed by Gameloft.

Port code: MIT.
