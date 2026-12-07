/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Edge-case and negative tests for S-Mode
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_smode_edge.cpp
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#include <iostream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>

#include "../src/vhlibrle7b.hpp"

static std::vector<uint8_t> g_input;
static std::vector<uint8_t> g_packed;
static std::vector<uint8_t> g_unpackInput;
static std::vector<uint8_t> g_output;
static int g_failures = 0;

#define CHECK(cond, msg)                                                       \
    do                                                                         \
    {                                                                          \
        if (!(cond))                                                           \
        {                                                                      \
            std::cerr << "FAIL: " << msg << std::endl;                         \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

static bool readInput(uint8_t *byte, size_t pos)
{
    if (pos >= g_input.size())
        return false;
    *byte = g_input[pos];
    return true;
}

static bool writePacked(uint8_t byte, size_t pos, void *phdr)
{
    (void)phdr;
    if (g_packed.size() <= pos)
        g_packed.resize(pos + 1, 0);
    g_packed[pos] = byte;
    return true;
}

static bool readPacked(uint8_t *byte, size_t pos)
{
    if (pos >= g_unpackInput.size())
        return false;
    *byte = g_unpackInput[pos];
    return true;
}

static bool writeOutput(uint8_t byte, size_t pos, void *phdr)
{
    (void)phdr;
    if (g_output.size() <= pos)
        g_output.resize(pos + 1, 0);
    g_output[pos] = byte;
    return true;
}

/**
 * @brief Pack and unpack a pattern through the S-Mode API.
 * @param name Test name.
 * @param input Source data.
 * @return true on success.
 */
static bool roundTrip(const std::string &name,
                      const std::vector<uint8_t> &input,
                      uint8_t minRLE = 4,
                      uint8_t maxRLE = 127)
{
    g_input = input;
    g_packed.clear();

    VHRLE7b rle;
    verr err = rle.pack_SMode(readInput, writePacked, minRLE, maxRLE);
    CHECK(err == vok, name + ": pack failed");
    if (err != vok)
        return false;

    CHECK(g_packed.size() >= sizeof(VHRLE7b::sthdr),
          name + ": packed stream too small");
    if (g_packed.size() < sizeof(VHRLE7b::sthdr))
        return false;

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(g_packed.data());
    CHECK(std::memcmp(hdr->pfx, "VHRLE7b ", 8) == 0, name + ": bad magic");
    CHECK(hdr->ctype == VHRLE7b::contentTypeStd, name + ": bad ctype");
    CHECK(hdr->srcsize == input.size(), name + ": bad srcsize");
    CHECK(hdr->rlesize == g_packed.size() - sizeof(VHRLE7b::sthdr),
          name + ": bad rlesize");
    CHECK(hdr->spans != 0, name + ": zero spans");

    g_unpackInput = g_packed;
    g_output.clear();
    VHRLE7bStreams streams(readPacked, writeOutput);
    err = rle.unpack_SMode(streams);
    CHECK(err == vok, name + ": unpack failed");
    if (err == vok)
        CHECK(g_output == input, name + ": round-trip mismatch");

    return err == vok && g_output == input;
}

static bool negativeTests()
{
    VHRLE7b rle;

    // Null callbacks.
    CHECK(rle.pack_SMode(nullptr, writePacked) ==
              VHRLE7BERR::errInvalidCallback,
          "negative: null read callback not rejected");
    CHECK(rle.pack_SMode(readInput, nullptr) ==
              VHRLE7BERR::errInvalidCallback,
          "negative: null write callback not rejected");

    // Invalid settings.
    g_input = std::vector<uint8_t>(32, 0x42);
    CHECK(rle.pack_SMode(readInput, writePacked, 3, 127) ==
              VHRLE7BERR::errSettings,
          "negative: minRLE < 4 not rejected");

    // Empty input.
    g_input.clear();
    CHECK(rle.pack_SMode(readInput, writePacked) ==
              VHRLE7BERR::errSrcMemorySize,
          "negative: empty input not rejected");

    // Build a valid sample for corruption tests.
    g_input = std::vector<uint8_t>(512, 0x42);
    g_packed.clear();
    verr err = rle.pack_SMode(readInput, writePacked, 4, 127);
    CHECK(err == vok, "negative: baseline pack failed");
    if (err != vok)
        return false;

    // Truncated packed stream.
    {
        g_unpackInput = g_packed;
        g_unpackInput.pop_back();
        g_output.clear();
        VHRLE7bStreams streams(readPacked, writeOutput);
        CHECK(rle.unpack_SMode(streams) != vok,
              "negative: truncated stream not rejected");
    }

    // Corrupted compressed-payload CRC.
    {
        g_unpackInput = g_packed;
        g_unpackInput[20] ^= 0xFF; // crc32rle field
        g_output.clear();
        VHRLE7bStreams streams(readPacked, writeOutput);
        CHECK(rle.unpack_SMode(streams) != vok,
              "negative: corrupted payload CRC not rejected");
    }

    // Wrong content type.
    {
        g_unpackInput = g_packed;
        g_unpackInput[31] = VHRLE7b::contentTypeControl;
        g_output.clear();
        VHRLE7bStreams streams(readPacked, writeOutput);
        CHECK(rle.unpack_SMode(streams) != vok,
              "negative: wrong ctype not rejected");
    }

    return g_failures == 0;
}

int main()
{
    std::cout << "vhlibrle7b S-Mode Edge Tests (v0.2.0)" << std::endl;
    std::cout << "=====================================" << std::endl;

    roundTrip("single-byte", std::vector<uint8_t>{0x42});
    roundTrip("all-RLE", std::vector<uint8_t>(1000, 0x41));

    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>(i));
        roundTrip("no-repeat", data);
    }

    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>((i / 3) % 2 ? 'B' : 'C'));
        roundTrip("runs-of-3", data);
    }

    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>((i / 4) % 2 ? 'B' : 'C'));
        roundTrip("runs-of-4", data);
    }

    roundTrip("run-127", std::vector<uint8_t>(127, 0x5A));
    roundTrip("run-128", std::vector<uint8_t>(128, 0x5A));

    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>((i / 10) % 2 ? 'B' : 'C'));
        roundTrip("maxRLE-4", data, 4, 4);
    }
    roundTrip("minRLE=maxRLE", std::vector<uint8_t>(300, 0x33), 4, 4);

    {
        std::vector<uint8_t> data(1000, 0);
        data[100] = 0x42;
        data[101] = 0x42;
        data[102] = 0x42;
        data[103] = 0x42;
        roundTrip("binary-with-zero", data);
    }

    negativeTests();

    if (g_failures != 0)
    {
        std::cerr << "\n" << g_failures << " test(s) FAILED" << std::endl;
        return 1;
    }

    std::cout << "\nAll S-Mode edge tests PASSED" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_smode_edge.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
