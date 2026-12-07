/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : Unit test for D-Mode unpack with data stream file support (v0.2.0)
 * Revision      : 0.2.0+
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : tests/test_unpack_dmode_advanced.cpp (supplemental - handles .data files)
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
#include <unistd.h>

#include "../src/vhlibrle7b.hpp"

int main(int argc, char** argv)
{
    std::cout << "vhlibrle7b D-Mode Advanced Unpack Test (v0.2.0)" << std::endl;
    
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <dmode_control_file> <dmode_data_file>" << std::endl;
        std::cout << "Example: " << argv[0] 
                  << " ../tests/packed/file.dmode ../tests/packed/file_data.dat" << std::endl;
        return 1;
    }
    
    // Read control stream
    std::ifstream ctrlFile(argv[1], std::ios::binary);
    if (!ctrlFile.is_open()) {
        std::cerr << "Error opening control file: " << argv[1] << std::endl;
        return 2;
    }
    
    std::vector<uint8_t> ctrlData((std::istreambuf_iterator<char>(ctrlFile)),
                                   std::istreambuf_iterator<char>());
                                   
    ctrlFile.close();
    
    // Read data stream  
    std::ifstream dataFile(argv[2], std::ios::binary);
    std::vector<uint8_t> dataStream((std::istreambuf_iterator<char>(dataFile)),
                                     std::istreambuf_iterator<char>());
                                     
    dataFile.close();
    
    // Get header info
    const VHRLE7b::sthdr* hdr = reinterpret_cast<const VHRLE7b::sthdr*>(ctrlData.data());
    uint32_t srcSize = hdr->srcsize;
    
    std::cout << "Header info:" << std::endl;
    std::cout << "  ctpe=" << static_cast<int>(hdr->ctype) << std::endl;
    std::cout << "  spans=" << hdr->spans << std::endl;
    std::cout << "  size=" << hdr->srcsize << std::endl;
    
    // Allocate output buffer
    std::vector<uint8_t> output(srcSize);
    
    // Call unpack_DMode
    VHRLE7b rle;
    verr err = rle.unpack_DMode(
        ctrlData.data(),
        static_cast<uint32_t>(ctrlData.size()),
        dataStream.empty() ? nullptr : dataStream.data(),
        static_cast<uint32_t>(dataStream.size()),
        output.data(),
        srcSize
    );
    
    if (err != vok) {
        std::cerr << "Unpack failed! Error code: " << err << std::endl;
        return 3;
    }
    
    std::cout << "Unpack SUCCESS!" << std::endl;
    std::cout << "Output size: " << output.size() << " bytes" << std::endl;
    
    // CRC check
    uint32_t actualCrc = VHRLE7bCRC32::calcBlockCRC32(output.data(), output.size());
    std::cout << "CRC verification: expected 0x" << std::hex << hdr->crc32src 
              << ", got 0x" << actualCrc << std::dec << std::endl;
              
    return (actualCrc == hdr->crc32src) ? 0 : 1;
}

/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : tests/.. (placeholder comment line)
 * Revision         : 0.2.0+
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */