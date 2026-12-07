# API Reference

Complete public API of the `VHRLE7b` class in `src/vhlibrle7b.hpp`.

Return values use `verr` (`uint32_t`) and the success constant `vok` (`0`).
Error codes are defined in `VHRLE7BERR::Status` — see
[Error codes](#error-codes).

```cpp
#include "vhlibrle7b.hpp"
```

---

## Types and constants

### `VHRLE7b::sthdr` (32 bytes, packed)

| Offset | Field | Type | Description |
| :--- | :--- | :--- | :--- |
| `0x00` | `pfx[8]` | `uint8_t[8]` | Magic signature `"VHRLE7b "` (unchanged since 0.1.0) |
| `0x08` | `spans` | `uint32_t` | Number of chunks (spans) |
| `0x0C` | `crc32src` | `uint32_t` | CRC32 of the original data |
| `0x10` | `srcsize` | `uint32_t` | Size of the original data in bytes |
| `0x14` | `crc32rle` | `uint32_t` | CRC32 of the compressed payload |
| `0x18` | `rlesize` | `uint32_t` | Size of the compressed payload in bytes |
| `0x1C` | `res1` | `uint8_t` | Reserved, must be `0` |
| `0x1D` | `res2` | `uint8_t` | Reserved, must be `0` |
| `0x1E` | `res3` | `uint8_t` | Reserved, must be `0` |
| `0x1F` | `ctype` | `uint8_t` | Content type |

### `VHRLE7b::ContentType`

| Name | Value | Meaning |
| :--- | :--- | :--- |
| `contentTypeStd` | `0` | Standard B-Mode / S-Mode stream |
| `contentTypeControl` | `1` | D-Mode control byte stream |
| `contentTypeData` | `2` | D-Mode data byte stream (reserved, not written) |

### `VHRLE7b::ChunkType`

| Name | Value | Meaning |
| :--- | :--- | :--- |
| `chunkSTD` | `0` | Literal span |
| `chunkRLE` | `1` | Run-length span |

### Callback typedefs (`vhlibrle7binc.hpp`)

```cpp
typedef bool (*CallbackFunc_VHLIBRLE7B_IDATA)(uint8_t *pbv, size_t rpos);
typedef bool (*CallbackFunc_VHLIBRLE7B_ODATA)(uint8_t bv, size_t wpos, void *phdr);
```

* `IDATA` reads one byte at absolute position `rpos`; returns `false` past the end.
* `ODATA` writes one byte at absolute position `wpos`; `phdr` may be a
  `sthdr *` or `nullptr`.

### Helper classes

* `VHRLE7bMemRegion(uint8_t *pmem, size_t size)` — a byte buffer with a
  position, `ptr()`, `size()`, `setpos()`, `getpos()`, `bytesleft()`,
  `readByte()`, `writebyte()`, and `checkalign()`.
* `VHRLE7bMemRegions(const VHRLE7bMemRegion &in, const VHRLE7bMemRegion &out)` —
  a source/destination pair used by the B-Mode API.
* `VHRLE7bStreams(CallbackFunc_VHLIBRLE7B_IDATA rbyte, CallbackFunc_VHLIBRLE7B_ODATA wbyte)` —
  callback-backed I/O state used by the S-Mode API.

---

## Packing

### `pack()`

```cpp
verr pack(
    const uint8_t *srcptr,
    uint32_t srcsize,
    uint8_t *dstptr,
    uint32_t dstsize,
    uint8_t minRLE = 4,
    uint8_t maxRLE = 127);
```

B-Mode convenience wrapper around `pack_BMode()`. Both buffers must be 32-bit
aligned.

### `pack_BMode()`

```cpp
verr pack_BMode(
    VHRLE7bMemRegions &regions,
    uint8_t minRLE = 4,
    uint8_t maxRLE = 127);
```

Packs `regions.src()` into `regions.dst()`, prepending the 32-byte header.

### `pack_SMode()`

```cpp
verr pack_SMode(
    CallbackFunc_VHLIBRLE7B_IDATA rbyte,
    CallbackFunc_VHLIBRLE7B_ODATA wbyte,
    uint8_t minRLE = 4,
    uint8_t maxRLE = 127);
```

Two-pass stream encoder:

1. measure the source, count spans, compute `crc32src` and `crc32rle`;
2. write the 32-byte header and the compressed payload.

`rbyte` must support random access by position and return `false` at the end of
the source. The source must be stable between passes.

### `pack_DMode()`

```cpp
verr pack_DMode(
    const uint8_t *srcptr,
    uint32_t srcsize,
    uint8_t *ctrlstreambuf,
    uint32_t ctrlstreamsize,
    uint8_t *datastreambuf,
    uint32_t datastreamsize,
    uint8_t minRLE = 4,
    uint8_t maxRLE = 127,
    uint32_t *ctrl_used = nullptr,
    uint32_t *data_used = nullptr);
```

Packs into two streams (variant A):

* control stream: 32-byte header (`ctype = 1`) + control bytes + RLE symbols;
* data stream: literals from STD chunks only, no header.

`ctrl_used` receives the used control size **including** the header.
`data_used` receives the used data size. An all-RLE input may produce
`data_used == 0`; `datastreambuf` may then be `nullptr`.

---

## Unpacking

### `unpack()`

```cpp
verr unpack(
    uint8_t *pRLEbin,
    uint32_t rlesize,
    uint8_t *pBINout,
    uint32_t dstsize);
```

B-Mode convenience wrapper around `unpack_BMode()`. Verifies the RLE CRC and the
output CRC.

### `unpack_BMode()`

```cpp
verr unpack_BMode(
    VHRLE7bMemRegions &mem,
    bool checkrle = true,
    bool checkdst = true);
```

Decompresses `mem.src()` into `mem.dst()`.

* `checkrle` — verify the compressed payload CRC before decompression;
* `checkdst` — verify the reconstructed output CRC after decompression.

### `unpack_SMode()`

```cpp
verr unpack_SMode(
    VHRLE7bStreams &streams,
    bool checkrle = true,
    bool checkdst = true);
```

Reads the header from the stream, optionally verifies `crc32rle`, decompresses
the spans, and optionally verifies `crc32src`.

Current limitation: extra trailing bytes after a valid block are ignored.

### `unpack_DMode()`

```cpp
verr unpack_DMode(
    const uint8_t *ctrlstream,
    uint32_t ctrlstreamsize,
    const uint8_t *datastream,
    uint32_t datastreamsize,
    uint8_t *dstptr,
    uint32_t destsize,
    bool checkrle = true,
    bool checkdst = true);
```

Reads the header from the control stream (`ctype` must be `1`), verifies the
control payload CRC, reconstructs the output from both streams, verifies that
both streams and all spans were fully consumed, and optionally verifies
`crc32src`.

* `datastream` may be `nullptr` when `datastreamsize == 0`.
* Extra bytes in either stream are rejected.

---

## Validation

### `checkRLE()`

```cpp
verr checkRLE(uint8_t *ptrrle, const uint32_t rleblksize);
```

Validates a complete B-Mode block (header + payload): alignment, header, size,
and payload CRC.

### `checkRLE_BMode()`

```cpp
verr checkRLE_BMode(VHRLE7bMemRegion &mem);
```

Same as `checkRLE()`, operating on a `VHRLE7bMemRegion`.

### `checkRLE_SMode()`

```cpp
verr checkRLE_SMode(VHRLE7bStreams &streams, sthdr *phdr);
```

Verifies the compressed payload CRC of a stream whose header has already been
read into `phdr`. Returns `errRLESourceInvalid` / `errInvalidRLESource` on
failure.

### `ptrhdr()`

```cpp
const sthdr *ptrhdr(const uint8_t *pbin);
```

Returns the header pointer for a compressed block (no validation is performed).

### `isValidHeader()`

```cpp
verr isValidHeader(const sthdr *phdr, uint8_t expectedCType = 0xFF) const;
```

Validates the magic, reserved bytes, `ctype` range (`0..2`), non-zero `spans`
and `srcsize`, and the expected content type. Pass `0xFF` to accept any valid
`ctype`.

### `isValidHeader_v011()`

```cpp
verr isValidHeader_v011(const sthdr *phdr, uint8_t &currentCType) const;
```

Validates a v0.1.1+ header and writes the actual content type to `currentCType`.

> The magic signature `"VHRLE7b "` is **unchanged since 0.1.0** and is part of
> the on-wire format. Do not change it.

---

## Error codes

Defined in `VHRLE7BERR::Status` (`src/vhlibrle7berrs.hpp`). `vok == 0`.

| Code | Meaning |
| :--- | :--- |
| `errSrcOutOfRange` | B-Mode source read past the end |
| `errDstOutOfRange` | B-Mode destination write past the end |
| `errOutOfRange` | Generic out-of-range position |
| `errSrcMemorySize` | Source is empty, too small, or not provided |
| `errSrcInvalid` | Invalid source data or header |
| `errSrcVersion` | Unsupported source version |
| `errRLEInvalidHeader` | Invalid RLE header |
| `errRLESourceInvalid` | Invalid RLE source / stream |
| `errDestMemorySize` | Destination buffer too small or missing |
| `errSettings` | Invalid `minRLE` / `maxRLE` |
| `errAlign` | Source or destination not 32-bit aligned |
| `errWrite` | Write failure |
| `errInternal` | Internal consistency failure |
| `errCRC` | Generic CRC mismatch |
| `errRLECRC` | Compressed payload CRC mismatch |
| `errDSTCRC` | Reconstructed output CRC mismatch |
| `errNotImplemented` | Feature not implemented |
| `errInvalidCallback` | Missing or invalid callback |
| `errInvalidRLESource` | Compressed payload CRC mismatch |
| `errWriteError` | Stream write error during unpack |
| `errUnpackProcessFailed` | Generic unpack failure |
| `errBlockModeParams` | Invalid B-Mode region parameters |
| `errIOSource` | I/O source failure |
| `errIODestination` | I/O destination failure |
| `errCheckFailed` | Integrity check failed |
| `errDModeInvalidFormat` | Invalid D-Mode data format |
| `errDualStreamMisMatch` | Control/data stream mismatch |
| `errCTypeUnsupported` | `ctype` differs from the expected one |
| `errInvalidCTypeField` | `ctype` outside `0..2` |
| `errPackDModeFailed` | `pack_DMode` failure |
| `errUnpackDModeFailed` | `unpack_DMode` failure |
| `errControlStreamEmpty` | Control stream empty when data was expected |
| `errDataStreamEmpty` | Data stream empty when STD chunks were expected |
| `errHeaderV011Invalid` | Invalid v0.1.1 header |
| `errReservedFieldsCheck` | `res1..res3` are not zero |
| `errStreamSyncLost` | Control and data streams desynchronized |
| `errChunkSplittingFailed` | Failed to split data into streams |

---

See also:

* [`BasicUsageExamples.md`](BasicUsageExamples.md) — complete B/S/D examples
