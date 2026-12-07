/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for B-Mode pack functionality (v0.1.0+)
 * Revision      : 0.2.0+
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_pack_bmode.cpp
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
    std::cout << "vhlibrle7b B-Mode Pack Test (v0.1.0+)" << std::endl;
    std::cout << "=========================================" << std::endl;
    
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <input_file> <packed_output>" << std::endl;
        std::cout << "Example: " << argv[0] 
                  << " ../tests/original/file.txt tests/packed/file.packed.bmode" << std::endl;
        return 1;
    }
    
    std::string inputFile = argv[1];
    std::string outputFile = argv[2];
    
    mkdir("tests/packed", 0755);
    
    // Read input file
    std::vector<uint8_t> inputData = readFile(inputFile);
    
    if (inputData.empty()) {
        std::cerr << "Failed to read input file!" << std::endl;
        return 2;
    }
    
    std::cout << "Input file: " << inputFile << std::endl;
    std::cout << "Input size: " << inputData.size() << " bytes" << std::endl;
    
    // Allocate output buffer (estimate maximum possible size + header)
    uint32_t maxOutputSize = static_cast<uint32_t>(inputData.size()) + sizeof(VHRLE7b::sthdr);
    std::vector<uint8_t> outputBuffer(maxOutputSize, 0);
    
    std::cout << "Estimated output size: " << maxOutputSize << " bytes" << std::endl;
    
    // Call pack_BMode
    VHRLE7b rle;
    verr err = rle.pack(inputData.data(), static_cast<uint32_t>(inputData.size()),
                       outputBuffer.data(), maxOutputSize, 4, 127);
    
    if (err != vok) {
        std::cerr << "Pack FAILED with error code: " << err << std::endl;
        return 3;
    }
    
    // Get header info
    const VHRLE7b::sthdr* hdr = reinterpret_cast<const VHRLE7b::sthdr*>(outputBuffer.data());
    
    std::cout << "\nHeader:" << std::endl;
    std::cout << "  Magic: \"";
    for (int i = 0; i < 8; i++) printf("%c", hdr->pfx[i]);
    std::cout << "\"" << std::endl;
    std::cout << "  Spans: " << hdr->spans << std::endl;
    std::cout << "  Original size: " << hdr->srcsize << std::endl;
    std::cout << "  CRC source: 0x" << std::hex << hdr->crc32src << std::dec << std::endl;
    std::cout << "  Compressed size: " << hdr->rlesize << std::endl;
    
    // Calculate actual compressed size from header
    uint32_t totalRLESize = sizeof(VHRLE7b::sthdr) + hdr->rlesize;
    
    std::cout << "Compression ratio: " << (static_cast<double>(totalRLESize) / inputData.size() * 100) 
              << "% of original" << std::endl;
    
    // Save packed data
    saveFile(std::vector<uint8_t>(outputBuffer.begin(), outputBuffer.begin() + totalRLESize),
             outputFile);
             
    std::cout << "Saved to: " << outputFile << " (" << totalRLESize << " bytes)" << std::endl;
    
    // Verify by unpacking
    std::cout << "\nVerifying by re-unpacking..." << std::endl;
    std::vector<uint8_t> verifyBuffer(static_cast<size_t>(hdr->srcsize));
    verr unerr = rle.unpack(outputBuffer.data(), totalRLESize, verifyBuffer.data(), hdr->srcsize);
    
    if (unerr == vok && verifyBuffer == inputData) {
        std::cout << "Verification: PASSED - Round-trip successful!" << std::endl;
    } else {
        std::cout << "Verification: FAILED!" << std::endl;
        if (unerr != vok) {
            std::cerr << "Unpack error during verification: " << unerr << std::endl;
        }
        return 4;
    }
    
    std::cout << "\nB-Mode Pack test completed successfully!" << std::endl;
    return 0;
}
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/test_pack_bmode.cpp
 * Revision         : 0.1.0+
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */