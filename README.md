<p align="center">
  <img src="screenshots/instantnes_logo.png" alt="InstantNES project logo" width="680">
</p>

<h1 align="center">InstantNES</h1>
<p align="center"><strong>A portable C11 Nintendo Entertainment System emulator for Linux.</strong></p>
<p align="center">Version 0.1 · Development snapshot · Ubuntu / Linux X11</p>

<p align="center"><strong>Created 100% using ChatGPT 6.2 Instant, under the direction of HodgkinsStudios.</strong></p>

## Overview

**Project status: Technical demo / showcase.** This repository is retained as a technical showcase. For the actively maintained NES and Famicom emulator from HodgkinsStudios, see [CipherNES](https://github.com/HodgkinsStudios/CipherNES).

InstantNES is an experimental Nintendo Entertainment System emulator combining a reusable C11 emulation core with a native X11 desktop frontend. The project focuses on cycle-level emulation and hardware behavior.

## Features

- **Portable C11 core:** CPU, PPU, APU, cartridge mapper support, and a reusable shared-library interface (`libinstantnes.so`).
- **ROM loading:** iNES and NES 2.0 formats for supported cartridges.
- **Desktop frontend:** Native X11 menus, ROM selection, reset, audio, and keyboard/gamepad input with configurable bindings.
- **Display modes:** Windowed and aspect-ratio-preserving fullscreen. Press **Esc** to toggle.
- **Save states:** Five selectable save-state slots.
- **Presentation:** Offscreen UI composition and optimized software rendering.

## Accuracy and validation

<p align="center">
  <img src="screenshots/accuracycoin/final_results_101_of_147.png" alt="AccuracyCoin final results showing 101 of 147 tests passed" width="512">
</p>

<p align="center"><strong>101 / 147 passed · 68.71% · 46 not passing</strong></p>

| Validation metric | Result |
| --- | ---: |
| AccuracyCoin tests passed | 101 / 147 |
| Tests not passing | 46 |
| Pass rate | 68.71% |
| Native regression executables | 11 / 11 passed |
| Repeatability | Two identical headless runs |

Results correspond to the Pass 41 development snapshot. Native regression coverage includes DMA bus tracing, snapshot replay and sprite-zero pixel composition. The headless runner is available in `tools/`; the AccuracyCoin ROM must be supplied separately.

These results measure the tested hardware behaviors and do not establish overall game compatibility.

## Build on Ubuntu

**Requirements:** C11 compiler, CMake, X11 development headers, and an X11 desktop session (or compatible X server).

```bash
sudo apt update
sudo apt install build-essential cmake libx11-dev zenity
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/instantnes
```

For a core-only build:

```bash
cmake -S . -B build-core -DIN_BUILD_FRONTEND=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core -j"$(nproc)"
```

## Controls

| Action | Default keyboard input |
| --- | --- |
| D-pad | Arrow keys |
| A / B | X / Z |
| Start / Select | Enter / Left Shift |
| Windowed ↔ Fullscreen | Esc |

Open a ROM with **File → Open NES ROM**. Change bindings through **Config → Input**; configuration is stored under `~/.local/share/InstantNES/` by default. Use **System → Save State Slot** to select a slot, then **Save State** or **Load State**.

## Repository structure

```text
InstantNES/
├── include/             # Public emulator API
├── src/core/            # Portable C11 emulation core
├── src/frontend/        # X11 frontend and audio
├── tests/               # Native regression tests
├── tools/               # Headless AccuracyCoin runner
├── screenshots/         # Project logo, icon, and AccuracyCoin result
├── CMakeLists.txt
├── LICENSE
└── README.md
```

## Known limitations

InstantNES is experimental. Some CPU/PPU/APU behaviors, cartridge configurations, and mapper features may be incomplete or inaccurate; not all games will work. The cycle-level migration is incomplete. Save states use snapshot format v6; earlier formats are unsupported. Performance and fullscreen presentation can vary with the Linux desktop and graphics driver. The frontend targets X11; there is no GTK3 frontend or stretched fullscreen mode.

## Development credits

Developed by HodgkinsStudios using ChatGPT 6.2 Instant.

## License

InstantNES is released under the [MIT License](LICENSE). No commercial game ROMs or BIOS files are included. InstantNES is an independent project and is not affiliated with or endorsed by Nintendo.
