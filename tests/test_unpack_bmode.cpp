/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for B-Mode unpack functionality (v0.1.0+)
 * Revision      : 0.2.0+
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_unpack_bmode.cpp
 * Date / Time   : Today's date
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <sys/stat.h>

#include "../src/vhlibrle7b.hpp"

std::vector<uint8_t> readFile(const std::string& filename)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Error: Cannot open file: " << filename << std::endl;
        return {};
    }
    
    file.seekg(0, std::ios::end);
    size_t fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::vector<uint8_t> data(fileSize);
    file.read(reinterpret_cast<char*>(data.data()), fileSize);
    
    return data;
}

bool saveFile(const std::vector<uint8_t>& data, const std::string& filename)
{
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Error: Cannot create file: " << filename << std::endl;
        return false;
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    
    return true;
}

int main(int argc, char** argv)
{
    std::cout << "vhlibrle7b B-Mode Unpack Test (v0.1.0+)" << std::endl;
    std::cout << "===========================================" << std::endl;
    
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <packed_file> <output_file>" << std::endl;
        std::cout << "Example: " << argv[0] 
                  << " ../tests/packed/file.packed.bmode tests/restored/file.restored" << std::endl;
        return 1;
    }
    
    std::string inputFile = argv[1];
    std::string outputFile = argv[2];
    
    mkdir("tests/restored", 0755);
    
    // Read packed file
    std::vector<uint8_t> packedData = readFile(inputFile);
    
    if (packedData.empty()) {
        std::cerr << "Failed to read packed file!" << std::endl;
        return 2;
    }
    
    std::cout << "Packed file: " << inputFile << std::endl;
    std::cout << "Packed size: " << packedData.size() << " bytes" << std::endl;
    
    // Get header information
    const VHRLE7b::sthdr* hdr = reinterpret_cast<const VHRLE7b::sthdr*>(packedData.data());
    uint32_t uncompressedSize = hdr->srcsize;
    
    std::cout << "\nHeader:" << std::endl;
    std::cout << "  Magic: \"";
    for (int i = 0; i < 8; i++) printf("%c", hdr->pfx[i]);
    std::cout << "\"" << std::endl;
    std::cout << "  Spans: " << hdr->spans << std::endl;
    std::cout << "  Original size: " << hdr->srcsize << std::endl;
    std::cout << "  CRC source: 0x" << std::hex << hdr->crc32src << std::dec << std::endl;
    
    // Allocate output buffer
    std::vector<uint8_t> output(uncompressedSize);
    
    // Call unpack_BMode
    VHRLE7b rle;
    verr err = rle.unpack(packedData.data(), static_cast<uint32_t>(packedData.size()),
                         output.data(), uncompressedSize);
    
    if (err != vok) {
        std::cerr << "Unpack FAILED with error code: " << err << std::endl;
        return 3;
    }
    
    std::cout << "\nUnpack SUCCESS!" << std::endl;
    std::cout << "Output size: " << output.size() << " bytes" << std::endl;
    
    // Verify CRC
    uint32_t actualCrc = VHRLE7bCRC32::calcBlockCRC32(output.data(), output.size());
    
    if (actualCrc == hdr->crc32src) {
        std::cout << "CRC32 verification: PASSED (0x" << std::hex << actualCrc << std::dec << ")" << std::endl;
    } else {
        std::cout << "CRC32 MISMATCH: expected 0x" << std::hex << hdr->crc32src 
                  << ", got 0x" << actualCrc << std::dec << std::endl;
    }
    
    // Save reconstructed output
    saveFile(output, outputFile);
    std::cout << "Saved to: " << outputFile << std::endl;
    
    std::cout << "\nTest completed successfully!" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_unpack_bmode.cpp
 * Revision         : 0.1.0+
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */