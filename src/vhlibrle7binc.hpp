/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : C++ library implementing a 7-bit Run-Length Encoding (RLE) algorithm
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : src/vhlibrle7binc.hpp
 * Content size  : 218
 * Date / Time   : 19-09-2026 20:18:21
 * MD5           : 308fdf9b15e3b9136c864445e859ac45
 * Notes         : MD5 = file content without header/footer
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#if defined(DEBUG_VHRLE7B)
#include <cstdio>
#endif

#ifndef VHPLATFORM_INCLUDED
#define verr uint32_t
#define verror(X) (X)
#define vok 0
#endif

/* Callback function template for input data */
typedef bool (*CallbackFunc_VHLIBRLE7B_IDATA)(uint8_t *pbv, size_t rpos);

/**
 * @brief Callback function template for output data with additional header pointer
 * @param bv Byte value to write
 * @param wpos Current write position in stream
 * @param phdr Pointer to header structure (can be nullptr or sthdr*)
 * @return true on success, false on failure
 */
typedef bool (*CallbackFunc_VHLIBRLE7B_ODATA)(uint8_t bv, size_t wpos, void *phdr);

/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : src/vhlibrle7binc.hpp
 * Revision         : 0.2.0
 * Content size     : [TBD]
 * Date / Time      : 19-09-2026 20:18:21
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */