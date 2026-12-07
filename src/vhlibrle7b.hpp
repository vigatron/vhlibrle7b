/* ======================================================================================
 * Library       : vhlibrle7b
 * Description   : C++ library implementing a 7-bit Run-Length Encoding (RLE) algorithm with D-Mode support
 * Revision      : 0.2.0
 * Source        : https://github.com/vigatron/vhlibrle7b
 * Disclaimer    : Provided "AS IS", without warranty.
 * License       : MIT
 * File          : src/vhlibrle7b.hpp
 * Content size  : [TBD]
 * Date / Time   : 19-09-2026 20:18:21
 * MD5           : [TBD after update]
 * Notes         : MD5 = file content without header/footer
 * Encoding      : UTF-8
 * Author        : Viktor Glebov / V01G04A81
 * Copyright     : © 2026 Viktor Glebov
 * ========================[ BEGIN FILE CONTENT ]====================================== */
#pragma once

#include "vhlibrle7binc.hpp"
#include "vhlibrle7berrs.hpp"
#include "vhlibrle7bcrc.hpp"
#include "vhlibrle7bmem.hpp"
#include "vhlibrle7bstrm.hpp"

/**
 * Embedded version RLE-7-bit
 */

class VHRLE7b
{

public:
    VHRLE7b() = default;

#pragma pack(push, 1)
    struct sthdr
    {
        uint8_t pfx[8];    // Default prefix (8 bytes: "VHRL7b ")
        uint32_t spans;    // Spans count field
        uint32_t crc32src; // Source data CRC32
        uint32_t srcsize;  // Source block length
        uint32_t crc32rle; // Destination data CRC32
        uint32_t rlesize;  // Destination block length
        uint8_t res1;      // Reserved byte 1 (v0.1.1+)
        uint8_t res2;      // Reserved byte 2 (v0.1.1+)
        uint8_t res3;      // Reserved byte 3 (v0.1.1+)
        uint8_t ctype;     // Content type: 0=std, 1=control stream, 2=data stream
    };
#pragma pack(pop)

    static_assert(sizeof(sthdr) == 32, "Header size must be exactly 32 bytes");
    
    // Content Type constants for D-Mode (v0.1.1)
    enum ContentType : uint8_t
    {
        contentTypeStd = 0,      // Standard mode (B-Mode / S-Mode, v0.1.0)
        contentTypeControl = 1,  // Control Byte Stream (D-Mode, v0.1.1)
        contentTypeData = 2      // Data Byte Stream (D-Mode, v0.1.1)
    };

    enum ChunkType : uint8_t
    {
        chunkSTD = 0,
        chunkRLE
    };

    /**
     * @brief Pack data array using `Memory Block mode`
     * @param srcptr Pointer to the raw input data buffer (must be 32-bit aligned).
     * @param srcsize Size of the raw input data in bytes.
     * @param dstptr Pointer to the output destination buffer (must be 32-bit aligned).
     * @param dstsize Total capacity of the destination buffer in bytes.
     * @param minRLE Minimum repeating sequence length to trigger RLE encoding (must be >= 4).
     * @param maxRLE Maximum allowed span size in bytes (must be in range [4, 127]).
     * @return Status::vok on success, or appropriate Status error code on failure.
     */
    verr pack(
        const uint8_t *srcptr,
        uint32_t srcsize,
        uint8_t *dstptr,
        uint32_t dstsize,
        uint8_t minRLE = 4,
        uint8_t maxRLE = 127)
    {
        //
        uint8_t *pbin = const_cast<uint8_t *>(srcptr);

        VHRLE7bMemRegion inpmem(pbin, srcsize);
        VHRLE7bMemRegion outmem(dstptr, dstsize);
        VHRLE7bMemRegions regions(inpmem, outmem);
        return pack_BMode(regions, minRLE, maxRLE);
    }

    /**
     * @brief Compresses data using the VHRLE7b run-length encoding algorithm.
     *
     * Packs raw source bytes into 7-bit RLE and Literal (STD) spans, prepending a 32-byte
     * header containing stream metadata and CRC32 checksums.
     *
     * @param[in]  srcptr   Pointer to the raw input data buffer (must be 32-bit aligned).
     * @param[in]  srcsize  Size of the raw input data in bytes.
     * @param[out] dstptr   Pointer to the output destination buffer (must be 32-bit aligned).
     * @param[in]  dstsize  Total capacity of the destination buffer in bytes.
     * @param[in]  minRLE   Minimum repeating sequence length to trigger RLE encoding (must be >= 4).
     * @param[in]  maxRLE   Maximum allowed span size in bytes (must be in range [4, 127]).
     *
     * @return Status::vok on success, or an appropriate Status error code on failure:
     *         - errDestMemorySize : Destination buffer is too small to fit the header.
     *         - errSettings       : Invalid parameter constraints (minRLE < 4, or maxSIZ outside [4, 127]).
     *         - errAlign          : Source or destination pointer is not 4-byte aligned.
     *         - errWrite          : Compressed data exceeded destination buffer bounds.
     */
    verr pack_BMode(
        VHRLE7bMemRegions &regions,
        uint8_t minRLE = 4,
        uint8_t maxRLE = 127)
    {
        // Check src region before processing
        if (!regions.src().size())
            return verror(VHRLE7BERR::errSrcMemorySize);

        // Check dst region before processing
        if (regions.dst().size() < sizeof(sthdr))
            return verror(VHRLE7BERR::errDestMemorySize);

        // Check pack parameters
        if (minRLE > maxRLE)
            return verror(VHRLE7BERR::errSettings);
        if (minRLE < 4 || minRLE > 127)
            return verror(VHRLE7BERR::errSettings);
        if (maxRLE < 4 || maxRLE > 127)
            return verror(VHRLE7BERR::errSettings);

        // Check align
        if (!regions.src().checkalign())
            return verror(VHRLE7BERR::errAlign);
        if (!regions.dst().checkalign())
            return verror(VHRLE7BERR::errAlign);

        // Setup writer
        if (vok != regions.dst().setpos(sizeof(sthdr)))
            return verror(VHRLE7BERR::errDestMemorySize);

        uint32_t spans_count = 0;
        uint32_t stdcnt = 0;

        // Main processing loop
        for (uint32_t i = 0; i < regions.src().size();)
        {
            uint32_t scnt = calcDubsCount(regions.src().ptr() + i, regions.src().size() - i);

            if (scnt >= minRLE)
            {
                // Force store STD spans if avail
                while (stdcnt)
                {
                    size_t wrcnt = (stdcnt > maxRLE) ? maxRLE : stdcnt;
                    if (vok != writestd(regions.dst(), i - stdcnt, wrcnt, regions.src().ptr() + (i - stdcnt)))
                        return verror(VHRLE7BERR::errWrite);
                    spans_count++;
                    stdcnt -= wrcnt;
                }

                // Store RLE spans
                while (scnt)
                {
                    size_t wrcnt = (scnt > maxRLE) ? maxRLE : scnt;
                    if (vok != writerle(regions.dst(), i, wrcnt, regions.src().ptr()[i]))
                        return verror(VHRLE7BERR::errWrite);
                    spans_count++;
                    scnt -= wrcnt;
                    i += wrcnt;
                }
            }
            else
            {
                stdcnt += scnt;
                i += scnt;

                // Store STD
                while (stdcnt >= maxRLE)
                {
                    if (vok != writestd(regions.dst(), i - stdcnt, maxRLE, regions.src().ptr() + (i - stdcnt)))
                        return verror(VHRLE7BERR::errWrite);
                    spans_count++;
                    stdcnt -= maxRLE;
                }

                // EOF ? (i++ already)
                if (i == regions.src().size())
                {
                    // Force store STD spans if avail
                    while (stdcnt)
                    {
                        size_t wrcnt = (stdcnt > maxRLE) ? maxRLE : stdcnt;
                        if (vok != writestd(regions.dst(), i - stdcnt, wrcnt, regions.src().ptr() + (i - stdcnt)))
                            return verror(VHRLE7BERR::errWrite);
                        spans_count++;
                        stdcnt -= wrcnt;
                    }
                }
            }
        }

        // Compute payload size
        uint32_t compressed_data_size = (regions.dst().size() - sizeof(sthdr)) - regions.dst().bytesleft();

        // Build a fully initialized header.
        sthdr hdr{};
        std::memcpy(hdr.pfx, get_hdrpfx(), sizeof(hdr.pfx));
        hdr.spans = spans_count;

        hdr.srcsize = regions.src().size();
        hdr.crc32src = VHRLE7bCRC32::calcBlockCRC32(regions.src().ptr(), hdr.srcsize);

        hdr.rlesize = compressed_data_size;
        hdr.crc32rle = VHRLE7bCRC32::calcBlockCRC32(regions.dst().ptr() + sizeof(sthdr), compressed_data_size);

        hdr.res1 = 0;
        hdr.res2 = 0;
        hdr.res3 = 0;
        hdr.ctype = contentTypeStd;

        // Copy header to destination buffer start
        std::memcpy(regions.dst().ptr(), &hdr, sizeof(sthdr));

        // Return result
        return vok;
    }

    /**
     * @brief Pack data using Stream Mode with random-access callbacks.
     *
     * The output is a standard B/S-Mode stream: a 32-byte sthdr header
     * (ctype = 0) followed by control bytes and payload bytes.
     *
     * The source callback is used in two passes:
     * 1. measure the source, count spans, compute the source CRC and the
     *    compressed-payload CRC;
     * 2. write the header and the compressed payload.
     *
     * Therefore rbyte() must support random access by position and must
     * return false when the requested position is past the end of the source.
     * The source must be stable between the two passes. A one-shot sequential
     * stream must be buffered by the caller.
     *
     * @param rbyte Source read callback.
     * @param wbyte Destination write callback.
     * @param minRLE Minimum repeating sequence length (4..127).
     * @param maxRLE Maximum chunk length (4..127).
     * @return Status::vok on success, or an appropriate Status error code.
     */
    verr pack_SMode(
        CallbackFunc_VHLIBRLE7B_IDATA rbyte,
        CallbackFunc_VHLIBRLE7B_ODATA wbyte,
        uint8_t minRLE = 4,
        uint8_t maxRLE = 127)
    {
        if (!rbyte || !wbyte)
            return verror(VHRLE7BERR::errInvalidCallback);

        if (minRLE < 4 || minRLE > 127 || maxRLE < 4 || maxRLE > 127 || minRLE > maxRLE)
            return verror(VHRLE7BERR::errSettings);

        uint64_t srcsize64 = 0;
        uint64_t rlesize64 = 0;
        uint32_t spans = 0;
        uint32_t crc_src = VHRLE7bCRC32::DEF_POLY_VAL;
        uint32_t crc_rle = VHRLE7bCRC32::DEF_POLY_VAL;
        size_t wpos = 0;

        // The same chunking logic is used for measurement and for writing.
        auto processPass = [&](bool write_pass, sthdr *phdr) -> verr
        {
            size_t pos = 0;

            for (;;)
            {
                uint8_t first = 0;
                if (!rbyte(&first, pos))
                    break;

                size_t run = countRunAt(rbyte, pos, 127);

                if (run >= minRLE)
                {
                    uint8_t cnt = static_cast<uint8_t>(
                        (run > maxRLE) ? maxRLE : run);
                    uint8_t sym = first;

                    if (write_pass)
                    {
                        if (!wbyte(static_cast<uint8_t>(0x80 | cnt), wpos++, phdr))
                            return verror(VHRLE7BERR::errWrite);
                        if (!wbyte(sym, wpos++, phdr))
                            return verror(VHRLE7BERR::errWrite);
                    }
                    else
                    {
                        crc_rle = VHRLE7bCRC32::calcStep(
                            crc_rle, static_cast<uint8_t>(0x80 | cnt));
                        crc_rle = VHRLE7bCRC32::calcStep(crc_rle, sym);
                        rlesize64 += 2;

                        for (uint8_t i = 0; i < cnt; ++i)
                            crc_src = VHRLE7bCRC32::calcStep(crc_src, sym);
                        srcsize64 += cnt;

                        if (spans == 0xFFFFFFFFu)
                            return verror(VHRLE7BERR::errSrcMemorySize);
                        ++spans;
                    }

                    pos += cnt;
                }
                else
                {
                    uint8_t stdbuf[127];
                    uint8_t stdcnt = 0;

                    while (stdcnt < maxRLE)
                    {
                        uint8_t b = 0;
                        if (!rbyte(&b, pos))
                            break;

                        size_t next_run = countRunAt(rbyte, pos, 127);
                        if (next_run >= minRLE)
                            break;

                        stdbuf[stdcnt++] = b;
                        ++pos;
                    }

                    // Defensive fallback; normally unreachable.
                    if (stdcnt == 0)
                    {
                        uint8_t b = 0;
                        if (!rbyte(&b, pos))
                            break;
                        stdbuf[stdcnt++] = b;
                        ++pos;
                    }

                    if (write_pass)
                    {
                        if (!wbyte(stdcnt, wpos++, phdr))
                            return verror(VHRLE7BERR::errWrite);

                        for (uint8_t i = 0; i < stdcnt; ++i)
                            if (!wbyte(stdbuf[i], wpos++, phdr))
                                return verror(VHRLE7BERR::errWrite);
                    }
                    else
                    {
                        crc_rle = VHRLE7bCRC32::calcStep(crc_rle, stdcnt);
                        rlesize64 += static_cast<uint64_t>(1) + stdcnt;

                        for (uint8_t i = 0; i < stdcnt; ++i)
                        {
                            crc_rle = VHRLE7bCRC32::calcStep(crc_rle, stdbuf[i]);
                            crc_src = VHRLE7bCRC32::calcStep(crc_src, stdbuf[i]);
                        }
                        srcsize64 += stdcnt;

                        if (spans == 0xFFFFFFFFu)
                            return verror(VHRLE7BERR::errSrcMemorySize);
                        ++spans;
                    }
                }

                if (!write_pass &&
                    (srcsize64 > 0xFFFFFFFFULL || rlesize64 > 0xFFFFFFFFULL))
                    return verror(VHRLE7BERR::errSrcMemorySize);
            }

            return vok;
        };

        verr err = processPass(false, nullptr);
        if (err != vok)
            return err;

        if (srcsize64 == 0 || spans == 0 || rlesize64 > 0xFFFFFFFFULL)
            return verror(VHRLE7BERR::errSrcMemorySize);

        sthdr hdr{};
        std::memcpy(hdr.pfx, get_hdrpfx(), sizeof(hdr.pfx));
        hdr.spans = spans;
        hdr.crc32src = ~crc_src;
        hdr.srcsize = static_cast<uint32_t>(srcsize64);
        hdr.crc32rle = ~crc_rle;
        hdr.rlesize = static_cast<uint32_t>(rlesize64);
        hdr.res1 = 0;
        hdr.res2 = 0;
        hdr.res3 = 0;
        hdr.ctype = contentTypeStd;

        const uint8_t *hdrbytes = reinterpret_cast<const uint8_t *>(&hdr);
        for (size_t i = 0; i < sizeof(sthdr); ++i)
        {
            if (!wbyte(hdrbytes[i], wpos++, &hdr))
                return verror(VHRLE7BERR::errWrite);
        }

        err = processPass(true, &hdr);
        if (err != vok)
            return err;

        // The source must be stable between the two passes.
        if (wpos != sizeof(sthdr) + static_cast<size_t>(rlesize64))
            return verror(VHRLE7BERR::errWrite);

        return vok;
    }

    /**
     * @brief Pack data using D-Mode (Dual Stream Mode), format variant A.
     *
     * The control stream starts with a 32-byte sthdr header (ctype = 1),
     * followed by control bytes and RLE symbols. The data stream contains only
     * literal bytes from STD chunks and has no header.
     *
     * Control byte format: bit7 = chunk type (0 = STD, 1 = RLE),
     * bits6-0 = chunk length.
     *
     * @param srcptr Pointer to the raw input data buffer.
     * @param srcsize Size of the source data in bytes (must be non-zero).
     * @param ctrlstreambuf Destination buffer for the control stream.
     * @param ctrlstreamsize Total capacity of the control stream buffer.
     * @param datastreambuf Destination buffer for the data stream. May be
     *        nullptr when datastreamsize is zero and the input contains no
     *        STD chunks.
     * @param datastreamsize Total capacity of the data stream buffer.
     * @param minRLE Minimum repeating sequence length (4..127).
     * @param maxRLE Maximum chunk length (4..127).
     * @param ctrl_used Optional output: actual control stream size including
     *        the header.
     * @param data_used Optional output: actual data stream size.
     * @return Status::vok on success, or an appropriate Status error code.
     */
    verr pack_DMode(
        const uint8_t *srcptr,
        uint32_t srcsize,
        uint8_t *ctrlstreambuf,
        uint32_t ctrlstreamsize,
        uint8_t *datastreambuf,
        uint32_t datastreamsize,
        uint8_t minRLE = 4,
        uint8_t maxRLE = 127,
        uint32_t *ctrl_used = nullptr,
        uint32_t *data_used = nullptr)
    {
        if (ctrl_used)
            *ctrl_used = 0;
        if (data_used)
            *data_used = 0;

        // Validate parameters
        if (!srcptr || srcsize == 0)
            return verror(VHRLE7BERR::errSrcMemorySize);

        if (!ctrlstreambuf || ctrlstreamsize < sizeof(sthdr))
            return verror(VHRLE7BERR::errDestMemorySize);

        if (!datastreambuf && datastreamsize != 0)
            return verror(VHRLE7BERR::errDestMemorySize);

        if (minRLE < 4 || minRLE > 127 || maxRLE < 4 || maxRLE > 127 || minRLE > maxRLE)
            return verror(VHRLE7BERR::errSettings);

        // Reserve the header area; the control payload starts after it.
        VHRLE7bMemRegion ctrlmem(ctrlstreambuf, ctrlstreamsize);
        VHRLE7bMemRegion datamem(datastreambuf, datastreamsize);
        if (vok != ctrlmem.setpos(sizeof(sthdr)))
            return verror(VHRLE7BERR::errDestMemorySize);

        uint32_t total_spans = 0;
        uint32_t i = 0;

        while (i < srcsize)
        {
            uint32_t run = static_cast<uint32_t>(calcDubsCount(srcptr + i, srcsize - i));
            if (run > 127)
                run = 127;

            if (run >= minRLE)
            {
                uint32_t chunk_len = (run > maxRLE) ? maxRLE : run;
                if (vok != writeDModeRLEChunk(ctrlmem,
                                              static_cast<uint8_t>(chunk_len),
                                              srcptr[i]))
                    return verror(VHRLE7BERR::errDestMemorySize);

                ++total_spans;
                i += chunk_len;
            }
            else
            {
                // Collect literals until the next RLE run or maxRLE.
                uint8_t stdbuf[127];
                uint8_t stdcnt = 0;

                while (i < srcsize && stdcnt < maxRLE)
                {
                    uint32_t next_run = static_cast<uint32_t>(
                        calcDubsCount(srcptr + i, srcsize - i));
                    if (next_run > 127)
                        next_run = 127;
                    if (next_run >= minRLE)
                        break;

                    stdbuf[stdcnt++] = srcptr[i++];
                }

                // Defensive fallback; normally unreachable because the outer
                // run is below minRLE.
                if (stdcnt == 0)
                    stdbuf[stdcnt++] = srcptr[i++];

                if (vok != writeDModeSTDChunk(ctrlmem, datamem, stdbuf, stdcnt))
                    return verror(VHRLE7BERR::errDestMemorySize);

                ++total_spans;
            }
        }

        uint32_t ctrl_payload = static_cast<uint32_t>(
            ctrlmem.getpos() - sizeof(sthdr));
        uint32_t data_payload = static_cast<uint32_t>(datamem.getpos());

        sthdr hdr{};
        std::memcpy(hdr.pfx, get_hdrpfx(), sizeof(hdr.pfx));
        hdr.spans = total_spans;
        hdr.crc32src = VHRLE7bCRC32::calcBlockCRC32(srcptr, srcsize);
        hdr.srcsize = srcsize;
        hdr.crc32rle = VHRLE7bCRC32::calcBlockCRC32(
            ctrlstreambuf + sizeof(sthdr), ctrl_payload);
        hdr.rlesize = ctrl_payload;
        hdr.res1 = 0;
        hdr.res2 = 0;
        hdr.res3 = 0;
        hdr.ctype = contentTypeControl;

        std::memcpy(ctrlstreambuf, &hdr, sizeof(sthdr));

        if (ctrl_used)
            *ctrl_used = static_cast<uint32_t>(sizeof(sthdr)) + ctrl_payload;
        if (data_used)
            *data_used = data_payload;

        return vok;
    }

    /**
     * @brief Validates a compressed VHRLE7b data block structure and integrity.
     * @param ptrrle Pointer to the input compressed block (including header).
     * @param rleblksize Total size of the compressed block in bytes.
     * @return Status::vok if valid, error code otherwise.
     */
    verr checkRLE(uint8_t *ptrrle, const uint32_t rleblksize)
    {
        VHRLE7bMemRegion mem(ptrrle, rleblksize);
        return checkRLE_BMode(mem);
    }

    /**
     * @brief Validates a compressed VHRLE7b data block structure and integrity.
     * @param ptrrle Pointer to the input compressed block (including header).
     * @param rleblksize Total size of the compressed block in bytes.
     * @return Status::vok if valid, error code otherwise
     *          (errAlign, errSrcMemorySize, errSrcVersion, errSrcInvalid, errCRC).
     */
    verr checkRLE_BMode(VHRLE7bMemRegion &mem)
    {
        if (!mem.checkalign())
            return verror(VHRLE7BERR::errAlign);

        // Check limit
        if (mem.size() < sizeof(sthdr))
            return verror(VHRLE7BERR::errSrcMemorySize);

        const VHRLE7b::sthdr *phdr = (VHRLE7b::sthdr *)mem.ptr();

        if (isValidHeader(phdr, contentTypeStd) != vok)
            return verror(VHRLE7BERR::errRLEInvalidHeader);

        // Check rlesrc size
        if (mem.size() - sizeof(sthdr) != phdr->rlesize)
            return verror(VHRLE7BERR::errSrcMemorySize);

        // Check CRC
        uint32_t crcrle = VHRLE7bCRC32::calcBlockCRC32(mem.ptr() + sizeof(sthdr), phdr->rlesize);
        if (crcrle != phdr->crc32rle)
            return verror(VHRLE7BERR::errCRC);

        return vok;
    }

    /**
     * @brief Check RLE stream integrity / CRC of RLE data block without header
     * @param streams VHRLE7bStreams reference for stream operations
     * @param phdr Pointer to header structure for validation
     * @return Status::vok if valid, or appropriate error code otherwise
     */
    verr checkRLE_SMode(VHRLE7bStreams &streams, sthdr *phdr)
    {
        uint32_t crc_rle;
        if (!calcCRC32_SIn(streams, sizeof(sthdr), phdr->rlesize, &crc_rle))
            return verror(VHRLE7BERR::errRLESourceInvalid);

        if (crc_rle != phdr->crc32rle)
            return verror(VHRLE7BERR::errInvalidRLESource);

        return vok;
    }

    /**
     * @brief Decompresses a VHRLE7b encoded data in Block mode API and validates CRC32 checksums.
     * @param ptrsrc Pointer to the source compressed data block.
     * @param rlesize Size of the source compressed data block in bytes.
     * @param ptrdst Pointer to the destination output buffer.
     * @param dstsize Maximum capacity of the destination buffer in bytes.
     * @return Status::vok on success, or appropriate Status error code on failure.
     */
    verr unpack(
        uint8_t *pRLEbin,
        uint32_t rlesize,
        uint8_t *pBINout,
        uint32_t dstsize)
    {
        VHRLE7bMemRegion inpmem(pRLEbin, rlesize);
        VHRLE7bMemRegion outmem(pBINout, dstsize);
        VHRLE7bMemRegions memregions(inpmem, outmem);
        return unpack_BMode(memregions);
    }

    /**
     * @brief Decompress RLE block / `memory block` mode
     * @param mem VHRLE7bMemRegions reference for source/destination buffers
     * @param checkrle Check RLE source block before decompression (default: true)
     * @param checkdst Check destination CRC32 after decompression (default: true)
     * @return Status::vok on success, or appropriate error code on failure
     */
    verr unpack_BMode(VHRLE7bMemRegions &mem, bool checkrle = true, bool checkdst = true)
    {
        // Check alignment
        if (vok != checkBlockRegions(mem))
            return verror(VHRLE7BERR::errBlockModeParams);

        const sthdr *phdr = ptrhdr(mem.src().ptr());

        if (isValidHeader(phdr, contentTypeStd) != vok)
            return verror(VHRLE7BERR::errRLEInvalidHeader);

        // Check RLE source block size
        if (mem.src().size() - sizeof(sthdr) != phdr->rlesize)
            return verror(VHRLE7BERR::errSrcInvalid);

        // Not enough output buffer space for decompressed data
        if (mem.dst().size() < phdr->srcsize)
            return verror(VHRLE7BERR::errDestMemorySize);

        // Check RLE CRC
        if (checkrle)
        {
            uint32_t crcrle = VHRLE7bCRC32::calcBlockCRC32(mem.src().ptr() + sizeof(sthdr), phdr->rlesize);
            if (crcrle != phdr->crc32rle)
                return verror(VHRLE7BERR::errRLECRC);
        }

        // Set reader pos
        if (vok != mem.src().setpos(sizeof(sthdr)))
            return verror(VHRLE7BERR::errSrcMemorySize);

        uint32_t spanscnt = phdr->spans;

        while (spanscnt--)
        {
            uint8_t cbyte;
            if (vok != mem.src().readByte(&cbyte))
                return verror(VHRLE7BERR::errRLESourceInvalid);

            uint8_t cnt = cbyte & 0x7F;
            if (cnt == 0)
                return verror(VHRLE7BERR::errInternal);

            ChunkType ctype = (ChunkType)(cbyte >> 7);

            if (ctype == chunkRLE)
            {
                if (vok != unpack_RLEChunk_BMode(mem, cnt))
                    return verror(VHRLE7BERR::errIOSource);
            }
            else
            {
                if (vok != unpack_STDChunk_BMode(mem, cnt))
                    return verror(VHRLE7BERR::errIODestination);
            }
        }

        // Verify uncompressed byte count matches header
        if (mem.dst().getpos() != phdr->srcsize)
            return verror(VHRLE7BERR::errInternal);

        // Check CRC32 of unpacked region
        if (checkdst)
        {
            uint32_t crc = VHRLE7bCRC32::calcBlockCRC32(mem.dst().ptr(), phdr->srcsize);
            if (crc != phdr->crc32src)
                return verror(VHRLE7BERR::errDSTCRC);
        }

        return vok;
    }

    /**
     * @brief Unpack RLE data array in `Stream Mode`
     * @param streams VHRLE7bStreams reference for stream operations.
     * @param checkrle Check RLE source block before unpacking (default: true)
     * @param checkdst Check destination CRC32 after unpacking (default: true)
     * @return Status::vok on success, or appropriate error code on failure
     */
    verr unpack_SMode(VHRLE7bStreams &streams, bool checkrle = true, bool checkdst = true)
    {
        // Callbacks initialized ?
        if (!streams.isInitialized())
            return verror(VHRLE7BERR::errInvalidCallback);

        //
        sthdr hdr{};

        // Extract header
        if (readHeader_SMode(streams, &hdr) != vok)
            return verror(VHRLE7BERR::errRLESourceInvalid);

        // Check RLE source block first
        if (checkrle)
        {
            if (checkRLE_SMode(streams, &hdr) != vok)
                return verror(VHRLE7BERR::errCheckFailed);
        }

        // Setup Input stream
        streams.ResetRdCRC();
        streams.EnableRdCRC(false);
        streams.SetRStreamPos(sizeof(sthdr));

        // Setup Output stream
        streams.ResetWrCRC();
        streams.EnableWrCRC(checkdst);
        streams.SetWStreamPos(0);

        uint32_t spanscnt = hdr.spans;

        while (spanscnt--)
        {
            uint8_t cbyte;
            if (!streams.readbyte(&cbyte))
                return verror(VHRLE7BERR::errRLESourceInvalid);

            uint8_t cnt = cbyte & 0x7F;
            if (cnt == 0)
                return VHRLE7BERR::errInternal;

            ChunkType ctype = (ChunkType)(cbyte >> 7);

            if (ctype == chunkRLE)
            {
                if (vok != unpack_RLEChunk_SMode(streams, &hdr, cnt))
                    return verror(VHRLE7BERR::errWriteError);
            }
            else
            {
                if (vok != unpack_STDChunk_SMode(streams, &hdr, cnt))
                    return verror(VHRLE7BERR::errWriteError);
            }
        }

        if (streams.GetRStreamPos() != (hdr.rlesize + sizeof(sthdr)))
            return verror(VHRLE7BERR::errUnpackProcessFailed);

        if (streams.GetWStreamPos() != hdr.srcsize)
            return verror(VHRLE7BERR::errUnpackProcessFailed);

        // CRC Check
        if (checkdst)
            if (!streams.CheckWrCRC(hdr.crc32src))
                return verror(VHRLE7BERR::errCRC);

        return vok;
    }

    /**
     * @brief Get pointer to header structure from compressed block
     * @param pbin Pointer to compressed data block
     * @return Pointer to sthdr structure
     */
    const sthdr *ptrhdr(const uint8_t *pbin)
    {
        const sthdr *phdr = (const sthdr *)pbin;
        return phdr;
    }

    /**
     * @brief Validate a VHRLE7b header (v0.1.0 and v0.1.1 compatible).
     *
     * @param phdr Pointer to the header structure.
     * @param expectedCType Expected content type. Use 0xFF to accept any valid
     *        content type (0, 1 or 2).
     * @return Status::vok if valid, or an appropriate Status error code:
     *         - errSrcInvalid: null header, bad magic, zero spans or zero size.
     *         - errReservedFieldsCheck: res1..res3 are not zero.
     *         - errInvalidCTypeField: ctype is outside [0, 2].
     *         - errCTypeUnsupported: ctype differs from expectedCType.
     */
    verr isValidHeader(const sthdr *phdr, uint8_t expectedCType = 0xFF) const
    {
        if (!phdr)
            return verror(VHRLE7BERR::errSrcInvalid);

        // Check magic prefix.
        for (size_t i = 0; i < sizeof(sthdr::pfx); i++)
            if (phdr->pfx[i] != get_hdrpfx()[i])
                return verror(VHRLE7BERR::errSrcInvalid);

        // Reserved bytes must always be zero.
        if (phdr->res1 != 0 || phdr->res2 != 0 || phdr->res3 != 0)
            return verror(VHRLE7BERR::errReservedFieldsCheck);

        // Only content types 0, 1 and 2 are defined.
        if (phdr->ctype > contentTypeData)
            return verror(VHRLE7BERR::errInvalidCTypeField);

        // Enforce the expected mode when requested.
        if (expectedCType != 0xFF && phdr->ctype != expectedCType)
            return verror(VHRLE7BERR::errCTypeUnsupported);

        // Empty streams are not supported.
        if (!phdr->spans || !phdr->srcsize)
            return verror(VHRLE7BERR::errSrcInvalid);

        return vok;
    }

    /**
     * @brief Validate a v0.1.1 header and return its content type.
     * @param phdr Pointer to the header structure.
     * @param currentCType Output: actual content type (0, 1 or 2).
     * @return Status::vok if valid, or an appropriate Status error code.
     */
    verr isValidHeader_v011(const sthdr *phdr, uint8_t &currentCType) const
    {
        verr err = isValidHeader(phdr);
        if (err != vok)
            return err;

        currentCType = phdr->ctype;
        return vok;
    }

    /**
     * @brief Unpack data from two D-Mode streams, format variant A.
     *
     * The control stream contains a 32-byte sthdr header (ctype = 1) followed
     * by control bytes and RLE symbols. The data stream contains only literal
     * bytes from STD chunks and has no header.
     *
     * @param ctrlstream Pointer to the control stream (including header).
     * @param ctrlstreamsize Size of the control stream in bytes.
     * @param datastream Pointer to the raw data stream. May be nullptr when
     *        datastreamsize is zero.
     * @param datastreamsize Size of the data stream in bytes.
     * @param dstptr Destination buffer for reconstructed data.
     * @param destsize Capacity of the destination buffer.
     * @param checkrle Verify the control payload CRC (default: true).
     * @param checkdst Verify the reconstructed output CRC (default: true).
     * @return Status::vok on success, or an appropriate Status error code.
     */
    verr unpack_DMode(
        const uint8_t *ctrlstream,
        uint32_t ctrlstreamsize,
        const uint8_t *datastream,
        uint32_t datastreamsize,
        uint8_t *dstptr,
        uint32_t destsize,
        bool checkrle = true,
        bool checkdst = true)
    {
        if (!ctrlstream)
            return verror(VHRLE7BERR::errSrcMemorySize);

        if (!dstptr || destsize == 0)
            return verror(VHRLE7BERR::errDestMemorySize);

        if (ctrlstreamsize < sizeof(sthdr))
            return verror(VHRLE7BERR::errSrcMemorySize);

        if (!datastream && datastreamsize != 0)
            return verror(VHRLE7BERR::errSrcMemorySize);

        const sthdr *phdr = reinterpret_cast<const sthdr *>(ctrlstream);
        verr hdrerr = isValidHeader(phdr, contentTypeControl);
        if (hdrerr != vok)
            return hdrerr;

        if (phdr->srcsize == 0)
            return verror(VHRLE7BERR::errSrcInvalid);

        if (phdr->rlesize != ctrlstreamsize - sizeof(sthdr))
            return verror(VHRLE7BERR::errSrcMemorySize);

        if (destsize < phdr->srcsize)
            return verror(VHRLE7BERR::errDestMemorySize);

        if (checkrle)
        {
            uint32_t crc_ctrl = VHRLE7bCRC32::calcBlockCRC32(
                ctrlstream + sizeof(sthdr), phdr->rlesize);
            if (crc_ctrl != phdr->crc32rle)
                return verror(VHRLE7BERR::errRLECRC);
        }

        VHRLE7bMemRegion ctrlmem(const_cast<uint8_t *>(ctrlstream), ctrlstreamsize);
        VHRLE7bMemRegion datamem(const_cast<uint8_t *>(datastream), datastreamsize);
        VHRLE7bMemRegion outmem(dstptr, destsize);

        if (vok != ctrlmem.setpos(sizeof(sthdr)))
            return verror(VHRLE7BERR::errSrcMemorySize);

        if (vok != datamem.setpos(0))
            return verror(VHRLE7BERR::errSrcMemorySize);

        uint32_t written = 0;

        for (uint32_t s = 0; s < phdr->spans; ++s)
        {
            uint8_t ctrl_byte = 0;
            if (vok != ctrlmem.readByte(&ctrl_byte))
                return verror(VHRLE7BERR::errControlStreamEmpty);

            bool is_rle = (ctrl_byte & 0x80) != 0;
            uint8_t count = static_cast<uint8_t>(ctrl_byte & 0x7F);

            if (count == 0)
                return verror(VHRLE7BERR::errDModeInvalidFormat);

            if (count > phdr->srcsize - written)
                return verror(VHRLE7BERR::errStreamSyncLost);

            if (is_rle)
            {
                uint8_t symbol = 0;
                if (vok != ctrlmem.readByte(&symbol))
                    return verror(VHRLE7BERR::errControlStreamEmpty);

                for (uint8_t i = 0; i < count; ++i)
                {
                    if (vok != outmem.writebyte(symbol))
                        return verror(VHRLE7BERR::errDestMemorySize);
                }
            }
            else
            {
                for (uint8_t i = 0; i < count; ++i)
                {
                    uint8_t literal = 0;
                    if (vok != datamem.readByte(&literal))
                        return verror(VHRLE7BERR::errDataStreamEmpty);

                    if (vok != outmem.writebyte(literal))
                        return verror(VHRLE7BERR::errDestMemorySize);
                }
            }

            written += count;
        }

        if (written != phdr->srcsize)
            return verror(VHRLE7BERR::errStreamSyncLost);

        if (ctrlmem.getpos() != ctrlstreamsize)
            return verror(VHRLE7BERR::errStreamSyncLost);

        if (datamem.getpos() != datastreamsize)
            return verror(VHRLE7BERR::errStreamSyncLost);

        if (checkdst)
        {
            uint32_t crc_dst = VHRLE7bCRC32::calcBlockCRC32(dstptr, phdr->srcsize);
            if (crc_dst != phdr->crc32src)
                return verror(VHRLE7BERR::errDSTCRC);
        }

        return vok;
    }

private:
    /**
     *
     */
    static const uint8_t *get_hdrpfx()
    {
        static const uint8_t pfx[8] = {'V', 'H', 'R', 'L', 'E', '7', 'b', ' '};
        return pfx;
    }

    /**
     * @brief Count a run of identical bytes through a random-access callback.
     * @param rbyte Source read callback.
     * @param pos Start position in the source.
     * @param maxlen Maximum number of bytes to inspect.
     * @return Run length: 0 at EOF, otherwise 1..maxlen.
     */
    size_t countRunAt(CallbackFunc_VHLIBRLE7B_IDATA rbyte,
                      size_t pos,
                      size_t maxlen) const
    {
        uint8_t sym = 0;
        if (!rbyte(&sym, pos))
            return 0;

        size_t cnt = 1;
        while (cnt < maxlen)
        {
            uint8_t b = 0;
            if (!rbyte(&b, pos + cnt))
                break;
            if (b != sym)
                break;
            ++cnt;
        }
        return cnt;
    }

    /**
     * @brief Calculate duplicate count starting from pointer
     * @param ptr Pointer to the start of the byte sequence
     * @param sz Size of the sequence in bytes (type: size_t)
     * @return Number of consecutive identical bytes
     */
    size_t calcDubsCount(const uint8_t *ptr, size_t sz)
    {
        if (sz < 2)
            return sz;
        size_t cnt = 1;
        uint8_t sym = *ptr;
        for (size_t i = 1; i < sz; i++)
        {
            if (ptr[i] == sym)
                cnt++;
            else
                break;
        }
        return cnt;
    }

    /**
     * @brief Validate block mode parameters (alignment and size)
     * @param sblk stblockmode reference for source/destination buffers
     * @return Status::vok if valid, or appropriate Status error code
     */
    verr checkBlockRegions(const VHRLE7bMemRegions &regions)
    {
        if (regions.src().size() < sizeof(sthdr))
            return verror(VHRLE7BERR::errRLESourceInvalid);

        if (!regions.src().checkalign())
            return verror(VHRLE7BERR::errAlign);

        if (!regions.dst().checkalign())
            return verror(VHRLE7BERR::errAlign);

        return vok;
    }

    /**
     * @brief Calculate CRC32 checksum for stream data
     * @param streams VHRLE7bStreams reference for stream operations
     * @param startoffs Start offset in stream for CRC calculation
     * @param bytescount Number of bytes to calculate CRC for
     * @param pdst Pointer to output buffer for CRC value
     * @param crc Initial CRC value (default: 0xFFFFFFFF)
     * @return true on success, false otherwise
     */
    bool calcCRC32_SIn(
        VHRLE7bStreams &streams,
        size_t startoffs,
        size_t bytescount,
        uint32_t *pdst,
        uint32_t crc = 0xFFFFFFFF)
    {
        streams.SetRStreamPos(startoffs);

        for (size_t i = 0; i < bytescount; i++)
        {
            uint8_t data;
            if (!streams.readbyte(&data))
                return false;

            crc ^= data;
            for (int i = 0; i < 8; i++)
                crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
        }

        *pdst = ~crc;
        return true;
    }

    // -----------------------------
    //  DMode I/O
    // -----------------------------

    /**
     * @brief Write one RLE chunk to the D-Mode control stream.
     * @param ctrlmem Control stream memory region.
     * @param cnt Repeat count (1..127).
     * @param sym Repeated symbol.
     * @return Status::vok on success, or an appropriate error code.
     */
    verr writeDModeRLEChunk(VHRLE7bMemRegion &ctrlmem, uint8_t cnt, uint8_t sym)
    {
#if defined(DEBUG_VHRLE7B)
        printf("DMode RLE chunk: count=%d, symbol=0x%02X\n", cnt, sym);
#endif
        if (vok != ctrlmem.writebyte(static_cast<uint8_t>(0x80 | cnt)))
            return verror(VHRLE7BERR::errDestMemorySize);

        if (vok != ctrlmem.writebyte(sym))
            return verror(VHRLE7BERR::errDestMemorySize);

        return vok;
    }

    /**
     * @brief Write one STD chunk to the D-Mode control and data streams.
     * @param ctrlmem Control stream memory region.
     * @param datamem Data stream memory region.
     * @param data Literal bytes to write.
     * @param cnt Number of literal bytes (1..127).
     * @return Status::vok on success, or an appropriate error code.
     */
    verr writeDModeSTDChunk(VHRLE7bMemRegion &ctrlmem,
                            VHRLE7bMemRegion &datamem,
                            const uint8_t *data,
                            uint8_t cnt)
    {
#if defined(DEBUG_VHRLE7B)
        printf("DMode STD chunk: count=%d\n", cnt);
#endif
        if (vok != ctrlmem.writebyte(cnt))
            return verror(VHRLE7BERR::errDestMemorySize);

        for (uint8_t i = 0; i < cnt; ++i)
        {
            if (vok != datamem.writebyte(data[i]))
                return verror(VHRLE7BERR::errDestMemorySize);
        }

        return vok;
    }

    // -----------------------------
    //  BMode I/O
    // -----------------------------

    /**
     * RLE span writer
     */
    verr writerle(VHRLE7bMemRegion &mem, size_t pos, uint8_t cnt, uint8_t sym)
    {
        (void)pos;
#if defined(DEBUG_VHRLE7B)
        printf("Write RLE @ %d  `%d`x%d\n", (int)pos, sym, (int)cnt);
#endif
        if (vok != mem.writebyte(0x80 | cnt))
            return verror(VHRLE7BERR::errIODestination);

        if (vok != mem.writebyte(sym))
            return verror(VHRLE7BERR::errIODestination);

        return vok;
    };

    /**
     * Literal (STD) span writer
     */
    verr writestd(VHRLE7bMemRegion &mem, size_t pos, uint8_t cnt, const uint8_t *pbin)
    {
        (void)pos;
#if defined(DEBUG_VHRLE7B)
        printf("Write STD @ %d x%d :", (int)pos, (int)cnt);
#endif
        if (vok != mem.writebyte(cnt))
            return verror(VHRLE7BERR::errIODestination);

        for (uint8_t i = 0; i < cnt; i++)
        {
#if defined(DEBUG_VHRLE7B)
            printf(" %d", pbin[i]);
#endif
            if (vok != mem.writebyte(pbin[i]))
                return verror(VHRLE7BERR::errIODestination);
        }

#if defined(DEBUG_VHRLE7B)
        printf("\n");
#endif
        return vok;
    };

    /**
     * @brief Unpack RLE chunk with count `cnt` into destination buffer
     * @param mem VHRLE7bMemRegions reference for source/destination buffers
     * @param cnt Number of bytes to copy from the RLE symbol
     * @return Status::vok on success, or appropriate error code on failure
     */
    verr unpack_RLEChunk_BMode(VHRLE7bMemRegions &mem, uint8_t cnt)
    {
        showline_RLE_cnt(cnt);

        uint8_t sym;
        if (vok != mem.src().readByte(&sym))
            return verror(VHRLE7BERR::errRLESourceInvalid);

        // Enough in writer ?
        if (mem.dst().bytesleft() < cnt)
            return verror(VHRLE7BERR::errDestMemorySize);

        // Write sequence
        for (uint8_t i = 0; i < cnt; i++)
        {
            mem.dst().writebyte(sym);
        }

        return vok;
    }

    /**
     * @brief Unpack STD (Literal) chunk with count `cnt` into destination buffer
     * @param blk stblockmode reference for source/destination buffers
     * @param cnt Number of bytes to copy from source directly
     * @return Status::vok on success, or appropriate error code on failure
     */
    verr unpack_STDChunk_BMode(VHRLE7bMemRegions &mem, uint8_t cnt)
    {
        showline_STD_cnt(cnt);

        // Enough in reader ?
        if (mem.src().bytesleft() < cnt)
            return verror(VHRLE7BERR::errSrcMemorySize);

        // Enough in writer ?
        if (mem.dst().bytesleft() < cnt)
            return verror(VHRLE7BERR::errDestMemorySize);

        uint8_t sym;

        // Unpack STD chunk
        for (uint8_t i = 0; i < cnt; i++)
        {
            if (vok != mem.src().readByte(&sym))
                return verror(VHRLE7BERR::errSrcMemorySize);

            if (vok != mem.dst().writebyte(sym))
                return verror(VHRLE7BERR::errDestMemorySize);
        }

        return vok;
    }

    // ------------------------------------------------------
    // *** SMode I/O API for Byte-Reading streams / 0.0.5 ***
    // ------------------------------------------------------

    /**
     * @brief Read header structure from VHRLE7b stream
     * @param streams VHRLE7bStreams reference for stream operations
     * @param phdr Pointer to header structure for output
     * @return Status::vok on success, or appropriate Status error code
     */
    verr readHeader_SMode(VHRLE7bStreams &streams, sthdr *phdr)
    {
        streams.SetRStreamPos(0);

        for (size_t i = 0; i < sizeof(sthdr); i++)
        {
            bool rd = streams.readbyte(((uint8_t *)phdr) + i);
            if (!rd)
                return verror(VHRLE7BERR::errRLEInvalidHeader);
        }

        if (isValidHeader(phdr, contentTypeStd) != vok)
            return verror(VHRLE7BERR::errRLEInvalidHeader);

        return vok;
    }

    /**
     * @brief Unpack RLE chunk with count `cnt` into destination buffer
     * @param streams VHRLE7bStreams reference for stream operations
     * @param phdr Pointer to header structure
     * @param cnt Number of bytes to copy from the RLE symbol
     * @return Status::vok on success, or appropriate Status error code
     */
    verr unpack_RLEChunk_SMode(VHRLE7bStreams &streams, sthdr *phdr, uint8_t cnt)
    {
        uint8_t sym;

        showline_RLE_cnt(cnt);

        if (!streams.readbyte(&sym))
            return verror(VHRLE7BERR::errRLESourceInvalid);

        for (uint8_t i = 0; i < cnt; i++)
        {
            if (!streams.writebyte(sym, phdr))
                return verror(VHRLE7BERR::errWriteError);
        }

        return vok;
    }

    /**
     * @brief Unpack STD (Literal) chunk with count `cnt` into destination buffer
     * @param streams VHRLE7bStreams reference for stream operations
     * @param phdr Pointer to header structure
     * @param cnt Number of bytes to copy from source directly
     * @return Status::vok on success, or appropriate Status error code
     */
    verr unpack_STDChunk_SMode(VHRLE7bStreams &streams, sthdr *phdr, uint8_t cnt)
    {
        uint8_t sym;

        showline_STD_cnt(cnt);

        for (uint8_t i = 0; i < cnt; i++)
        {
            if (!streams.readbyte(&sym))
                return verror(VHRLE7BERR::errRLESourceInvalid);

            if (!streams.writebyte(sym, phdr))
                return verror(VHRLE7BERR::errWriteError);
        }

        return vok;
    }

    // -----------------------------
    // DBG
    // -----------------------------

    /**
     * @brief Debug: Print RLE count to console
     * @param cnt Number of bytes in RLE chunk
     */
    void showline_RLE_cnt(uint8_t cnt)
    {
        (void)cnt;
#if defined(DEBUG_VHRLE7B)
        printf("RLE %d\n", cnt);
#endif
    }

    /**
     * @brief Debug: Print STD count to console
     * @param cnt Number of bytes in RLE chunk
     */
    void showline_STD_cnt(uint8_t cnt)
    {
        (void)cnt;
#if defined(DEBUG_VHRLE7B)
        printf("STD %d\n", cnt);
#endif
    }
};

/* ========================[  END FILE CONTENT  ]========================
 * Library          : vhlibrle7b
 * File             : src/vhlibrle7b.hpp
 * Revision         : 0.2.0
 * Content size     : [TBD]
 * Date / Time      : 19-09-2026 20:18:21
 * MD5              : [TBD]
 * Copyright        : © 2026 Viktor Glebov
 * ====================================================================== */