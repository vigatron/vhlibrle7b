/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for D-Mode unpack functionality (variant A)
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_unpack_dmode.cpp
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

/**
 * @brief Read a binary file into a byte vector.
 * @param filename Input file path.
 * @return File contents, or an empty vector on error.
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
 * @brief Write a byte vector to a binary file.
 * @param data Data to write.
 * @param filename Output file path.
 * @return true on success, false otherwise.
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
    std::cout << "vhlibrle7b D-Mode Unpack Test (variant A, v0.2.0)" << std::endl;
    std::cout << "=================================================" << std::endl;

    if (argc != 4)
    {
        std::cout << "Usage: " << argv[0]
                  << " <control_file> <data_file> <output_file>" << std::endl;
        return 1;
    }

    const std::string ctrlFile = argv[1];
    const std::string dataFile = argv[2];
    const std::string outputFile = argv[3];

    std::vector<uint8_t> ctrlData = readFile(ctrlFile);
    if (ctrlData.size() < sizeof(VHRLE7b::sthdr))
    {
        std::cerr << "Failed to read control stream or file is too small!"
                  << std::endl;
        return 2;
    }

    std::vector<uint8_t> dataData = readFile(dataFile);

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(ctrlData.data());

    std::cout << "Control stream: " << ctrlFile
              << " (" << ctrlData.size() << " bytes)" << std::endl;
    std::cout << "Data stream: " << dataFile
              << " (" << dataData.size() << " bytes)" << std::endl;
    std::cout << "\n=== Header ===" << std::endl;
    std::cout << "Magic: \"";
    for (int i = 0; i < 8; ++i)
        std::cout << static_cast<char>(hdr->pfx[i]);
    std::cout << "\"" << std::endl;
    std::cout << "ctype: " << static_cast<int>(hdr->ctype) << std::endl;
    std::cout << "spans: " << hdr->spans << std::endl;
    std::cout << "srcsize: " << hdr->srcsize << std::endl;
    std::cout << "rlesize (control payload): " << hdr->rlesize << std::endl;

    if (hdr->srcsize == 0)
    {
        std::cerr << "Invalid source size!" << std::endl;
        return 3;
    }

    std::vector<uint8_t> output(hdr->srcsize, 0);

    VHRLE7b rle;
    verr err = rle.unpack_DMode(
        ctrlData.data(), static_cast<uint32_t>(ctrlData.size()),
        dataData.empty() ? nullptr : dataData.data(),
        static_cast<uint32_t>(dataData.size()),
        output.data(), static_cast<uint32_t>(output.size()));

    if (err != vok)
    {
        std::cerr << "unpack_DMode failed with error code: " << err << std::endl;
        return 4;
    }

    uint32_t actualCrc = VHRLE7bCRC32::calcBlockCRC32(
        output.data(), static_cast<uint32_t>(output.size()));

    if (actualCrc != hdr->crc32src)
    {
        std::cerr << "CRC mismatch: expected 0x" << std::hex << hdr->crc32src
                  << ", got 0x" << actualCrc << std::dec << std::endl;
        return 5;
    }

    if (!writeFile(output, outputFile))
        return 6;

    std::cout << "\nUnpack SUCCESS!" << std::endl;
    std::cout << "Output size: " << output.size() << " bytes" << std::endl;
    std::cout << "CRC32 verification: PASSED" << std::endl;
    std::cout << "Saved to: " << outputFile << std::endl;

    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_unpack_dmode.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
