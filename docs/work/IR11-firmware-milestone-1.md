# IR11: Firmware Milestone 1 — Working Remote

**Goal:** Turn the firmware skeleton into a working remote: read the configurator's `remote.bin`, drive an LCD menu, read programmable buttons through muxes, send IR, manage device power, and accept new configs over USB. Physical buttons are decoupled from logical buttons so one firmware build serves differently wired remotes.

Older specs in `docs/` that conflict with this one are superseded by it.

---

## Decisions

| Topic | Decision |
|---|---|
| Brains / display | Classic ESP32, ILI9341 240×320 SPI, LVGL 9 via `esp_lvgl_port` |
| Button hardware | Up to three 74HC151 8-channel muxes on fixed pins: shared select lines S0–S2, one output pin per mux |
| Menu control | Optional rotary encoder (A/B/push) and/or buttons mapped to `MENU_*` codes |
| Physical → logical mapping | Lives in the layout's `[hardware]` table; the configurator writes it into `remote.bin` (section `0x06`). Pins are fixed in firmware (Kconfig defaults) |
| Input address | `mux_index << 3 \| channel` (e.g. mux 1 pin 7 = `0x0F`); encoder push/cw/ccw = `0x18`/`0x19`/`0x1A` |
| Menu buttons | New codes `0x80`–`0x84`, never assignable; `0x00`–`0x7F` remain assignable |
| Storage | `remote.bin` on the SD card if present, otherwise LittleFS on internal flash |
| Config delivery | Line-based serial protocol on the console UART; the configurator's **Send to remote** uses Web Serial |
| Sequence delay | Moved from configurator metadata into the sequence record so the firmware can honour it |
| Format version | Bumped to `0x06` (breaking; no migration, the software is unpublished) |

## Behaviour choices worth revisiting

- **Root has no button fallback.** Following IR1, only Ephemeral states with `buttonFallback` fall back to the active state. On Root, programmable buttons do nothing unless Root assigns them, even while an activity is active.
- **Unassigned `POWER` powers everything off.** It runs the same power-off-all as the `POWER_OFF_ACTIVE` system function. An explicit assignment overrides it.
- **Power-off-all ends the activity.** It runs `on_deactivate`, powers off every managed device not believed off (unknown counts as on, per IR9), clears the active state, and returns to Root if the activity was on screen.
- **Session persistence.** The active state and assumed device power survive reboots (NVS) so toggle devices are not flipped the wrong way after a reset. A new upload clears the session.
- **Repeat.** Only `VOL±`, `DPAD_*`, `PAGE±` and menu up/down auto-repeat, and only for single-action assignments.
- **Default layout screen size.** `default.toml` still declares a 320×480 screen while the firmware targets a 240×320 ILI9341. The UI lays itself out from the panel resolution, so this only affects the configurator preview.

## Delivered

See [firmware.md](../firmware.md) for the design, [config-data-model.md](../config-data-model.md) for the v6 format and [configurator.md](../configurator.md) for the layout `[hardware]` table and Send to remote.

Verification: host unit tests (`source/firmware/test/host`, ASan + UBSan) over a fixture written by the configurator's own serializer; configurator Vitest suite including a fake-firmware test of the upload handshake; `idf.py build` clean. **Not yet run on physical hardware.**

## Follow-ups

- Bring-up on real hardware: panel orientation/colour order, encoder direction, IR timing check with a receiver
- Raw IR timings (data-block format)
- Sleep / wake on button press, battery monitoring
- Screen button icons
