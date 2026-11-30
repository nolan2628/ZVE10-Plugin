<div align="center">

# ZVE10-Plugin

**A lightweight on-camera plugin that unlocks extra features for the Sony ZV-E10 (Gen 1, `ILCE-ZV-E10`)**

Non-destructive · Clean semi-transparent menu · Instant safe rollback

<p>
  <img src="https://img.shields.io/badge/Camera-Sony%20ZV--E10%20(Gen%201)-black?style=flat-square" height="20" alt="Target Camera">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue?style=flat-square" height="20" alt="GPL-3.0 License"></a>
  <a href="https://github.com/nolan2628/ZVE10-Plugin/stargazers"><img src="https://img.shields.io/github/stars/nolan2628/ZVE10-Plugin?style=flat-square" height="20" alt="GitHub Stars"></a>
  <a href="https://github.com/nolan2628/ZVE10-Plugin/issues"><img src="https://img.shields.io/github/issues/nolan2628/ZVE10-Plugin?style=flat-square" height="20" alt="GitHub Issues"></a>
  <a href="https://discord.gg/wdF3y3xCYR"><img src="https://img.shields.io/badge/Discord-Join%20Community-5865F2?style=flat-square&logo=discord&logoColor=white" height="20" alt="Discord"></a>
  <a href="#sponsor"><img src="https://img.shields.io/badge/Sponsor-Token%20Support-ff69b4?style=flat-square&logo=githubsponsors&logoColor=white" height="20" alt="Sponsor"></a>
</p>

**English** · [简体中文](README.md)

[Key Features](#-key-features) · [For AI Agents](#-if-you-are-an-ai-agent-start-here) · [User Guide](#-user-guide) · [Feature Roadmap](#-feature-roadmap) · [Safety](#-safety--recovery) · [Developer Guide](#️-installation--developer-guide) · [Community](#-community) · [Sponsor](#sponsor) · [Acknowledgments](#-acknowledgments)

</div>

---

## ✨ Key Features

> [!NOTE]
> This plugin is under active development. Released features have been verified on real camera hardware; other entries in the menu are placeholders for upcoming updates.

- **🎨 Custom Film Filters (LUT) · Dual Built-In Bundles & SD Hot-Import**  
  Integrates `ZV-E10-Custom-LUT v0.2.1` presets and `v0.2.0` kernel gamma resampling fix: ships with the **18-look default bundle** (Sony + refitted Fuji RFCEX + Ricoh) plus a second built-in **Fuji 12** bundle (`RealaAce`, `Eterna`, `BleachBypass`, `Acros`) switchable without an SD card, 7-axis real-time tuning, and `ZVLOOK01` `.bin` hot-import from `ZVC\`.

- **🌈 Real-Time 2D Color Palette · Style/Tone & WB Shift Floating Pad**  
  A compact touch-draggable 2D pad in the bottom-left corner of live view with two switchable modes: **Color/Tone** (`Color` warmth/richness & `Tone` clarity/depth, `-9.0 ~ +9.0`) and **White Balance Shift** (`B-A` & `M-G`, `-9.0 ~ +9.0`). Composes directly on top of stock color or any active LUT in real time via the ISP, includes a quick side filter picker and one-tap reset, and toggles via **long-pressing `Fn` (`≥500ms`)** while keeping a short press for the stock Fn menu.

- **👆 Full Native Menu, Fn & Playback Touch Control (MTF2)**  
  Brings native touch navigation to the Gen 1 ZV-E10 stock UI: stock **MENU** (tabs, page dots, swipe paging, rows, level-2 popups), **Fn** 2×6 grid, and **playback** swipe navigation, double-tap / pinch-to-zoom, and drag panning. Can be toggled on/off anytime in Settings.

- **📐 Aspect Ratio Guides · 12 Framing Presets**  
  Non-destructive live-view framing masks (`2.39:1`, `2.35:1`, `16:9`, `4:3`, `1:1`, `9:16`, etc.) with adjustable mask opacity and rule-of-thirds overlay lines.

- **🖥️ 11-bit Real-Time Display Calibration · LCD-Only**  
  Drives the on-camera display pipeline (3×3 color matrix + 3×33 1D LUT) in RAM only, improving rear-LCD viewing accuracy **without altering recorded JPG/RAW stills or video files**. Supports 8-axis tuning (Temperature, Tint, Saturation, Contrast, Gamma, R/G/B gains from `-30` to `+30`), presets (`D65 Standard`, `Apple P3`, `Cool Clear`, `High Contrast`, `Low Sat`), and one-tap original comparison, persisting cleanly across playback and half-press AF via `.data` source-template patching with zero background polling.

- **📶 One-Tap 5GHz Wi-Fi Toggle · China-Standard Auto Band**  
  Toggle 5GHz / stock 2.4GHz Wi-Fi directly inside **Settings & Safety** without patching stock menus, using standard China-region 5GHz `Auto` band selection for reliable transfers.

- **🔊 Custom Shutter Sounds · Per-Frame Burst Trigger & Shooting Mini Widget**  
  Includes 2 built-in presets (**Crisp Shutter** and **Electronic Chime**) and loads SD card `.WAV` files; hooks OSAL exposure notifications so **both single shots and continuous burst frames (mechanical/silent)** trigger synced shutter sounds per frame, with an optional shooting mini widget for quick switching.

- **🎛️ Clean Overlay UI · Touch & Button Friendly**  
  A sleek semi-transparent monochrome menu sits over your live view without hiding camera settings. Supports touch scrolling, automatic 180° flip-screen orientation adaptation for vlogging, as well as physical D-pad, `OK`, and dial controls.

- **🛡️ Built-in Safety · Back to Stock Anytime**  
  Simply remove the SD card or place an empty `ZVP_OFF` file on it to bypass the plugin on boot. You can also trigger a one-click Full Safe Reset right inside the menu.

---

## 🤖 If You Are an AI Agent, Start Here

> [!IMPORTANT]
> **AI Agent Installation & Deployment Entry**: This repository ships a dedicated Agent Skill with full safety guardrails.
> - Root routing guide: [AGENTS.md](AGENTS.md)
> - Install & troubleshooting Skill: [`.agents/skills/zve10-plugin-install/SKILL.md`](.agents/skills/zve10-plugin-install/SKILL.md)
>
> **Read Before Acting**: If you are helping a user build, verify, or install this plugin onto their ZV-E10, **read `SKILL.md` in full first** and strictly follow its guardrails (never run concurrent USB / `camtool` processes, always validate newly built binaries with `verify_elf_abi.py`, and always run `--check` before `--stage-tmp` and `--enable-preload`).
>
> **Tip for End Users**: Not comfortable with command-line tools? Just connect your camera over USB and ask your AI coding assistant (Antigravity, Claude Code, Cursor, etc.) to follow `.agents/skills/zve10-plugin-install/SKILL.md` — it will **automatically pick the English (`--lang en`) or Chinese build based on your language** and guide you through the entire setup.

---

## 📖 User Guide

### 1. Opening & Navigating the Menu
- **Toggle Menu**: Press the **C1 button** on top of your camera to show or hide the plugin menu.
- **Avoid Accidental Presses**: Inside **Settings & Safety**, switch the C1 button mode to **Long-Press (≥500ms)** so a quick press keeps your original camera shortcut while a long press opens the plugin.
- **Controls**:
  - **Touch**: Tap buttons or swipe the left sidebar; touch coordinates automatically adapt when the screen is flipped 180° forward.
  - **Physical Controls**: Navigate smoothly with the D-pad, control dials, and `OK` button.

### 2. Adding Your Own Shutter Sounds
1. Prepare a `.wav` (or `.WAV`) audio file. Ready-to-use sample files are available in [assets/sounds/](assets/sounds/).
2. Copy the file into one of these folders on your SD card (the first path is recommended):
   ```text
   /PRIVATE/M4ROOT/GENERAL/SOUNDS/
   /PRIVATE/SONY/PRO/SOUNDS/
   /SOUNDS/
   ```
3. Insert the card, turn on the camera, and open **Shutter Sound** in the plugin menu to select, preview, and enable it. Turn on **Shooting Mini Widget** if you want quick switching right from the shooting screen.

> [!NOTE]
> **Formatting the SD card erases custom shutter sounds.** To keep them across formatting or card swaps, copy the WAV files to the camera's persistent internal folder `/tmp/zvp_sounds/` as well (`/tmp` is the persistent nflasha10 partition and survives reboots; the plugin scans the SD `SOUNDS` folders first, then this internal folder, and de-duplicates by filename with the SD copy taking priority).

**Persist to the camera's internal storage**: connect the camera over USB (Mass Storage mode) and run from the repository root:

```bash
uv run python tools/persist_zve10_sounds.py path/to/your-sounds/*.wav
```

The tool validates WAV format, size, and duration first, then writes to `/tmp/zvp_sounds/` via `cam.py put`; on firmware 2.03 where `0xFF01` writes are restricted, add `--staging` to use the Jiritsu staging flow. Add `--dry-run` to validate without connecting the camera.

> [!TIP]
> **Audio Requirements**: Use standard **uncompressed PCM WAV** files (`8/16/24/32-bit`, mono or stereo, `8000–192000 Hz`). Keep each file **under 1 MB and 5 seconds** (`0.1s – 1.5s` works best for continuous shooting).

### 3. Hot-Importing Custom LUT Bundles
1. Copy `ZVLOOK01`-formatted `.bin` filter bundles onto your SD card under either folder (the first path is recommended):
   ```text
   /ZVC/
   /PRIVATE/SONY/PRO/LUT/
   ```
2. Open the **Filter (滤镜)** tab in the plugin menu and tap the **SD Import icon** on the far right of the top bar to scan, validate, and hot-load custom bundles, or switch between **内置默认 (18 looks)** and **内置富士12 (12 looks)** at the bottom of the list anytime.

> [!NOTE]
> Bundles loaded through **SD Import** are saved to the camera's internal `/setting/zvc/`, so **formatting the SD card does not remove LUTs that were already imported**. The `ZVLOOK01` source bundle on the SD card is erased and only needs to be copied again if you want to re-import it.

### 4. Native Stock Menu & Fn Touch Control
- Whenever the plugin overlay is hidden, you can directly touch and swipe the stock **MENU** (tabs, page dots, horizontal swipe paging, rows, level-2 popups) and **Fn** 2×6 quick tiles.
- You can toggle **原厂菜单/Fn触控 (Native Menu/Fn Touch)** on or off anytime inside **Settings (设置)**.

---

## 📋 Feature Roadmap

The main menu contains **8 entries**. **Filter (Creative Look + LUT)**, **Shutter Sound**, **Aspect Ratio**, **Color Cal (Display Calibration)**, and **Settings (including 5GHz Wi-Fi Toggle, Native Menu/Fn Touch & Safe Reset)** are ready for daily use:

| # | Menu Entry | Status | Description |
| :---: | :--- | :---: | :--- |
| 1 | **Filter (`滤镜`)** | ✅ Ready | Creative Look + LUT unified: 18-look default & 12-look Fuji built-ins, 7-axis tuning, Palette/WB pad, SD `.bin` hot-import |
| 2 | **Shutter Sound (`快门音`)** | ✅ Ready | 2 built-in presets, SD WAV, per-frame burst trigger, and shooting mini widget |
| 3 | **Aspect Ratio (`比例`)** | ✅ Ready | 12 framing ratio masks, adjustable opacity, and rule-of-thirds guides |
| 4 | **Color Cal (`校色`)** | ✅ Ready | 11-bit LCD-only display calibration (8 axes, 5 presets, one-tap compare, zero-flicker `.data` source patching) |
| 5 | **2K cRAW (`cRAW`)** | 🧪 Experimental | Experimental 2K in-memory cRAW test controls and telemetry |
| 6 | **USB Rec (`外录`)** | 🚧 Planned | Reserved menu slot; coming in a future update |
| 7 | **Oversampling (`超采`)** | 🚧 Planned | Reserved menu slot; coming in a future update |
| 8 | **Settings (`设置`)** | ✅ Ready | 5GHz Wi-Fi toggle (China Auto), C1 trigger mode, 180° flip adaptation, Native Menu/Fn touch toggle, and full safe reset |

---

## 🛡️ Safety & Recovery

Safety and reversibility come first. You can return to 100% stock camera behavior at any time in three easy ways:

1. **No Card, No Plugin**: If no SD card is inserted at boot, the plugin stays completely inactive.
2. **SD Card Kill-Switch (`ZVP_OFF`)**: Create an empty file named `ZVP_OFF` (no extension) in the root folder of your SD card to disable the plugin on startup.
3. **One-Click Safe Reset**: In **Settings & Safety**, tap **Safe Reset** twice within 3 seconds to revert LUTs/Palette, Display Calibration, Wi-Fi settings, shutter sounds, and button preferences back to stock defaults.

> [!CAUTION]
> **Disclaimer**: This is an unofficial experimental plugin built exclusively for the first-generation **Sony ZV-E10 (`ILCE-ZV-E10`)**. It does not support the ZV-E10 II or other camera models. Back up your camera settings before use; you assume all risks.

---

## 🛠️ Installation & Developer Guide

> Deployment is performed over USB to `/log/libzve10plugin.so` via stock `dmode=3p` (`preload`). Because stock `2.02 / 2.03` retail firmware defaults to warm-boot (`warm.mode=2`), which skips `bootin.elf` and bypasses `preload` across reboots, run `--enable-coldboot` (which backs up `/setting/kemco.txt` locally first and safely flips `warm.mode` to `0` with SHA-256 verification) for ~1s persistent cold-boot loading across reboots, and revert anytime with `--restore-warmboot`.

> [!WARNING]
> **Important USB Driver & On-Camera Prompt Notice (Windows)**:
> 1. **Install `libusbK` for Both USB PIDs via Zadig**: Download [`zadig-2.9.exe`](https://github.com/pbatard/libwdi/releases/download/v1.5.1/zadig-2.9.exe), set the camera USB Connection to **Mass Storage** (if stuck in MTP / PC Remote `0x0994`, switch back to Mass Storage first), enable `Options -> List All Devices` in Zadig, and install **`libusbK`** for both the Mass Storage PID (**`054C:0D95`**) and the Sony Service Mode PID (**`054C:0336`**).
> 2. **Do NOT Unplug the Cable**: When connecting USB or communicating with the camera, seeing **"Check the connected device"** / **「请检查所连接的设备」** on the camera screen is **completely normal — NEVER unplug the USB cable**. Keep it connected and proceed.
> 3. **Firmware `2.01 / 2.02 / 2.03` Compatible**: Staging and probe commands use the Jiritsu (`/tmp/jiritsu/`) staging channel rather than `0xff01 FileControl` (disabled on `2.03`) and do not rely on on-camera `od`.

<details>
<summary><b>Click to expand: Build instructions, tests, USB staging commands & repository structure</b></summary>

### 1. Prerequisites
- **Direct Camera Loading (No Compiler Needed)**: Install [`uv`](https://docs.astral.sh/uv/) and clone with `--recursive` (or run `git submodule update --init third_party/camtool third_party/pmca`) to fetch the bundled USB debugger and auth layer, then push either prebuilt binary:
  - **English Lightweight Build**: [`prebuilt/libzve10plugin-en.so`](prebuilt/libzve10plugin-en.so) (strips CJK glyph bitmaps, compact footprint)
  - **Simplified Chinese Build (Default)**: [`prebuilt/libzve10plugin.so`](prebuilt/libzve10plugin.so)
- **Building from Source (Optional)**:
  - Host tests: Linux / WSL2 (`cmake`, `gcc`)
  - ARM cross-build: `arm-linux-gnueabi-gcc` / `arm-linux-gnueabi-g++`
  - Fetch all submodules (LVGL `v9.2.2` + Camtool + PMCA): `git clone --recursive ...` or run `git submodule update --init --recursive`

### 2. Build & Verify (Optional)
```bash
# 1. Fetch LVGL submodule (required only when building from source)
git submodule update --init --recursive

# 2. Run host unit tests
cmake -S . -B build-host -DZVP_BUILD_HOST_TESTS=ON
cmake --build build-host -j
ctest --test-dir build-host --output-on-failure

# 3. Cross-compile for ZV-E10 (ARMv7 soft-float: add -DZVP_LANG_EN=ON for English UI)
cmake -S . -B build-arm-en -DCMAKE_TOOLCHAIN_FILE=cmake/zve10_arm_soft.cmake -DZVP_LANG_EN=ON
cmake --build build-arm-en -j

# Or Chinese build:
cmake -S . -B build-arm -DCMAKE_TOOLCHAIN_FILE=cmake/zve10_arm_soft.cmake
cmake --build build-arm -j
```
```powershell
# Verify ELF & glibc 2.11.2 ABI compatibility (English or Chinese build)
uv run --with pyelftools python tools/verify_elf_abi.py prebuilt/libzve10plugin-en.so
uv run --with pyelftools python tools/verify_elf_abi.py prebuilt/libzve10plugin.so

# Regenerate ZH & EN subset fonts if UI strings were edited
uv run --with pillow python tools/gen_zh_font.py
```

### 3. Load onto Camera via USB
The helper script supports `--lang en` (English UI) and `--lang zh` (Chinese default), preferring matching local `build-arm*` outputs and falling back to [`prebuilt/libzve10plugin-en.so`](prebuilt/libzve10plugin-en.so) or [`prebuilt/libzve10plugin.so`](prebuilt/libzve10plugin.so), using `third_party/camtool/cam.py` (overridable via `--cam-py` / `ZVP_CAM_PY`).

1. **Install Windows USB Driver (First Time)**: Download [`zadig-2.9.exe`](https://github.com/pbatard/libwdi/releases/download/v1.5.1/zadig-2.9.exe), turn on your camera with USB Connection set to **Mass Storage**, connect it to the PC, enable `Options -> List All Devices` in Zadig, and install **`libusbK`** for both **`054C:0D95`** and Service Mode **`054C:0336`**.
2. **Keep Cable Connected**: If the camera screen displays **"Check the connected device"** (**「请检查所连接的设备」**), this is **normal — do NOT unplug the USB cable**. Proceed with the commands below:

```powershell
# 1. Check connection, warm.mode, and firmware bytes (read-only, 2.02/2.03 safe)
uv run python tools/probe_zve10_runtime.py --check

# 2. Check current preload, warm.mode, and boot guard counters (read-only)
uv run python tools/probe_zve10_runtime.py --preload-status

# 3. Clean stale files/logs on camera and push plugin to /log/libzve10plugin.so (use --lang zh for Chinese UI)
uv run python tools/probe_zve10_runtime.py --lang en --stage-tmp

# 4. Enable preload (takes effect after reboot)
uv run python tools/probe_zve10_runtime.py --enable-preload

# 5. (Optional, ~1s persistent cold-boot on retail 2.02/2.03) Back up /setting/kemco.txt & switch warm.mode=0
uv run python tools/probe_zve10_runtime.py --enable-coldboot

# 6. Reboot camera and wait for reconnection
uv run python tools/probe_zve10_runtime.py --reboot

# 7. View runtime logs (use --reset-boot-guard if watch-dog tripped during testing)
uv run python tools/probe_zve10_runtime.py --logs

# 8. Disable preload and restore stock boot (plus --restore-warmboot if warm.mode=0 was enabled)
uv run python tools/probe_zve10_runtime.py --disable-preload
uv run python tools/probe_zve10_runtime.py --restore-warmboot
```

> **Important**: Never run multiple `camtool` / USB commands concurrently. Always serialize stage, reboot, and log commands.

### 4. Repository Structure
```text
ZVE10-Plugin/
├── .agents/skills/         # AI Agent automated install & troubleshooting skill
├── assets/
│   ├── lut/              # Custom LUT kernel module & default look bundle
│   └── sounds/           # Sample WAV shutter sounds & placement guide
├── cmake/                # Cross-build toolchain & version scripts
├── docs/assets/          # Static image assets
├── include/              # Core headers
├── liro/                 # 2K in-memory cRAW hook assembly & linker script
├── prebuilt/             # Prebuilt camera libraries (libzve10plugin.so / libzve10plugin-en.so)
├── src/                    # Plugin sources & generated UI fonts
├── tests/                  # Host unit tests
├── third_party/
│   ├── camtool/            # Sony-ZVE-10-Camtool USB debugger (Git Submodule)
│   ├── lvgl/               # LVGL v9.2.2 graphics library (Git Submodule)
│   └── pmca/               # Sony-PMCA-RE USB auth dependency (Git Submodule)
├── tools/                  # Font generator, ABI checker & camera deployment helper
├── AGENTS.md               # AI Agent routing & safety guardrails
├── CMakeLists.txt
├── LICENSE
├── README.md
└── README.en.md
```

</details>

---

## 🤝 Community

Have feedback, feature ideas, or questions? Come chat with us on Discord:

<p>
  <a href="https://discord.gg/wdF3y3xCYR"><img src="https://img.shields.io/badge/Discord-Join%20Community-5865F2?style=for-the-badge&logo=discord&logoColor=white" height="28" alt="Discord"></a>
</p>

---

## Sponsor

If this project helps your research in Sony camera reverse engineering or cross-generation firmware porting, feel free to support ongoing R&D, hardware wear, and **AI token costs** via WeChat Pay or Alipay:

| WeChat Pay | Alipay |
| :---: | :---: |
| <img src="docs/assets/sponsor-wechat.jpg" width="220" alt="WeChat Sponsor"> | <img src="docs/assets/sponsor-alipay.jpg" width="220" alt="Alipay Sponsor"> |

---

## 🙏 Acknowledgments

This project builds on the research and open-source contributions of:

| Project | License | Reference |
| :--- | :---: | :--- |
| [Erlla/sony-a7m4-custom-firmware](https://github.com/erlla/sony-a7m4-custom-firmware) | `GPL-3.0` | Sony audio encoding, sample WAV sounds, and LUT research |
| [nolan2628/ZVE10-Astra-Public](https://github.com/nolan2628/ZVE10-Astra-Public) | `MIT` | ZV-E10 on-screen overlay rendering and input foundation |
| [dino2048/ZV-E10-5GHz-WiFi-Unlock](https://github.com/dino2048/ZV-E10-5GHz-WiFi-Unlock) | `MIT` | Gen 1 ZV-E10 native 5GHz Wi-Fi & channel unlock reference |
| [dino2048/ZV-E10-Custom-LUT](https://github.com/dino2048/ZV-E10-Custom-LUT) | `See repo` | Gen 1 ZV-E10 `zvc_fl4` kernel LUT protocol & `ZVLOOK01` bundle specification |
| [ivica00/bionz-x-research](https://github.com/ivica00/bionz-x-research) | `See repo` | ZV-E10 native MENU & Fn touch integration (`MTF2`) RE and port reference |
| [nolan2628/Sony-ZVE-10-Camtool](https://github.com/nolan2628/Sony-ZVE-10-Camtool) | `See repo` | ZV-E10 USB service-mode debugger, file staging, and reboot toolkit (`third_party/camtool` submodule) |
| [ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE) | `MIT` | Sony USB MSC/Senser authentication & transport library (`third_party/pmca` submodule) |
| [lvgl/lvgl](https://github.com/lvgl/lvgl) | `MIT` | Lightweight embedded UI library powering the overlay menu |

---

<div align="center">
Original code and docs are licensed under the <a href="LICENSE">GNU GPLv3</a> · Third-party components retain their respective licenses
</div>
