# Config Data Model

`remote.bin` is the contract between the configurator (writer) and the firmware (reader). This document describes the binary format, the button code registry and the IR code conventions.

## Status

| Item | State |
|---|---|
| Binary writer / reader — TypeScript (`import-export-service.ts`) | Built (v6) |
| Binary reader — C (`components/config`) | Built (v6) |
| Hardware section | Built |
| Button codes — TypeScript and C | Built (manually synced) |
| Cross-check: C reader tested against a configurator-written fixture | Built |
| Icon section | Deferred |

---

## Binary Format (`remote.bin`, version 6)

All integers are little-endian. Strings are null-terminated UTF-8, stored inline in the record that owns them. IDs are `uint16`; `0xFFFF` means "none". Readers must skip sections with unknown type tags.

### Header (7 bytes)

```
magic           4 bytes   "IRIS" (0x49 0x52 0x49 0x53)
version         1 byte    0x06
root_state_id   2 bytes
```

Readers reject any other version.

### Manifest

```
section_count   2 bytes
Per entry (11 bytes):
  type_tag      1 byte
  count         2 bytes   record count (indexed sections) or byte length (un-indexed sections)
  index_offset  4 bytes   absolute offset of the resource index; 0 for un-indexed sections
  data_offset   4 bytes   absolute offset of the data; 0 for indexed sections
```

| type_tag | Section | Indexed | Notes |
|---|---|---|---|
| `0x01` | States | Yes | |
| `0x02` | Sequences | Yes | |
| `0x03` | Devices | Yes | |
| `0x04` | Functions | Yes | Device type decides how the function data is read |
| `0x05` | Data blocks | Yes | Reserved; no writer yet |
| `0x06` | Hardware | No | Optional; written from the layout's `[hardware]` table |
| `0xFF` | Configurator metadata | No | Deflate-raw JSON; the firmware skips it |

### Resource index entry (8 bytes)

```
id            2 bytes
data_offset   4 bytes   absolute offset of the record
data_length   2 bytes   record length
```

Entries are written in ascending ID order.

### Action (6 bytes)

Every button assignment and sequence step is an action:

```
device_id     2 bytes   0xFFFF = system function
function_id   2 bytes
data          2 bytes   system-function argument, or 0xFFFF if unused
```

| System function (`device_id = 0xFFFF`) | `function_id` | `data` |
|---|---|---|
| Navigate | `0x0001` | target state ID |
| Pause | `0x0002` | milliseconds |
| Power off active | `0x0003` | unused |

### Device record

```
id                      2 bytes
device_type             1 byte    0x01 IR | 0x02 REST | 0x03 Matter
power_mode              1 byte    0x00 none | 0x01 toggle | 0x02 discrete
power_on_function_id    2 bytes   toggle devices use this for both directions
power_off_function_id   2 bytes
name                    string
```

### Function record

```
id            2 bytes
device_id     2 bytes
name          string
data          depends on the owning device's type:
  IR:    protocol 1 byte, code 8 bytes (uint64)
  REST:  method 1 byte (0x01 GET, 0x02 POST, 0x03 PUT, 0x04 DELETE), url string, body string
```

| IR protocol byte | Protocol |
|---|---|
| `0x01` | NEC |
| `0x02` | Sony SIRC |
| `0x03` | RC5 |
| `0x04` | Samsung |
| `0x05` | Raw (not yet transmittable) |

### Sequence record

```
id              2 bytes
delay_ms        2 bytes   wait between consecutive actions
action_count    1 byte
actions         action_count × 6 bytes
```

### State record

```
id                          2 bytes
state_type                  1 byte    0x00 root | 0x01 persistent | 0x02 ephemeral
button_fallback             1 byte    0x00 | 0x01 (meaningful on ephemeral states)
on_activate_sequence_id     2 bytes
on_deactivate_sequence_id   2 bytes
name                        string
active_device_count         2 bytes
active_devices              active_device_count × 2 bytes (device IDs)
physical_button_count       1 byte
Per physical button:
  button_code               1 byte
  assignment_type           1 byte    0x01 sequence | 0x02 action
  sequence_id               2 bytes   (sequence)   — or —   action 6 bytes (action)
screen_button_count         2 bytes
Per screen button (display order):
  label                     string
  icon_id                   2 bytes   0xFFFF = none
  assignment_type           1 byte    0x00 unassigned | 0x01 sequence | 0x02 action
  sequence_id 2 bytes | action 6 bytes | nothing (unassigned)
```

### Data block record

```
id      2 bytes
data    data_length − 2 bytes
```

### Hardware section (`0x06`)

Describes how physical inputs map to logical buttons for this hardware variant. The pins themselves are fixed by the firmware; this section says only what is wired where.

```
format_version   1 byte    0x01
mux_count        1 byte    0–3 (74HC151, 8 channels each)
flags            1 byte    bit 0: mux inputs are active-high (default active-low)
mapping_count    1 byte
Per mapping (2 bytes):
  input_address  1 byte
  button_code    1 byte
```

| Input address | Input |
|---|---|
| `0x00`–`0x17` | Mux input: `mux_index << 3 \| channel` (e.g. mux 1 channel 7 = `0x0F`) |
| `0x18` | Encoder push switch |
| `0x19` | Encoder clockwise detent |
| `0x1A` | Encoder counter-clockwise detent |

In a layout file the same mapping is written with input specs:

```toml
[hardware]
muxCount   = 3
activeHigh = false

[[hardware.inputs]]
input  = "mux1.7"          # or "encoder.push" / "encoder.cw" / "encoder.ccw"
button = "VOL_UP"
```

The configurator rejects `muxCount` above 3, channels above 7, inputs on muxes beyond `muxCount`, unknown button codes and duplicate inputs.

### Configurator metadata (`0xFF`)

Deflate-raw compressed JSON: ID counters, device metadata (manufacturer, catalog source), function metadata (catalog source) and sequence names. The format is owned by the configurator; the firmware never parses it.

---

## Button Codes

Defined in `source/configurator/src/model/button-codes.ts` (with bytes in `serialization.ts`) and `source/firmware/components/types/include/button_codes.h`. The two are kept in sync manually.

| Byte | Code | Byte | Code |
|---|---|---|---|
| `0x00` | `POWER` | `0x0B` | `VOL_UP` |
| `0x01` | `SOURCE` | `0x0C` | `VOL_DOWN` |
| `0x02` | `DPAD_UP` | `0x0D` | `PAGE_UP` |
| `0x03` | `DPAD_DOWN` | `0x0E` | `PAGE_DOWN` |
| `0x04` | `DPAD_LEFT` | `0x0F`–`0x14` | `PROG_1`–`PROG_6` |
| `0x05` | `DPAD_RIGHT` | `0x80` | `MENU_UP` |
| `0x06` | `DPAD_CENTER` | `0x81` | `MENU_DOWN` |
| `0x07` | `BACK` | `0x82` | `MENU_SELECT` |
| `0x08` | `HOME` | `0x83` | `MENU_BACK` |
| `0x09` | `PLAY_PAUSE` | `0x84` | `MENU_HOME` |
| `0x0A` | `MUTE` | | |

`0x00`–`0x7F` are assignable. `0x80`–`0xFF` are menu buttons: the firmware handles them itself to drive the on-device UI, they appear only in the hardware section, and they never carry an assignment.

---

## IR Code Conventions

The 64-bit `code` in an IR function is interpreted per protocol, MSB-first, matching the device catalog (e.g. Samsung power `0xE0E040BF`):

| Protocol | `code` | Carrier | Hold behaviour |
|---|---|---|---|
| NEC | 32-bit value | 38 kHz | NEC repeat frame |
| Samsung | 32-bit value | 38 kHz | Full frame resent |
| Sony | 12/15/20-bit value. Bits 56–63 give the bit count when set to 12, 15 or 20; otherwise the count is inferred from the value's size | 40 kHz | Every press sends 3 frames |
| RC5 | `(address << 6) \| command`, command 0–63; set bit 12 for extended commands 64–127 | 36 kHz | Toggle bit held; flips on each new press |
| Raw | — | — | Not yet supported |

---

## Deferred

- Icon section format
- Raw IR pulse data (likely stored in the data blocks section)
- Button code enum consolidation (C and TypeScript are synced by hand)
