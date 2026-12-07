/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for S-Mode unpack functionality
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_unpack_smode.cpp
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

static std::vector<uint8_t> g_packed;
static std::vector<uint8_t> g_output;

/**
 * @brief Read a byte from the packed buffer by position.
 * @param byte Output byte.
 * @param pos Packed stream position.
 * @return true on success, false at EOF.
 */
static bool readPacked(uint8_t *byte, size_t pos)
{
    if (pos >= g_packed.size())
        return false;
    *byte = g_packed[pos];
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
    if (g_output.size() <= pos)
        g_output.resize(pos + 1, 0);
    g_output[pos] = byte;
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
    std::cout << "vhlibrle7b S-Mode Unpack Test (v0.2.0)" << std::endl;
    std::cout << "=======================================" << std::endl;

    if (argc != 3)
    {
        std::cout << "Usage: " << argv[0]
                  << " <packed_file> <output_file>" << std::endl;
        return 1;
    }

    g_packed = readFile(argv[1]);
    if (g_packed.size() < sizeof(VHRLE7b::sthdr))
    {
        std::cerr << "Failed to read packed file or file is too small!"
                  << std::endl;
        return 2;
    }

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(g_packed.data());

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

    if (hdr->srcsize == 0)
    {
        std::cerr << "Invalid source size!" << std::endl;
        return 3;
    }

    g_output.clear();
    VHRLE7bStreams streams(readPacked, writeOutput);
    VHRLE7b rle;
    verr err = rle.unpack_SMode(streams);
    if (err != vok)
    {
        std::cerr << "unpack_SMode failed with error code: " << err << std::endl;
        return 4;
    }

    if (g_output.size() != hdr->srcsize)
    {
        std::cerr << "Invalid output size!" << std::endl;
        return 5;
    }

    uint32_t actualCrc = VHRLE7bCRC32::calcBlockCRC32(
        g_output.data(), static_cast<uint32_t>(g_output.size()));
    if (actualCrc != hdr->crc32src)
    {
        std::cerr << "CRC mismatch: expected 0x" << std::hex << hdr->crc32src
                  << ", got 0x" << actualCrc << std::dec << std::endl;
        return 6;
    }

    if (!writeFile(g_output, argv[2]))
        return 7;

    std::cout << "Output size: " << g_output.size() << " bytes" << std::endl;
    std::cout << "CRC32 verification: PASSED" << std::endl;
    std::cout << "Saved to: " << argv[2] << std::endl;
    std::cout << "\nS-Mode Unpack test completed successfully!" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_unpack_smode.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
