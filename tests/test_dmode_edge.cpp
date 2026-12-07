/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Edge-case and negative tests for D-Mode (variant A)
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_dmode_edge.cpp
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

/**
 * @brief Build a test pattern with a repeating run followed by literals.
 * @param size Total pattern size.
 * @return Pattern bytes.
 */
static std::vector<uint8_t> makeMixedPattern(size_t size)
{
    std::vector<uint8_t> data;
    data.reserve(size);
    for (size_t i = 0; i < size; ++i)
    {
        if ((i / 10) % 2 == 0)
            data.push_back(0x42);
        else
            data.push_back(static_cast<uint8_t>(i * 7 + 3));
    }
    return data;
}

/**
 * @brief Pack and unpack a pattern, checking the round-trip.
 * @param name Test name.
 * @param input Source data.
 * @param minRLE Minimum RLE length.
 * @param maxRLE Maximum chunk length.
 * @param expectEmptyData True when the data stream must be empty.
 * @return true on success, false otherwise.
 */
static bool roundTrip(const std::string &name,
                      const std::vector<uint8_t> &input,
                      uint8_t minRLE = 4,
                      uint8_t maxRLE = 127,
                      bool expectEmptyData = false)
{
    const uint32_t ctrlCapacity = static_cast<uint32_t>(
        input.size() * 2 + sizeof(VHRLE7b::sthdr));
    const uint32_t dataCapacity = static_cast<uint32_t>(input.size() + 1);

    std::vector<uint8_t> ctrl(ctrlCapacity, 0xEE);
    std::vector<uint8_t> data(dataCapacity, 0xEE);
    uint32_t ctrlUsed = 0;
    uint32_t dataUsed = 0;

    VHRLE7b rle;
    verr err = rle.pack_DMode(
        input.data(), static_cast<uint32_t>(input.size()),
        ctrl.data(), ctrlCapacity,
        data.data(), dataCapacity,
        minRLE, maxRLE,
        &ctrlUsed, &dataUsed);

    CHECK(err == vok, name + ": pack failed");
    if (err != vok)
        return false;

    CHECK(ctrlUsed >= sizeof(VHRLE7b::sthdr), name + ": control size too small");
    CHECK(ctrlUsed <= ctrlCapacity, name + ": control size overflow");
    CHECK(dataUsed <= dataCapacity, name + ": data size overflow");

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(ctrl.data());
    CHECK(std::memcmp(hdr->pfx, "VHRLE7b ", 8) == 0, name + ": bad magic");
    CHECK(hdr->ctype == VHRLE7b::contentTypeControl, name + ": bad ctype");
    CHECK(hdr->srcsize == input.size(), name + ": bad srcsize");
    CHECK(hdr->rlesize == ctrlUsed - sizeof(VHRLE7b::sthdr),
          name + ": bad rlesize");
    CHECK(hdr->spans != 0, name + ": zero spans");
    CHECK(hdr->res1 == 0 && hdr->res2 == 0 && hdr->res3 == 0,
          name + ": reserved bytes are not zero");

    if (expectEmptyData)
        CHECK(dataUsed == 0, name + ": data stream must be empty");

    std::vector<uint8_t> output(input.size(), 0);
    err = rle.unpack_DMode(
        ctrl.data(), ctrlUsed,
        dataUsed != 0 ? data.data() : nullptr, dataUsed,
        output.data(), static_cast<uint32_t>(output.size()));

    CHECK(err == vok, name + ": unpack failed");
    if (err == vok)
        CHECK(output == input, name + ": round-trip mismatch");

    return err == vok && output == input;
}

/**
 * @brief Run negative tests against a valid packed sample.
 * @return true when all expected failures are observed.
 */
static bool negativeTests()
{
    const std::vector<uint8_t> input = makeMixedPattern(512);

    const uint32_t ctrlCapacity = static_cast<uint32_t>(
        input.size() * 2 + sizeof(VHRLE7b::sthdr));
    const uint32_t dataCapacity = static_cast<uint32_t>(input.size() + 1);

    std::vector<uint8_t> ctrl(ctrlCapacity, 0);
    std::vector<uint8_t> data(dataCapacity, 0);
    uint32_t ctrlUsed = 0;
    uint32_t dataUsed = 0;

    VHRLE7b rle;
    verr err = rle.pack_DMode(
        input.data(), static_cast<uint32_t>(input.size()),
        ctrl.data(), ctrlCapacity,
        data.data(), dataCapacity,
        4, 127,
        &ctrlUsed, &dataUsed);

    CHECK(err == vok, "negative: baseline pack failed");
    if (err != vok)
        return false;

    std::vector<uint8_t> output(input.size(), 0);

    // Corrupted control payload -> control CRC failure.
    {
        std::vector<uint8_t> bad = ctrl;
        bad[sizeof(VHRLE7b::sthdr)] ^= 0xFF;
        err = rle.unpack_DMode(
            bad.data(), ctrlUsed, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errRLECRC,
              "negative: corrupted control CRC not detected");
    }

    // Corrupted data stream -> output CRC failure.
    if (dataUsed != 0)
    {
        std::vector<uint8_t> badData = data;
        badData[0] ^= 0xFF;
        err = rle.unpack_DMode(
            ctrl.data(), ctrlUsed, badData.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errDSTCRC,
              "negative: corrupted output CRC not detected");
    }

    // Wrong content type.
    {
        std::vector<uint8_t> bad = ctrl;
        VHRLE7b::sthdr *hdr = reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        hdr->ctype = VHRLE7b::contentTypeStd;
        err = rle.unpack_DMode(
            bad.data(), ctrlUsed, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errCTypeUnsupported,
              "negative: ctype=0 not rejected");
    }

    // Non-zero reserved byte.
    {
        std::vector<uint8_t> bad = ctrl;
        VHRLE7b::sthdr *hdr = reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        hdr->res1 = 1;
        err = rle.unpack_DMode(
            bad.data(), ctrlUsed, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err != vok, "negative: non-zero reserved byte not rejected");
    }

    // Truncated control stream.
    {
        err = rle.unpack_DMode(
            ctrl.data(), ctrlUsed - 1, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err != vok, "negative: truncated control stream not rejected");
    }

    // Extra control byte.
    {
        std::vector<uint8_t> extra = ctrl;
        extra.push_back(0);
        err = rle.unpack_DMode(
            extra.data(), ctrlUsed + 1, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err != vok, "negative: extra control byte not rejected");
    }

    // Extra data byte.
    {
        std::vector<uint8_t> extra = data;
        extra.push_back(0);
        err = rle.unpack_DMode(
            ctrl.data(), ctrlUsed, extra.data(), dataUsed + 1,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errStreamSyncLost,
              "negative: extra data byte not rejected");
    }

    // Zero chunk count. Disable CRC checks to reach the chunk parser.
    {
        std::vector<uint8_t> bad = ctrl;
        bad[sizeof(VHRLE7b::sthdr)] = 0;
        err = rle.unpack_DMode(
            bad.data(), ctrlUsed, data.data(), dataUsed,
            output.data(), static_cast<uint32_t>(output.size()), false, false);
        CHECK(err == VHRLE7BERR::errDModeInvalidFormat,
              "negative: zero chunk count not rejected");
    }

    // Truncated data stream. Disable CRC checks to reach the data reader.
    if (dataUsed != 0)
    {
        err = rle.unpack_DMode(
            ctrl.data(), ctrlUsed, data.data(), dataUsed - 1,
            output.data(), static_cast<uint32_t>(output.size()), false, false);
        CHECK(err == VHRLE7BERR::errDataStreamEmpty,
              "negative: truncated data stream not rejected");
    }

    // Pack with a too-small control buffer.
    {
        std::vector<uint8_t> smallCtrl(16, 0);
        uint32_t used = 0;
        err = rle.pack_DMode(
            input.data(), static_cast<uint32_t>(input.size()),
            smallCtrl.data(), static_cast<uint32_t>(smallCtrl.size()),
            data.data(), dataCapacity, 4, 127, &used, nullptr);
        CHECK(err == VHRLE7BERR::errDestMemorySize,
              "negative: small control buffer not rejected");
    }

    // Pack with no data buffer but input needs STD chunks.
    {
        uint32_t used = 0;
        err = rle.pack_DMode(
            input.data(), static_cast<uint32_t>(input.size()),
            ctrl.data(), ctrlCapacity,
            nullptr, 0, 4, 127, &used, nullptr);
        CHECK(err == VHRLE7BERR::errDestMemorySize,
              "negative: missing data buffer not rejected");
    }

    // Invalid settings.
    {
        uint32_t used = 0;
        err = rle.pack_DMode(
            input.data(), static_cast<uint32_t>(input.size()),
            ctrl.data(), ctrlCapacity,
            data.data(), dataCapacity, 3, 127, &used, nullptr);
        CHECK(err == VHRLE7BERR::errSettings,
              "negative: minRLE < 4 not rejected");
    }

    // Null source.
    {
        uint32_t used = 0;
        err = rle.pack_DMode(
            nullptr, 0, ctrl.data(), ctrlCapacity,
            data.data(), dataCapacity, 4, 127, &used, nullptr);
        CHECK(err == VHRLE7BERR::errSrcMemorySize,
              "negative: null source not rejected");
    }

    return g_failures == 0;
}

int main()
{
    std::cout << "vhlibrle7b D-Mode Edge Tests (variant A, v0.2.0)" << std::endl;
    std::cout << "=================================================" << std::endl;

    // Small inputs.
    roundTrip("single-byte", std::vector<uint8_t>{0x42});
    roundTrip("two-bytes", std::vector<uint8_t>{0x42, 0x42});
    roundTrip("three-bytes", std::vector<uint8_t>{0x42, 0x42, 0x42});

    // All-RLE input: the data stream must be empty.
    roundTrip("all-RLE", std::vector<uint8_t>(1000, 0x41), 4, 127, true);

    // No repeats: all literals.
    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>(i));
        roundTrip("no-repeat", data);
    }

    // Runs below minRLE: all literals.
    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>((i / 3) % 2 ? 'B' : 'C'));
        roundTrip("runs-of-3", data);
    }

    // Runs of 4: RLE chunks.
    {
        std::vector<uint8_t> data;
        for (uint32_t i = 0; i < 1000; ++i)
            data.push_back(static_cast<uint8_t>((i / 4) % 2 ? 'B' : 'C'));
        roundTrip("runs-of-4", data);
    }

    // Long runs crossing the 127-byte chunk boundary.
    roundTrip("run-127", std::vector<uint8_t>(127, 0x5A));
    roundTrip("run-128", std::vector<uint8_t>(128, 0x5A));
    roundTrip("run-255", std::vector<uint8_t>(255, 0x5A));

    // maxRLE boundary and minRLE == maxRLE.
    roundTrip("maxRLE-4", makeMixedPattern(1000), 4, 4);
    roundTrip("minRLE=maxRLE", std::vector<uint8_t>(300, 0x33), 4, 4);
    roundTrip("maxRLE-127", makeMixedPattern(1000), 4, 127);

    // Mixed binary data, including zero bytes.
    {
        std::vector<uint8_t> data = makeMixedPattern(1000);
        data[100] = 0;
        data[101] = 0;
        data[102] = 0;
        data[103] = 0;
        roundTrip("binary-with-zero", data);
    }

    // All-RLE input with a null data buffer must be accepted.
    {
        // 254 = 2 * 127, so there is no STD remainder.
        std::vector<uint8_t> input(254, 0x77);
        const uint32_t ctrlCapacity = static_cast<uint32_t>(
            input.size() * 2 + sizeof(VHRLE7b::sthdr));
        std::vector<uint8_t> ctrl(ctrlCapacity, 0);
        uint32_t ctrlUsed = 0;
        uint32_t dataUsed = 0;
        VHRLE7b rle;

        verr err = rle.pack_DMode(
            input.data(), static_cast<uint32_t>(input.size()),
            ctrl.data(), ctrlCapacity,
            nullptr, 0, 4, 127,
            &ctrlUsed, &dataUsed);
        CHECK(err == vok, "null data buffer: pack failed");
        CHECK(dataUsed == 0, "null data buffer: data stream must be empty");

        std::vector<uint8_t> output(input.size(), 0);
        err = rle.unpack_DMode(
            ctrl.data(), ctrlUsed, nullptr, 0,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == vok, "null data buffer: unpack failed");
        CHECK(output == input, "null data buffer: round-trip mismatch");
    }

    negativeTests();

    if (g_failures != 0)
    {
        std::cerr << "\n" << g_failures << " test(s) FAILED" << std::endl;
        return 1;
    }

    std::cout << "\nAll D-Mode edge tests PASSED" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_dmode_edge.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
