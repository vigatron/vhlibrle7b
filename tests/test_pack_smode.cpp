/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for S-Mode pack functionality
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_pack_smode.cpp
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>

#include "../src/vhlibrle7b.hpp"

static std::vector<uint8_t> g_input;
static std::vector<uint8_t> g_packed;
static std::vector<uint8_t> g_unpackInput;
static std::vector<uint8_t> g_unpackOutput;

/**
 * @brief Read a byte from the source buffer by position.
 * @param byte Output byte.
 * @param pos Source position.
 * @return true on success, false at EOF.
 */
static bool readInput(uint8_t *byte, size_t pos)
{
    if (pos >= g_input.size())
        return false;
    *byte = g_input[pos];
    return true;
}

/**
 * @brief Write a packed byte by position.
 * @param byte Byte value.
 * @param pos Destination position.
 * @param phdr Ignored.
 * @return true on success.
 */
static bool writePacked(uint8_t byte, size_t pos, void *phdr)
{
    (void)phdr;
    if (g_packed.size() <= pos)
        g_packed.resize(pos + 1, 0);
    g_packed[pos] = byte;
    return true;
}

/**
 * @brief Read a byte from the packed buffer by position.
 * @param byte Output byte.
 * @param pos Packed stream position.
 * @return true on success, false at EOF.
 */
static bool readPacked(uint8_t *byte, size_t pos)
{
    if (pos >= g_unpackInput.size())
        return false;
    *byte = g_unpackInput[pos];
    return true;
}

/**
 * @brief Write a reconstructed byte by position.
 * @param byte Byte value.
 * @param pos Output position.
 * @param phdr Ignored.
 * @return true on success.
 */
static bool writeOutput(uint8_t byte, size_t pos, void *phdr)
{
    (void)phdr;
    if (g_unpackOutput.size() <= pos)
        g_unpackOutput.resize(pos + 1, 0);
    g_unpackOutput[pos] = byte;
    return true;
}

/**
 * @brief Read a binary file.
 * @param filename Input path.
 * @return File contents or an empty vector on error.
 */
static std::vector<uint8_t> readFile(const std::string &filename)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open())
    {
        std::cerr << "Error: cannot open file: " << filename << std::endl;
        return {};
    }

    file.seekg(0, std::ios::end);
    std::streamoff size = file.tellg();
    file.seekg(0, std::ios::beg);
    if (size <= 0)
        return {};

    std::vector<uint8_t> data(static_cast<size_t>(size));
    file.read(reinterpret_cast<char *>(data.data()), size);
    return data;
}

/**
 * @brief Write a binary file.
 * @param data Data to write.
 * @param filename Output path.
 * @return true on success.
 */
static bool writeFile(const std::vector<uint8_t> &data, const std::string &filename)
{
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open())
    {
        std::cerr << "Error: cannot create file: " << filename << std::endl;
        return false;
    }

    if (!data.empty())
        file.write(reinterpret_cast<const char *>(data.data()),
                   static_cast<std::streamsize>(data.size()));
    return file.good();
}

int main(int argc, char **argv)
{
    std::cout << "vhlibrle7b S-Mode Pack Test (v0.2.0)" << std::endl;
    std::cout << "=====================================" << std::endl;

    if (argc != 3)
    {
        std::cout << "Usage: " << argv[0]
                  << " <input_file> <packed_output>" << std::endl;
        return 1;
    }

    g_input = readFile(argv[1]);
    if (g_input.empty())
    {
        std::cerr << "Failed to read input file!" << std::endl;
        return 2;
    }

    g_packed.clear();

    VHRLE7b rle;
    verr err = rle.pack_SMode(readInput, writePacked, 4, 127);
    if (err != vok)
    {
        std::cerr << "pack_SMode failed with error code: " << err << std::endl;
        return 3;
    }

    if (g_packed.size() < sizeof(VHRLE7b::sthdr))
    {
        std::cerr << "Packed stream is too small!" << std::endl;
        return 4;
    }

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(g_packed.data());

    std::cout << "Input size: " << g_input.size() << " bytes" << std::endl;
    std::cout << "Packed size: " << g_packed.size() << " bytes" << std::endl;
    std::cout << "Header:" << std::endl;
    std::cout << "  magic: \"";
    for (int i = 0; i < 8; ++i)
        std::cout << static_cast<char>(hdr->pfx[i]);
    std::cout << "\"" << std::endl;
    std::cout << "  ctype: " << static_cast<int>(hdr->ctype) << std::endl;
    std::cout << "  spans: " << hdr->spans << std::endl;
    std::cout << "  srcsize: " << hdr->srcsize << std::endl;
    std::cout << "  rlesize: " << hdr->rlesize << std::endl;

    if (std::memcmp(hdr->pfx, "VHRLE7b ", 8) != 0)
    {
        std::cerr << "Invalid magic!" << std::endl;
        return 5;
    }

    if (hdr->ctype != VHRLE7b::contentTypeStd)
    {
        std::cerr << "Invalid ctype: expected 0, got "
                  << static_cast<int>(hdr->ctype) << std::endl;
        return 6;
    }

    if (hdr->srcsize != g_input.size())
    {
        std::cerr << "Invalid srcsize!" << std::endl;
        return 7;
    }

    if (hdr->rlesize != g_packed.size() - sizeof(VHRLE7b::sthdr))
    {
        std::cerr << "Invalid rlesize!" << std::endl;
        return 8;
    }

    if (hdr->spans == 0)
    {
        std::cerr << "Invalid spans count!" << std::endl;
        return 9;
    }

    if (!writeFile(g_packed, argv[2]))
        return 10;

    // Verify the round-trip through the S-Mode unpack API.
    g_unpackInput = g_packed;
    g_unpackOutput.clear();
    VHRLE7bStreams streams(readPacked, writeOutput);
    err = rle.unpack_SMode(streams);
    if (err != vok)
    {
        std::cerr << "unpack_SMode verification failed with error code: "
                  << err << std::endl;
        return 11;
    }

    if (g_unpackOutput != g_input)
    {
        std::cerr << "Round-trip mismatch!" << std::endl;
        return 12;
    }

    std::cout << "Round-trip verification: PASSED" << std::endl;
    std::cout << "Saved to: " << argv[2] << std::endl;
    std::cout << "\nS-Mode Pack test completed successfully!" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_pack_smode.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
