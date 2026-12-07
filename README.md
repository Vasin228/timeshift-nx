<div align="center">

[English](README.md) | [Русский](README_RU.md)

<br />

<img src="assets/banner.jpg" alt="TimeShift for Nintendo Switch" width="100%" />

# TimeShift NX

**Native Xbox 360 Static Recompilation Port of TimeShift for Nintendo Switch (`deko3d`)**

<p align="center">
  <img src="https://img.shields.io/badge/Nintendo%20Switch-Horizon%20OS-E60012?style=for-the-badge&logo=nintendo-switch&logoColor=white" height="28" alt="Nintendo Switch" />
  <img src="https://img.shields.io/badge/Renderer-deko3d%20(Tegra%20X1)-76B900?style=for-the-badge&logo=nvidia&logoColor=white" height="28" alt="deko3d" />
  <img src="https://img.shields.io/badge/Arch-AArch64%20%7C%20C%2B%2B23-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" height="28" alt="AArch64 C++23" />
  <img src="https://img.shields.io/badge/License-GPL--3.0-4A5568?style=for-the-badge" height="28" alt="GPL-3.0" />
  <img src="https://img.shields.io/badge/Latest%20Build-p310--notel-2EA44F?style=for-the-badge" height="28" alt="Latest Build p310-notel" />
</p>

<p align="center">
  <a href="https://vasin228.github.io/timeshift-nx/">
    <img src="https://img.shields.io/badge/Web%20Installer-Build%20Your%20Switch%20Package-38A8FF?style=for-the-badge&logo=googlechrome&logoColor=white" height="34" alt="TimeShift NX Web Installer" />
  </a>
  <a href="https://boosty.to/vasin228">
    <img src="https://img.shields.io/badge/Support%20the%20Project-Boosty%20Donate-F15F2C?style=for-the-badge&logo=boosty&logoColor=white" height="34" alt="Support on Boosty" />
  </a>
</p>

</div>

---

The project runs natively on physical Nintendo Switch hardware without emulators: it compiles into a standalone `.nro` binary via `deko3d`, plays intro and campaign cutscenes, operates menus and saves/checkpoints, loads all 24 campaign levels, and delivers complete physics, time manipulation mechanics, clean XMA2/FMOD audio, full campaign shaders (`15,961` translated / `16,827` `uam` variants), **540p/720p scaling with FidelityFX FSR 1 / CAS + FXAA**, **Right-Stick click (`RS`) gyroscope aiming**, and **native Xbox 360 achievements with PortZone export**.

Please open an **Issue** for any bugs found; Pull Requests and contributions are also welcome.

---

## Key Features (`p310-notel`)

- **Portable & Docked Optimization:** Default `540p` (`960x540`) internal scaling with single-pass FidelityFX CAS / FSR 1 upscaling and FXAA, cutting GPU frame time to target smooth gameplay on Switch clocks (with user-selectable `540p` / `720p` / `Auto` and `30` / `60` / `Off` FPS cap).
- **Gyroscope Aiming (`RS` Toggle):** Built-in SixAxis gyro aim (`Off`, `RS`, `Always`) defaulting to `RS` (Right Stick click, synced with in-game Aim/Zoom). Automatically disables gyro aim when reloading (`X`), switching weapons (`Y`), or when the camera exits ADS zoom.
- **Xbox 360 Achievements & PortZone Support:** Native unlock popup toasts, scrollable in-game **Achievements** overlay with XDBF icons (`VIEW` from the `Hold +` menu), persistent unlocks in `user/achievements/565507DA.toml`, and automatic `user/achievements/names.toml` + `icons/*.png` export on startup for [PortZone](https://github.com/JohnUzoka/portzone-nx).
- **Memory & Stutter Fixes:** Bounded guest backing pool (`16 MiB` spare granules) preventing long-session OOM crashes, tuned `256 MiB` texture reserve eliminating mid-combat eviction/re-upload spikes, buffered async pipeline list syncing, and zero-telemetry (`notel`) builds.

---

## In-Game Graphics, Gyro, Achievements & Level Menu (`Hold +`)

Hold **`+`** for ~0.5 seconds at any time (main menu or in-game) to open the **RENUT GRAPHICS MENU**.  
*(A quick tap of `+` still opens the normal game pause menu.)*

- **Controls:** `D-Pad Up/Down` to move, `D-Pad Left/Right` or `A` to change, `B` or `Hold +` to close.

| Option | Values | Description |
|---|---|---|
| **FPS HUD** | `ON` / `OFF` | Shows/hides real-time FPS, min FPS, frame time, and GPU time at the top |
| **FPS LOCK** | `30`, `60`, `OFF` | Target frame rate cap |
| **RESOLUTION** | `Auto`, `540p`, `720p`, `360p`, `900p`, `1080p` | Internal rendering resolution (`540p` recommended for handheld) |
| **FXAA** | `ON` / `OFF` | Fast approximate anti-aliasing |
| **FSR 1** | `OFF`, `Low`, `Med`, `High`, `EASU` | FidelityFX sharpening / upscaling (`Med` recommended) |
| **SHADOWS 1024** | `ON` / `OFF` | Toggles dynamic 1024x1024 shadow maps (turn `OFF` for extra FPS in heavy scenes) |
| **DRAW DIST** | `MAX`, `200M`, `120M`, `80M`, `55M`, `40M` | Caps camera far-plane draw distance |
| **ANISO FILTER** | `Game`, `2x`, `4x`, `8x` | Anisotropic texture filtering level |
| **SKIP D3D COPY** | `ON` / `OFF` | Bypasses redundant original Xbox D3D ring-buffer writes/copies |
| **ZCULL RST** | `ON` / `OFF` | Hardware ZCull optimization *(restart required)* |
| **DEPTH CMP RST** | `ON` / `OFF` | Hardware depth compression with safe GM20B depth resolve *(restart required)* |
| **AUDIO REVERB** | `ON` / `OFF` | Software DSP reverb (keep `OFF` for extra CPU headroom) |
| **GYRO AIM** | `Off`, `RS`, `Always` | SixAxis gyroscope aiming (`RS` activates on Right Stick click with auto-cancel on reload/unzoom) |
| **GYRO SENS** | `Low`, `Med`, `High`, `Ultra` | Gyroscope aiming sensitivity |
| **LEVEL JUMP** | `OFF`, `01 CITY 1` .. `24 FINAL` | Replaces the next loaded campaign map with the selected level (via New Game / Continue / Restart) |
| **ACHIEVEMENTS** | `VIEW` | Opens the Xbox 360 achievements viewer with icons and descriptions |
| **SAVE CONFIG** | `APPLY` | Saves current settings to `sdmc:/switch/timeshift/timeshift.toml` |

---

## How to Build

### Prerequisites:
- **devkitPro** (`dkp-pacman`) with Switch packages:
  - `devkitA64` (`aarch64-none-elf-g++`), `libnx`, `deko3d`, `devkitpro-pkgbuild-helpers`
  - Switch portlibs: `switch-ffmpeg`, `switch-dav1d`, `switch-zlib`
- **Linux or WSL2** (Ubuntu/Debian), **Python 3.10+**, **CMake 3.25+**, **Ninja**.
- **Supported Xbox 360 Dump (`default.xex`)**:
  - `SHA-256`: `0EB9B13DE4B44B14F89907B91973209112BCA8F229CF7B55E26CC5DAA0841050`
  - *(Other revisions or Title Updates have different function addresses and will fail or crash without updating `private/app/timeshift_manifest.toml`.)*

### Build Commands:

1. **Generate guest C++ sources locally** from your `default.xex` (`private/dump360/default.xex`) using ReXGlue codegen (`private/app/timeshift_manifest.toml` -> `private/app/generated/`).
2. **Configure & build internal runtime (`private/sdk`):**
   ```bash
   cmake -S private/sdk -B build/sdk-switch -G Ninja \
     -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake \
     -DCMAKE_BUILD_TYPE=RelWithDebInfo
   ninja -C build/sdk-switch rexaudio rexruntime
   ```
3. **Build Switch binary (`timeshift.nro`):**
   ```bash
   TIMESHIFT_PART=310 TIMESHIFT_DEV_BUILD=0 TIMESHIFT_DETAILED_TELEMETRY=0 \
   REXGLUE_SDK_DIR=$PWD/private/sdk REXGLUE_SDK_OUT=$PWD/private/sdk/out/switch-arm64 \
     python3 tools/build_switch_app.py
   ```
   The output binary will be created at: `build/app-switch/timeshift.nro`.

---

## Running on Nintendo Switch

> **Easiest Way — [Web Installer](https://vasin228.github.io/timeshift-nx/):** Open `https://vasin228.github.io/timeshift-nx/` in Chrome/Edge/Firefox, select your Xbox 360 TimeShift `.iso` or extracted folder, and let your browser extract/compile all shaders (`deko3d_glsl.bin` + `deko3d_shaders.bin`) and stream a ready-to-extract `timeshift.zip` straight to your PC.
>
> **Important:** Original game assets are copyrighted and NOT included in this repository. You must supply your own extracted TimeShift game files (Xbox 360 version).

1. Create a folder on your Switch SD card:
   ```
   /switch/timeshift/
   ```
2. Copy the following files into that folder:
   - `timeshift.nro`
   - `timeshift.toml`
   - `deko3d_shaders.bin` (and `pipeline_list.bin` if generated)
   - `game/` folder with extracted TimeShift game data.
3. **Launch ONLY via Title Override (or 39-bit Forwarder):**  
   Hold **R** while launching any installed retail game on your Switch to open hbmenu with full memory access.  
   *Do NOT launch via the Album (Applet Mode), or the game will crash due to out-of-memory errors!*

---

## How to Contribute (Pull Requests)

If you manage to fix any of the remaining issues or improve performance:
1. **Fork** this repository to your own GitHub account.
2. Commit your fixes in your fork.
3. Submit a **Pull Request** to this repository.
4. Working pull requests will be reviewed and merged promptly.

---

## Credits & Acknowledgments

- **[@Oleksa126](https://github.com/Oleksa126) (Oleksandr Bazavliak):**  
  Special thanks and deep gratitude for his fork ([Oleksa126/timeshift-nx](https://github.com/Oleksa126/timeshift-nx)), which contributed:
  - Dynamic heap initialization via `__libnx_initheap` (~2.4 GB process RAM) preventing out-of-memory crashes.
  - Backing memory granule pooling and decommit rounding in `guest_memory_switch.cpp`.
  - Fix for `EncodeUnorm24` depth overflow in `depth_resolve.hlsli`, which resolved the fullscreen depth-of-field blur issue.
  - Fix for storm and weather lightning occlusion through indoor walls in `pipeline.cpp`.
  - Texture header protection for GPU-written surfaces during dynamic streaming.
  - GPU submit telemetry and draw history tracking.
- **ReX / xenia team:** For foundational Xbox 360 static recompilation and emulation research.
- **devkitPro & switchbrew team:** For `libnx`, `deko3d`, and the homebrew toolchain.

---

## License & Disclaimer

TimeShift is a registered trademark of Saber Interactive / Sierra / Activision. This repository is an unofficial, non-commercial reverse-engineering and static recompilation research project.

The source code in this repository is licensed under the **GNU General Public License v3.0** ([LICENSE](LICENSE)), with the ReXGlue SDK (`private/sdk/`) under the **BSD 3-Clause License** ([private/sdk/LICENSE](private/sdk/LICENSE)), and third-party components under their respective open-source licenses — see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the full list and links.

Original game assets (models, textures, audio, scripts), `default.xex`, statically recompiled game code (`private/app/generated/`), and precompiled game shader caches (`deko3d_shaders.bin`, `deko3d_glsl.bin`) are copyrighted by their respective owners and are **NOT** included in this repository.
