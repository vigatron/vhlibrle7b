/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : C++ library implementing a 7-bit Run-Length Encoding (RLE) algorithm
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : src/vhlibrle7berrs.hpp
 * Content size  : 829
 * Date / Time   : 19-09-2026 20:18:21
 * MD5           : beba1802664244668f7f596c9ec63652
 * Notes         : MD5 = file content without header/footer
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#pragma once

#include <cstdint>

namespace VHRLE7BERR
{

    enum Status : uint32_t
    {
        okstat = 0,

        errSrcOutOfRange,   // Source BMode reader
        errDstOutOfRange,   // Destination BMode writer
        errOutOfRange,

        errSrcMemorySize,
        errSrcInvalid,
        errSrcVersion,

        errRLEInvalidHeader,
        errRLESourceInvalid,

        errDestMemorySize,
        errSettings,
        errAlign,
        errWrite,
        errInternal,

        // Wrong CRC
        errCRC,
        errRLECRC,
        errDSTCRC,

        errNotImplemented,
        errInvalidCallback,
        errInvalidRLESource,
        errWriteError,
        errUnpackProcessFailed,

        //
        errBlockModeParams,

        //
        errIOSource,
        errIODestination,

        errCheckFailed,
        
        // ==================== D-Mode Specific Errors ====================
        
        errDModeInvalidFormat,     // Invalid D-Mode data format
        errDualStreamMisMatch,     // Control/Data stream mismatch during unpacking  
        errCTypeUnsupported,       // Unsupported content type for operation
        errInvalidCTypeField,      // Invalid ctype value in header (not 0/1/2)
        errPackDModeFailed,        // pack_DMode operation failed
        errUnpackDModeFailed,      // unpack_DMode operation failed
        errControlStreamEmpty,     // Control stream is empty when expected to have data
        errDataStreamEmpty,        // Data stream is empty when expected to have STD chunks
        
        // Header validation for v0.1.1
        errHeaderV011Invalid,      // v0.1.1 header format invalid
        errReservedFieldsCheck,    // Reserved bytes res1-res3 must be zero
        
        // Dual Stream synchronization errors
        errStreamSyncLost,         // Control and Data streams desynchronized during unpack
        errChunkSplittingFailed    // Could not split data into control/data streams correctly
        
    };

};
/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : src/vhlibrle7berrs.hpp
 * Revision         : 0.2.0
 * Content size     : [TBD]
 * Date / Time      : 19-09-2026 20:18:21
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */