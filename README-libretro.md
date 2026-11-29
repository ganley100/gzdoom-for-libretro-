# GZDoom libretro core

This branch builds GZDoom as a [libretro](https://www.libretro.com/) core that runs
inside RetroArch, with the goal of running it on Xbox (UWP Dev Mode).

## Status

Early bring-up.

| Feature | State |
|---|---|
| Builds as a core (`-DLIBRETRO=ON`) | Working (Linux, Windows in CI) |
| Boots IWADs / loads PWADs | Working |
| OpenGL renderer through the frontend's GL 3.3 core context | Working |
| RetroPad buttons and sticks | Basic: mapped to GZDoom gamepad keys and axes |
| Audio | Not yet (sound initialises against OpenAL directly) |
| Save states, cheats | Not supported |
| UWP / Xbox | CI job added; not working yet |

## Building

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DLIBRETRO=ON
cmake --build build
```

The core is `build/gzdoom_libretro.so` (`gzdoom_libretro.dll` on Windows).

## Installing

1. Copy the core into RetroArch's `cores` directory.
2. Copy `gzdoom.pk3`, `lights.pk3`, `brightmaps.pk3`, `game_support.pk3`,
   `game_widescreen_gfx.pk3` (and the `soundfonts` and `fm_banks` folders)
   from the build directory into `<RetroArch system dir>/gzdoom/`.
3. Load an IWAD (`doom.wad`, `doom2.wad`, `freedoom1.wad`, ...) as content.
   Any other `.wad`/`.pk3` (e.g. Brutal Doom's `brutalv22.pk3`) is loaded as a
   mod: the core looks for an IWAD next to the mod, then in
   `<system dir>/gzdoom/`, preferring `doom2.wad` (any letter case), then
   Plutonia, TNT, Doom, and Freedoom.

RetroArch's video driver must be `gl` (OpenGL core).

Configs and savegames are written to `<RetroArch save dir>/gzdoom/`.

## How it works

The platform layer lives in `src/common/platform/libretro/`:

- `lr_main.cpp`: the `retro_*` API. GZDoom's main loop never returns, so the
  engine runs as a coroutine (`lr_coroutine.cpp`: Win32 fibers / ucontext) on
  the frontend's thread. Each `retro_run()` resumes it, and the framebuffer's
  `SwapBuffers()` yields back after presenting one frame.
- `lr_video.cpp`: creates the GL/GLES framebuffer on the frontend's context,
  loads GL entry points through `get_proc_address`, and remaps framebuffer 0 to
  the frontend's FBO.
- `lr_input.cpp`: RetroPad to `KEY_PAD_*` events and joystick axes.
- `lr_system.cpp`, `lr_paths.cpp`, `lr_startscreen.cpp`: logging, errors and
  file locations.

The ZWidget launcher and error windows, SDL, GTK and Vulkan are left out of
the core build.
