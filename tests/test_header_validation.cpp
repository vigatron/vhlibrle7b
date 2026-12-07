/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Header validation and mode-separation tests
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_header_validation.cpp
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#include <iostream>
#include <vector>
#include <cstdint>
#include <cstring>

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

int main()
{
    std::cout << "vhlibrle7b Header Validation Tests (v0.2.0)" << std::endl;
    std::cout << "=============================================" << std::endl;

    VHRLE7b rle;
    std::vector<uint8_t> input(100, 0x42);
    std::vector<uint8_t> packed(input.size() + sizeof(VHRLE7b::sthdr) + 16, 0);

    verr err = rle.pack(input.data(), static_cast<uint32_t>(input.size()),
                        packed.data(), static_cast<uint32_t>(packed.size()));
    CHECK(err == vok, "pack_BMode failed");

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(packed.data());
    const uint32_t packedSize = static_cast<uint32_t>(
        sizeof(VHRLE7b::sthdr) + hdr->rlesize);

    CHECK(hdr->ctype == VHRLE7b::contentTypeStd,
          "pack_BMode must set ctype = 0");
    CHECK(rle.isValidHeader(hdr) == vok,
          "valid B-Mode header rejected");
    CHECK(rle.isValidHeader(hdr, VHRLE7b::contentTypeStd) == vok,
          "B-Mode header rejected for B-Mode operation");
    CHECK(rle.isValidHeader(hdr, VHRLE7b::contentTypeControl) ==
              VHRLE7BERR::errCTypeUnsupported,
          "B-Mode header accepted for D-Mode operation");

    // Invalid ctype.
    {
        std::vector<uint8_t> bad = packed;
        VHRLE7b::sthdr *badHdr =
            reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        badHdr->ctype = 3;
        CHECK(rle.isValidHeader(badHdr) ==
                  VHRLE7BERR::errInvalidCTypeField,
              "ctype = 3 not rejected");
        CHECK(rle.isValidHeader(badHdr, VHRLE7b::contentTypeStd) ==
                  VHRLE7BERR::errInvalidCTypeField,
              "ctype = 3 not rejected with expected mode");
    }

    // Non-zero reserved byte.
    {
        std::vector<uint8_t> bad = packed;
        VHRLE7b::sthdr *badHdr =
            reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        badHdr->res1 = 1;
        CHECK(rle.isValidHeader(badHdr) ==
                  VHRLE7BERR::errReservedFieldsCheck,
              "non-zero reserved byte not rejected");
    }

    // Zero spans.
    {
        std::vector<uint8_t> bad = packed;
        VHRLE7b::sthdr *badHdr =
            reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        badHdr->spans = 0;
        CHECK(rle.isValidHeader(badHdr) == VHRLE7BERR::errSrcInvalid,
              "zero spans not rejected");
    }

    // Zero source size.
    {
        std::vector<uint8_t> bad = packed;
        VHRLE7b::sthdr *badHdr =
            reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        badHdr->srcsize = 0;
        CHECK(rle.isValidHeader(badHdr) == VHRLE7BERR::errSrcInvalid,
              "zero srcsize not rejected");
    }

    // B-Mode unpack must reject a D-Mode header.
    {
        std::vector<uint8_t> bad = packed;
        VHRLE7b::sthdr *badHdr =
            reinterpret_cast<VHRLE7b::sthdr *>(bad.data());
        badHdr->ctype = VHRLE7b::contentTypeControl;
        std::vector<uint8_t> output(input.size(), 0);
        err = rle.unpack(bad.data(), packedSize,
                         output.data(),
                         static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errRLEInvalidHeader,
              "B-Mode unpack accepted a D-Mode header");
    }

    // D-Mode unpack must reject a B-Mode header.
    {
        std::vector<uint8_t> output(input.size(), 0);
        err = rle.unpack_DMode(
            packed.data(), packedSize, nullptr, 0,
            output.data(), static_cast<uint32_t>(output.size()));
        CHECK(err == VHRLE7BERR::errCTypeUnsupported,
              "D-Mode unpack accepted a B-Mode header");
    }

    if (g_failures != 0)
    {
        std::cerr << "\n" << g_failures << " test(s) FAILED" << std::endl;
        return 1;
    }

    std::cout << "\nAll header validation tests PASSED" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_header_validation.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
