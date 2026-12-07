# vhlibrle7b — Embedded 7-bit RLE Compression Library

[![Revision](https://img.shields.io/badge/revision-0.2.0-blue.svg)](https://github.com/vigatron/vhlibrle7b)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](https://github.com/vigatron/vhlibrle7b/blob/main/LICENSE)
[![Language](https://img.shields.io/badge/C%2B%2B-17%2B-orange.svg)](https://isocpp.org/)

**vhlibrle7b** is a lightweight, header-only C++ library implementing a 7-bit
Run-Length Encoding (RLE) algorithm tailored for resource-constrained embedded
systems and microcontrollers (e.g., ARM Cortex-M, ESP32, STM32).

It features integrated IEEE 802.3 CRC32 checksums, strict memory bounds checking,
and forced 32-bit memory alignment validation (`checkalign`) to prevent hardware
fault exceptions on alignment-sensitive architectures. Version 0.2.0 adds a third
operation mode — **D-Mode (Dual Stream)** — and a complete S-Mode packer.

---

## Library Metadata

* **Repository:** [https://github.com/vigatron/vhlibrle7b](https://github.com/vigatron/vhlibrle7b)
* **Revision:** `0.2.0`
* **Main Header:** `src/vhlibrle7b.hpp`
* **Author:** Viktor Glebov (`V01G04A81`)
* **Copyright:** © 2026 Viktor Glebov
* **License:** [MIT](https://opensource.org/licenses/MIT)

### Repository layout

| Path | Purpose |
|------|---------|
| `src/` | Library headers (header-only) |
| `docs/` | Extra documentation (`api.md`, `tests.md`, usage examples, header templates) |
| `tests/` | Test sources and test data |

---

## Key Features

* **Header-Only Core:** Core algorithms are header-only and require 6 additional headers (`vhlibrle7binc.hpp`, `vhlibrle7berrs.hpp`, `vhlibrle7bmem.hpp`, `vhlibrle7bmreg.hpp`, `vhlibrle7bstrm.hpp`, `vhlibrle7bcrc.hpp`) for full functionality.
* **Three Operation Modes:** Block Mode (B-Mode), Stream Mode (S-Mode), and Dual Stream Mode (D-Mode), all with pack and unpack.
* **Dual-Mode 7-Bit Encoding:** Dynamically splits data streams into **RLE** (run-length) and **Literal (STD)** spans with minimal control overhead.
* **Integrity Protection:** Computes CRC32 checksums for both uncompressed source data and compressed payload, using the standard polynomial `0xEDB88320`.
* **Hardware Safe:** Built-in address alignment checks (`checkalign`) prevent unaligned memory access crashes on RISC/ARM platforms in B-Mode.
* **Configurable Parameters:** Custom thresholds for minimum sequence run-length (`minRLE`) and maximum span length (`maxRLE`).
* **Endianness Support:** Native little-endian byte ordering.
* **Self-Contained Headers:** Every public header compiles standalone.

---

## What's new in 0.2.0

* **S-Mode pack is implemented.** `pack_SMode()` is a real two-pass encoder: it measures the source and computes checksums, then writes the header and payload.
* **D-Mode (Dual Stream) added.** Control and data streams are separated; control chunks and literal payload no longer share a buffer.
* **Header extended.** The last four bytes are now `res1`, `res2`, `res3`, `ctype` instead of a single `reserved` field. Standard B/S-Mode streams stay byte-compatible (see [Compatibility](#compatibility)).
* **Strict header validation.** `isValidHeader()` checks the magic, reserved bytes, content type, and non-zero sizes; B/S and D-Mode headers are mutually rejected.

---

## Operation Modes

The library provides three API architectures to fit different embedded constraints:

* **BMode (Block Mode):** Memory block operation, available since the initial version. Best for in-RAM compression/decompression where both source and destination buffers are fully allocated and 32-bit aligned.
* **SMode (Stream Mode):** Byte-per-byte I/O through callbacks. Minimizes RAM footprint and is ideal for streaming data directly to/from peripherals (SPI Flash, SD Card, UART) without buffering the entire payload. `pack_SMode()` and `unpack_SMode()` both work. The source callback must support random access by position (the packer makes two passes); a one-shot sequential stream must be buffered by the caller.
* **DMode (Dual Stream Mode):** Splits the payload into a control byte stream and a raw data stream. Useful when control bytes and literal data must live in different memories or be transferred over different channels. Implemented as **variant A** (see [`docs/api.md`](docs/api.md)).

### Mode status

| Mode | Pack | Unpack | Notes |
|------|------|--------|-------|
| **B-Mode** | ✅ | ✅ | 32-bit aligned buffers; CRC32 verified |
| **S-Mode** | ✅ | ✅ | Callback I/O; two-pass pack |
| **D-Mode** | ✅ | ✅ | Variant A; control stream carries the header |

### Notes

* Empty input is not supported by any mode.
* `unpack_SMode()` currently ignores extra trailing bytes after a valid block.
* `ctype = 2` (data stream header) is reserved and never written.
* The D-Mode data stream has no header; its integrity is verified through `crc32src` after reconstruction.

---

## API Reference

| Method | Description |
|--------|-------------|
| `VHRLE7b::pack()` | Pack data array using Block Mode (pointer API) |
| `VHRLE7b::pack_BMode()` | Pack data using Block Mode and `VHRLE7bMemRegions` |
| `VHRLE7b::pack_SMode()` | Pack data using Stream Mode callbacks |
| `VHRLE7b::pack_DMode()` | Pack data into control and data streams |
| `VHRLE7b::unpack()` | Unpack data using Block Mode (pointer API) |
| `VHRLE7b::unpack_BMode()` | Unpack data using Block Mode and `VHRLE7bMemRegions` |
| `VHRLE7b::unpack_SMode()` | Unpack data using Stream Mode callbacks |
| `VHRLE7b::unpack_DMode()` | Unpack data from two D-Mode streams |
| `VHRLE7b::checkRLE()` | Validate a compressed B-Mode block |
| `VHRLE7b::checkRLE_BMode()` | Validate a compressed block in a memory region |
| `VHRLE7b::checkRLE_SMode()` | Validate a compressed block in a stream |
| `VHRLE7b::ptrhdr()` | Get a pointer to the header structure |
| `VHRLE7b::isValidHeader()` | Validate a header and its expected content type |
| `VHRLE7b::isValidHeader_v011()` | Validate a v0.1.1+ header and report its `ctype` |

Full signatures, enums, and error codes are documented in
[`docs/api.md`](docs/api.md).

---

## Basic Usage Examples

Three complete examples — Block Mode (B-Mode), Stream Mode (S-Mode), and
Dual Stream Mode (D-Mode) — are provided in
[`docs/BasicUsageExamples.md`](docs/BasicUsageExamples.md).

---

## Data Format Specification

Every B/S-Mode compressed stream begins with a fixed **32-byte header**
(`sthdr`), followed by a sequence of control bytes and payload data. D-Mode puts
the same header (with `ctype = 1`) at the start of the control stream only.

### Header Layout (`sthdr`)

| Offset | Field | Type | Description |
| :--- | :--- | :--- | :--- |
| `0x00` | `pfx[8]` | `uint8_t[8]` | Magic signature (`"VHRLE7b "`) |
| `0x08` | `spans` | `uint32_t` | Total number of spans in the stream |
| `0x0C` | `crc32src` | `uint32_t` | IEEE 802.3 CRC32 of the original uncompressed data |
| `0x10` | `srcsize` | `uint32_t` | Original uncompressed data size in bytes |
| `0x14` | `crc32rle` | `uint32_t` | IEEE 802.3 CRC32 of the compressed payload |
| `0x18` | `rlesize` | `uint32_t` | Compressed payload size in bytes (excluding the header) |
| `0x1C` | `res1` | `uint8_t` | Reserved; must be `0` |
| `0x1D` | `res2` | `uint8_t` | Reserved; must be `0` |
| `0x1E` | `res3` | `uint8_t` | Reserved; must be `0` |
| `0x1F` | `ctype` | `uint8_t` | Content type (`0` = std, `1` = control stream, `2` = data stream) |

For D-Mode, `crc32rle` and `rlesize` describe the **control payload only**
(bytes after the header). The data stream has no header.

### Control Byte Encoding

Each data span begins with a 1-byte control header (`ctrl`):

* **MSB (Bit 7 = `0x80`):** Mode indicator
  * `1` = **RLE Span:** Repeated byte sequence. Followed by 1 byte representing the repeated character value.
  * `0` = **Literal (STD) Span:** Uncompressed byte sequence. Followed by $N$ raw payload bytes.
* **Bits 0–6 (`0x7F`):** Span length $N$ ($1 \le N \le 127$).

In D-Mode, STD payload bytes are stored in the data stream instead of the
control stream.

### Content types (`ctype`)

| Value | Meaning | Status |
| :--- | :--- | :--- |
| `0` | Standard B-Mode / S-Mode stream | Used |
| `1` | D-Mode control byte stream | Used |
| `2` | D-Mode data byte stream | Reserved, not written |

### Compatibility

* Magic signature `"VHRLE7b "` is **unchanged since 0.1.0** and must not be
  changed: it is the on-wire format identifier.
* In 0.1.0 the last four bytes were a single `uint32_t reserved` field. In 0.2.0
  they are `res1`, `res2`, `res3`, `ctype`. An old header with `reserved = 0` is
  byte-identical to `res1 = res2 = res3 = 0` and `ctype = 0`, so B/S-Mode
  streams remain backward compatible.
* D-Mode headers are unambiguously identified by `ctype = 1`.

See [`docs/api.md`](docs/api.md) for the full validation rules.

---

## Integration & Requirements

### Requirements

* C++17 or higher.
* B-Mode: source and destination buffers must be 32-bit aligned.
* S-Mode: no alignment requirement (byte-per-byte callbacks).
* D-Mode: byte-oriented buffers; the current implementation does not enforce
  alignment.

### Configuration Limits

* **minRLE**: Must be in range `[4, 127]` bytes (minimum repeated sequence length).
* **maxRLE**: Must be in range `[4, 127]` bytes (maximum span length per byte).
* **minRLE ≤ maxRLE**: Minimum must not exceed maximum.
* Empty input is not supported.

### Build and embed

The library is header-only. Either copy `src/` into your project or use the
provided CMake interface target:

```cmake
add_subdirectory(vhlibrle7b)
target_link_libraries(your_target PRIVATE vhlib_rle7b)
```

```cpp
#include "vhlibrle7b.hpp"
```

The CMake project defines an interface target `vhlib_rle7b`.

### Debug Mode

To enable verbose `printf` debugging during encoding/decoding, define
`DEBUG_VHRLE7B` prior to including the header:

```cpp
#define DEBUG_VHRLE7B
#include "vhlibrle7b.hpp"
```

### License

This project is licensed under the MIT License — see [`LICENSE`](LICENSE) or the
source headers for details.

---

Copyright (c) 2026 Viktor Glebov / V01G04A81
