# Firmware

The firmware is an ESP-IDF application for the classic ESP32. It loads `remote.bin` (SD card first, internal flash as fallback), shows the current State's screen buttons on an ILI9341 display with LVGL, reads programmable buttons through up to three 74HC151 muxes plus an optional rotary encoder, and sends IR codes with the RMT peripheral. New configs arrive over USB serial from the configurator.

One firmware build serves every hardware variant. The pin map is fixed (Kconfig defaults); what is wired to each mux input is described by the `HARDWARE` section of `remote.bin`, which the configurator writes from the layout's `[hardware]` table.

## Status

| Feature | State |
|---|---|
| Binary config reader (v6, bounds-checked) | Built |
| Hardware section: mux input → logical button mapping | Built |
| Mux scanning (74HC151 ×3), debounce, hold-to-repeat | Built |
| Rotary encoder (PCNT quadrature + push switch) | Built |
| Runtime: navigation stack, Home/Back, button fallback | Built |
| Sequences with inter-action delay, pause, navigate | Built |
| Power management (active device sets, toggle/discrete, power-off-all) | Built |
| Session persistence (active state + assumed power) in NVS | Built |
| IR transmit via RMT: NEC, Samsung, Sony, RC5 | Built |
| IR transmit: raw timings | Deferred |
| LVGL 9 UI on ILI9341 | Built |
| Storage: SD card (SPI) with LittleFS flash fallback | Built |
| Config upload over USB serial | Built |
| Host unit tests (config, runtime, IR encoding, debounce, protocol) | Built |
| REST / Matter device functions | Deferred |
| Icons on screen buttons | Deferred |
| Sleep / battery management | Deferred |

*Built and host-tested; not yet verified on physical hardware.*

## Build

```bash
cd source/firmware
idf.py set-target esp32   # first time only
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

- **SDK:** ESP-IDF 5.3. The devcontainer upgrades `idf-component-manager` to 2.x because the version bundled with IDF 5.3 cannot parse current LVGL registry metadata.
- **Managed components:** `lvgl/lvgl` 9.4, `espressif/esp_lvgl_port`, `espressif/esp_lcd_ili9341` (declared in `components/display/idf_component.yml`), `joltwallet/littlefs` (in `components/storage/idf_component.yml`).
- **Partitions (`partitions.csv`, 4 MB flash):** `nvs` 24 KB, `factory` app 2 MB, `storage` LittleFS ~1.9 MB.
- **`sdkconfig.defaults`:** 1 kHz FreeRTOS tick (IR frame gaps, input scan timing), 8 KB main task stack, LVGL fonts (Montserrat 14/20, unscii 8/16 for the monospace wordmark).

### Host tests

The hardware-independent components compile on the dev machine with stub `esp_err.h` / `esp_log.h` and run under AddressSanitizer and UBSan:

```bash
cd source/firmware/test/host
make            # build + run
make fixture    # regenerate fixtures/remote.bin from the configurator serializer
```

`fixtures/remote.bin` is produced by the configurator's real serializer (`source/configurator/scripts/firmware-config.fixture.ts`), so the C tests check the firmware reads exactly what the configurator writes. The config tests also feed every truncation and every single-byte corruption of the fixture through the loader.

## Pin Map

Defaults target an ESP32-WROOM-32 DevKitC; every pin is overridable under **OpenIRis board** in `idf.py menuconfig`.

| Function | GPIO | Notes |
|---|---|---|
| SPI SCLK / MOSI / MISO | 18 / 23 / 19 | Shared by display and SD card (`SPI2_HOST`) |
| LCD CS / DC / RESET / backlight | 5 / 21 / 22 / 4 | ILI9341, 240×320, 40 MHz |
| SD card CS | 13 | Set to −1 to disable SD |
| Mux select S0 / S1 / S2 | 25 / 26 / 27 | Shared by all muxes (74HC151 A/B/C) |
| Mux 0 / 1 / 2 output (Y) | 34 / 35 / 36 | Input-only pins; the mux drives Y actively |
| Encoder A / B / push | 32 / 33 / 14 | Internal pull-ups enabled |
| IR LED driver | 17 | Drive the LED through a transistor. Not on WROVER modules |

Mux wiring: tie each 74HC151's enable (E) low; each button pulls its mux input low against a pull-up (default, `activeHigh = false`) or high against a pull-down (`activeHigh = true`).

## Components

```
source/firmware/
  components/
    types/      iris_types.h (shared C types), button_codes.h (button + event enums)
    config/     Binary loader: header, manifest, section indexes, record pools, hardware section
    runtime/    Navigation stack, button dispatch, sequences, power management, session save/restore
    ir/         ir_encode.c (protocol → mark/space timings, pure) + ir_tx.c (RMT transmitter)
    input/      debounce.c (pure) + input.c (mux scan task, PCNT encoder)
    storage/    SD card (FAT over SPI) + LittleFS; read/write remote.bin
    upload/     upload_protocol.c (pure line/command/CRC parsing) + upload.c (UART task)
    display/    ILI9341 via esp_lcd + esp_lvgl_port
    ui/         LVGL screens: message screen, state screen
    board/      Kconfig pin map, shared SPI bus init
  main/         Wiring and the event loop
  test/host/    Host-side unit tests and the binary fixture
```

Pure-logic components (`config`, `runtime`, `ir_encode`, `debounce`, `upload_protocol`) never include FreeRTOS or driver headers, which is what makes them host-testable. Side effects reach hardware only through callbacks supplied by `main`.

### `config`

Reads the whole file through an `iris_reader_t` (buffer-backed today) into typed pools: devices, functions, sequences, states, plus the hardware table. Every record is parsed through a bounds-checked cursor; a truncated or malformed record fails the load with `ESP_ERR_INVALID_SIZE` instead of reading past the buffer. The load also fails if the root state is missing. Unknown section tags (including the configurator metadata, `0xFF`) are skipped.

### `runtime`

Owns all remote behaviour. `iris_runtime_handle_button(code, event)` is the single entry point for input.

- **Navigation stack** (depth 8). The base is Root or the active Persistent state; Ephemeral states push on top. Navigating to Root or a Persistent state resets the stack. Home and Back follow the tables in [IR1](work/IR1-refactor-context-to-state.md).
- **Menu buttons** (`MENU_UP/DOWN/SELECT/BACK/HOME`) move the highlight, run the selected screen button, and navigate. The highlight is remembered per stack level, so Back restores it.
- **Physical buttons** resolve on the current state; an Ephemeral state with `button_fallback` falls back to the active state. Unassigned buttons do nothing, except `POWER`, which runs the built-in power-off-all.
- **Hold-to-repeat** applies only to `VOL±`, `DPAD_*`, `PAGE±` and menu up/down, and only to single-action assignments. Sequences and system functions never repeat.
- **Activation** of a Persistent state: power off devices only the old state needed, power on devices only the new one needs (300 ms between commands), run the old state's `on_deactivate`, switch, then run the new state's `on_activate`.
- **Power-off-all** (`POWER_OFF_ACTIVE` system function, or an unassigned `POWER`): run the active state's `on_deactivate`, power off every managed device not already believed off, clear the active state, and return to Root if the activity was on screen.
- **Toggle devices** only get their code when the assumed state differs from the target; `unknown` counts as different. Discrete devices always get their code.
- **Sequences** wait `delay_ms` between actions; `PAUSE` adds explicit waits. Nesting through activation hooks is capped at 4 to survive cyclic configs.
- **Session:** active state and assumed power per device, saved to NVS on every change and restored at boot without sending anything. Cleared when a new config is uploaded.

### `ir`

`ir_encode()` turns a protocol byte + 64-bit code into mark/space pulses, a carrier frequency, and a frame count/period. See [config-data-model.md](config-data-model.md#ir-code-conventions) for code conventions. `ir_tx_send()` converts pulses to RMT symbols at 1 µs resolution, applies the carrier (33 % duty) and transmits, waiting out the protocol's frame period between repeated frames. NEC uses its short repeat frame while a button is held; RC5's toggle bit flips on each new press.

### `input`

A 5 ms scan task walks the 8 mux channels once per tick (all muxes share select lines, so one 3 µs settle covers every mux), reads the encoder push switch, and polls the PCNT quadrature count. Samples go through an integrating debouncer (4 samples = 20 ms); held buttons repeat after 400 ms, then every 110 ms. Each encoder detent (4 counts by default) produces a press and release of the button mapped to `encoder.cw` / `encoder.ccw`. Events go to a FreeRTOS queue; if the queue is full the event is dropped rather than replayed late.

### `storage`

Mounts LittleFS (`/flash`, partition `storage`, formatted on first boot) and, if a card answers, FAT on SD (`/sdcard`). Reads `remote.bin` from the SD card when the file exists there, otherwise from flash. Writes go to the SD card when one is mounted, otherwise to flash, via a temp file and rename.

### `upload`

A UART0 task shares the console port with log output. Every protocol line starts with `IRIS ` so the host can pick replies out of the logs.

```
host → IRIS PING
dev  → IRIS PONG <protocol_version> <config_format_version>
host → IRIS PUT <byte_length> <crc32_hex>
dev  → IRIS READY                    host then sends the raw bytes
dev  → IRIS OK | IRIS ERROR <reason>
```

The device checks the CRC-32 (IEEE), fully loads the file as a config, writes it, replies `OK` and restarts. Maximum file size is 128 KB. The configurator's **Send to remote** button implements the host side with Web Serial.

### `display` / `ui`

`esp_lvgl_port` runs LVGL in its own task; `ui_*` functions take the display lock themselves. The state screen shows the state name in a header (plus `▶ <activity>` in gold when viewing something other than the active state), a gold "emitter" dot while IR is sending, and the screen buttons as a scrolling list with the selection highlighted in primary violet. Unassigned screen buttons are drawn at half opacity. The message screen (boot, no config, invalid config, no hardware table) shows the three-colour monospace wordmark and tagline.

### `main`

Startup order: NVS → SPI bus → display → storage → IR → upload listener → load config → runtime + session restore → input. If there is no usable config or no hardware table, the device shows an explanatory message and waits for an upload. The main task then loops: receive an input event, hand it to the runtime, re-render if the view changed. Runtime hooks send IR (lighting the emitter dot), delay (re-rendering first so a mid-sequence navigation is visible), and save the session.

## Deferred

- Raw IR timings (needs a data-block format for pulse lists)
- REST and Matter device functions (Wi-Fi stack not started)
- Screen button icons
- Deep sleep / wake on button press, battery monitoring
- Serving the configurator from the device itself
- Reading configs larger than RAM (the reader abstraction allows lazy loading; everything is loaded eagerly today)
