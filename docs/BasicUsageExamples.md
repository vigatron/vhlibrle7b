# Basic Usage Examples

Complete, compilable examples for all three operation modes. All examples
include `vhlibrle7b.hpp` and use the public `VHRLE7b` API.

## Block Mode (BMode) — In-RAM Compression

```cpp
#include "vhlibrle7b.hpp"

int main() {
    // B-Mode requires 32-bit aligned source and destination buffers.
    alignas(4) uint8_t input[] = {0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42};
    alignas(4) uint8_t output[128];
    alignas(4) uint8_t decompressed[128];
    VHRLE7b rle;

    // 1. Pack data into the output buffer.
    verr err = rle.pack(input, sizeof(input), output, sizeof(output), 4, 127);
    if (err != vok) {
        // Handle error
    }

    // Get the actual compressed payload size from the generated header.
    const VHRLE7b::sthdr *hdr = rle.ptrhdr(output);
    uint32_t total_rle_size = sizeof(VHRLE7b::sthdr) + hdr->rlesize;

    // 2. Unpack data:
    // Arguments: (compressed_input, compressed_size, destination_buffer, destination_capacity)
    verr unerr = rle.unpack(output, total_rle_size, decompressed, sizeof(decompressed));
    if (unerr != vok) {
        // Handle error
    }

    return 0;
}
```

The B-Mode stream is a 32-byte `sthdr` header followed by control chunks and
payload. See [`api.md`](api.md) for the header fields.

## Stream Mode (SMode) — Low Memory Usage

```cpp
#include "vhlibrle7b.hpp"

#include <cstdint>
#include <vector>

static std::vector<uint8_t> g_src;                 // original data
static std::vector<uint8_t> g_packed;              // packed stream
static std::vector<uint8_t> g_out;                 // reconstructed data
static std::vector<uint8_t> *g_read = &g_src;      // current read buffer

bool ReadDataCallback(uint8_t *byte, size_t pos) {
    // Read a byte from a peripheral or buffer at position `pos`.
    if (pos >= g_read->size())
        return false;
    *byte = (*g_read)[pos];
    return true;
}

bool WriteDataCallback(uint8_t byte, size_t pos, void *phdr) {
    // Write a byte to a peripheral or buffer at position `pos`.
    (void)phdr;
    if (g_packed.size() <= pos)
        g_packed.resize(pos + 1, 0);
    g_packed[pos] = byte;
    return true;
}

bool WriteOutputCallback(uint8_t byte, size_t pos, void *phdr) {
    (void)phdr;
    if (g_out.size() <= pos)
        g_out.resize(pos + 1, 0);
    g_out[pos] = byte;
    return true;
}

int main() {
    VHRLE7b rle;

    g_src = {0x42, 0x42, 0x42, 0x42, 0x42, 0x01, 0x02, 0x03};

    // Pack: `rbyte` must support random access; the packer makes two passes.
    verr packerr = rle.pack_SMode(ReadDataCallback, WriteDataCallback, 4, 127);
    if (packerr != vok) {
        // Handle error
    }

    // Unpack (checkrle and checkdst are true by default).
    g_read = &g_packed;  // point the reader at the packed stream
    VHRLE7bStreams streams(ReadDataCallback, WriteOutputCallback);
    verr unerr = rle.unpack_SMode(streams);
    if (unerr != vok) {
        // Handle error
    }

    return g_out == g_src ? 0 : 1;
}
```

`ReadDataCallback` is reused for both passes; the caller must point `g_read` at
the original data before `pack_SMode()` and at the packed stream before
`unpack_SMode()`. See the test sources in `tests/` for the exact contract.

## Dual Stream Mode (DMode) — Variant A

```cpp
#include "vhlibrle7b.hpp"

#include <cstdint>
#include <vector>

int main() {
    std::vector<uint8_t> input = {0x42, 0x42, 0x42, 0x42, 0x42, 0x01, 0x02, 0x03};

    // Worst case: every chunk may take two control bytes.
    std::vector<uint8_t> ctrl(input.size() * 2 + sizeof(VHRLE7b::sthdr));
    std::vector<uint8_t> data(input.size() + 1);
    std::vector<uint8_t> restored(input.size());

    uint32_t ctrl_used = 0;
    uint32_t data_used = 0;

    VHRLE7b rle;
    verr err = rle.pack_DMode(input.data(), static_cast<uint32_t>(input.size()),
                              ctrl.data(), static_cast<uint32_t>(ctrl.size()),
                              data.data(), static_cast<uint32_t>(data.size()),
                              4, 127, &ctrl_used, &data_used);
    if (err != vok) {
        // Handle error
    }

    // Unpack: pass the exact used sizes returned by pack_DMode().
    err = rle.unpack_DMode(ctrl.data(), ctrl_used,
                           data_used ? data.data() : nullptr, data_used,
                           restored.data(), static_cast<uint32_t>(restored.size()));
    if (err != vok) {
        // Handle error
    }

    return restored == input ? 0 : 1;
}
```

An all-RLE input produces an empty data stream (`data_used == 0`); the data
pointer may then be `nullptr`. See [`api.md`](api.md) for the D-Mode API.
