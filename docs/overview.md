# OpenIRis — Overview

OpenIRis is an open-source universal remote control built on the ESP32, configured through a browser-based Svelte app; all data lives on the device in an open binary format with no cloud dependency.

## Status

| Area | State |
|---|---|
| Dev container | Built |
| Configurator: layout loading + SVG preview | Built |
| Configurator: State/Item editing | Built |
| Configurator: export `remote.bin` | Built |
| Configurator: import `remote.bin` | Built |
| Configurator: button action assignment | Built |
| Configurator: send config to remote over USB (Web Serial) | Built |
| Firmware: binary config reader | Built |
| Firmware: LVGL display rendering | Built |
| Firmware: button input (74HC151 muxes + rotary encoder) | Built |
| Firmware: navigation, sequences, power management | Built |
| Firmware: IR transmit (NEC, Samsung, Sony, RC5) | Built |
| Firmware: verified on physical hardware | Planned |

## Terminology

| Term | Definition |
|---|---|
| **State** | The core UI building block. Every screen the remote can show is a State. |
| **State Type** | One of three values: **Root** (home screen, always present), **Persistent** (a durable activity — only one active at a time), or **Ephemeral** (a transient overlay that does not change the active state). |
| **Item** | A single entry within a State — currently just a display string. Later: navigation targets, command triggers. |
| **Remote Layout** | A `.toml` file for one hardware variant: an embedded SVG skin, the screen and button descriptors, and a `[hardware]` table mapping physical inputs to button codes. |
| **Button Code** | A named constant (e.g. `VOL_UP`) identifying a *logical* button. Physical inputs map to button codes through the layout's `[hardware]` table, so the same firmware runs on differently wired remotes. Defined in both the firmware (`button_codes.h`) and the configurator (`button-codes.ts`), kept in sync manually. |
| **Menu Button** | A button code (`MENU_UP`, `MENU_DOWN`, `MENU_SELECT`, `MENU_BACK`, `MENU_HOME`) that drives the on-device screen UI. Never assignable. |
| **Input Address** | A physical input on the remote: `mux_index << 3 \| channel` for mux inputs, or one of the rotary encoder addresses. |
| **`remote.bin`** | The binary config file written by the configurator and read by the firmware. |

## Repository Structure

```
openiris/
├── .devcontainer/
│   ├── devcontainer.json
│   ├── Dockerfile
│   └── scripts.sh
├── brand/                  Logo assets and brand guide
├── docs/                   Spec documents
├── source/
│   ├── configurator/       Svelte 5 + TypeScript web app (Vite 6)
│   │   ├── layouts/        Remote layout descriptors (.toml files)
│   │   ├── public/         Static assets (app-config.json, favicon)
│   │   └── src/            Application source
│   └── firmware/           ESP-IDF project for the ESP32 (see docs/firmware.md)
│       ├── components/     config, runtime, ir, input, storage, upload, display, ui, board, types
│       ├── main/           Wiring and the event loop
│       └── test/host/      Host-side unit tests + configurator-written fixture
└── temp/                   Scratch documents — not authoritative
```

## Dev Container

A single devcontainer provides a reproducible environment for both the firmware and configurator.

- **Base image:** `espressif/idf:v5.3` — IDF 5.x, xtensa/RISC-V toolchains, all build deps pre-installed
- **Node.js:** Added via the `ghcr.io/devcontainers/features/node:1` feature (LTS)
- **`IDF_PATH`:** set to `/opt/esp/idf` — picked up automatically by the ESP-IDF VS Code extension
- **Component manager:** upgraded to `idf-component-manager` 2.x in the Dockerfile; the 1.5.x release bundled with IDF 5.3 cannot parse current LVGL registry metadata
- Both `idf.py build` and `npm run dev` work immediately inside the container

## End-to-End Data Flow

```
app-config.json
  → loadAppConfig()           reads defaultLayout id + available layout paths
  → loadLayout(path)          fetches .toml, parses with smol-toml → RemoteLayout (incl. [hardware])
  → RemotePreview             inlines SVG, wires click interactions
  → InspectorPanel            state, screen button and physical button editing
  → ConfiguratorStore         devices, sequences, states in memory
  → ImportExportService       serializes to remote.bin (v6), incl. the hardware section
  → Export (download)  or  Send to remote (Web Serial → firmware upload task)
  → storage                   SD card if present, otherwise internal flash
  → iris_config_load_buffer() parses remote.bin into typed pools
  → input                     mux/encoder events mapped through the hardware section
  → runtime                   navigation, sequences, power management
  → ir_tx / ui                RMT IR output; LVGL screens on the ILI9341
```

## Deferred

- Layout switcher UI (app-config.json supports multiple layouts; picker not built)
- Raw IR codes, REST and Matter device functions in firmware
- Screen button icons
- Sleep and battery management
- Serving the configurator from the device itself
- Button code enum consolidation (C and TS enums are manually synced)
