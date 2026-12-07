/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for D-Mode pack functionality (variant A)
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_pack_dmode.cpp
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
    std::cout << "vhlibrle7b D-Mode Pack Test (variant A, v0.2.0)" << std::endl;
    std::cout << "===============================================" << std::endl;

    if (argc != 4)
    {
        std::cout << "Usage: " << argv[0]
                  << " <input_file> <control_output> <data_output>" << std::endl;
        return 1;
    }

    const std::string inputFile = argv[1];
    const std::string ctrlFile = argv[2];
    const std::string dataFile = argv[3];

    std::vector<uint8_t> input = readFile(inputFile);
    if (input.empty())
    {
        std::cerr << "Failed to read input file!" << std::endl;
        return 2;
    }

    std::cout << "Input file: " << inputFile << std::endl;
    std::cout << "Input size: " << input.size() << " bytes" << std::endl;

    // Worst case: every RLE chunk takes two control bytes. One extra byte of
    // capacity for the data stream keeps the test simple.
    const uint32_t ctrlCapacity = static_cast<uint32_t>(
        input.size() * 2 + sizeof(VHRLE7b::sthdr));
    const uint32_t dataCapacity = static_cast<uint32_t>(input.size() + 1);

    std::vector<uint8_t> ctrlBuffer(ctrlCapacity, 0xEE);
    std::vector<uint8_t> dataBuffer(dataCapacity, 0xEE);

    uint32_t ctrlUsed = 0;
    uint32_t dataUsed = 0;

    VHRLE7b rle;
    verr err = rle.pack_DMode(
        input.data(), static_cast<uint32_t>(input.size()),
        ctrlBuffer.data(), ctrlCapacity,
        dataBuffer.data(), dataCapacity,
        4, 127,
        &ctrlUsed, &dataUsed);

    if (err != vok)
    {
        std::cerr << "pack_DMode failed with error code: " << err << std::endl;
        return 3;
    }

    if (ctrlUsed < sizeof(VHRLE7b::sthdr) || ctrlUsed > ctrlCapacity)
    {
        std::cerr << "Invalid control stream size: " << ctrlUsed << std::endl;
        return 4;
    }

    if (dataUsed > dataCapacity)
    {
        std::cerr << "Invalid data stream size: " << dataUsed << std::endl;
        return 5;
    }

    const VHRLE7b::sthdr *hdr =
        reinterpret_cast<const VHRLE7b::sthdr *>(ctrlBuffer.data());

    std::cout << "\n=== Header ===" << std::endl;
    std::cout << "Magic: \"";
    for (int i = 0; i < 8; ++i)
        std::cout << static_cast<char>(hdr->pfx[i]);
    std::cout << "\"" << std::endl;
    std::cout << "ctype: " << static_cast<int>(hdr->ctype) << std::endl;
    std::cout << "spans: " << hdr->spans << std::endl;
    std::cout << "srcsize: " << hdr->srcsize << std::endl;
    std::cout << "rlesize (control payload): " << hdr->rlesize << std::endl;
    std::cout << "control stream size: " << ctrlUsed << std::endl;
    std::cout << "data stream size: " << dataUsed << std::endl;

    if (std::memcmp(hdr->pfx, "VHRLE7b ", 8) != 0)
    {
        std::cerr << "Invalid magic!" << std::endl;
        return 6;
    }

    if (hdr->ctype != VHRLE7b::contentTypeControl)
    {
        std::cerr << "Invalid ctype: expected 1, got "
                  << static_cast<int>(hdr->ctype) << std::endl;
        return 7;
    }

    if (hdr->srcsize != input.size())
    {
        std::cerr << "Invalid srcsize!" << std::endl;
        return 8;
    }

    if (hdr->rlesize != ctrlUsed - sizeof(VHRLE7b::sthdr))
    {
        std::cerr << "Invalid rlesize!" << std::endl;
        return 9;
    }

    if (hdr->spans == 0)
    {
        std::cerr << "Invalid spans count!" << std::endl;
        return 10;
    }

    std::vector<uint8_t> ctrlOut(ctrlBuffer.begin(),
                                 ctrlBuffer.begin() + ctrlUsed);
    std::vector<uint8_t> dataOut(dataBuffer.begin(),
                                 dataBuffer.begin() + dataUsed);

    if (!writeFile(ctrlOut, ctrlFile))
        return 11;
    if (!writeFile(dataOut, dataFile))
        return 12;

    std::cout << "\nSaved control stream: " << ctrlFile << std::endl;
    std::cout << "Saved data stream: " << dataFile << std::endl;

    // Verify the round-trip immediately.
    std::vector<uint8_t> restored(input.size(), 0);
    err = rle.unpack_DMode(
        ctrlOut.data(), static_cast<uint32_t>(ctrlOut.size()),
        dataUsed != 0 ? dataOut.data() : nullptr, dataUsed,
        restored.data(), static_cast<uint32_t>(restored.size()));

    if (err != vok)
    {
        std::cerr << "unpack_DMode verification failed with error code: "
                  << err << std::endl;
        return 13;
    }

    if (restored != input)
    {
        std::cerr << "Round-trip mismatch!" << std::endl;
        return 14;
    }

    std::cout << "Round-trip verification: PASSED" << std::endl;
    std::cout << "\nD-Mode Pack test completed successfully!" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_pack_dmode.cpp
 * Revision         : 0.2.0
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */
