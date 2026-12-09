//-------------------------------------------------------------------------------------
// Deflate.cpp
//
// Game Asset Conditioning Library - Microsoft toolkit for game asset compression
//
// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.
//
//-------------------------------------------------------------------------------------

#define NOMINMAX

#include "gacl.h"
#include "Deflate.h"

#include <zlib.h>

#include <algorithm>
#include <climits>
#include <memory>
#include <new>
#include <vector>

/*  -deflate: GACL's compression routines (shuffle.h) replaced with zlib, for platforms whose decompression hardware only decodes
    DEFLATE.

    Each stream GACL compresses (each candidate of a shuffle+compress request, or -cr's data) becomes one zlib stream: RFC 1950
    wrapping RFC 1951 DEFLATE, at level 9 with a 32KB window, which any compliant inflate decodes.  DEFLATE codes each block with
    Huffman tables fitted to that block, so the encoder ends a block (Z_BLOCK: new tables, the 32KB history kept) at each of the
    stream's boundary aware encoding block ends (GACL_STREAM_LAYOUT::BlockEnds): where a shuffled stream's content changes, at
    its sections, and in curved streams within sections too, in ceil(size / 64KB) runs per section.  zlib also ends blocks
    itself, whenever its symbol buffer fills.  */

namespace
{
    const int c_level = 9;
    const int c_windowBits = 15;        // DEFLATE's largest window (32KB), with the zlib header and trailer
    const int c_memLevel = 9;

    // zlib counts bytes in 32 bit types on Windows
    const size_t c_maxStreamBytes = size_t(1) << 31;

    struct DeflateContext
    {
        z_stream Stream{};
        size_t LayoutBytes = 0;         // the size of the stream BlockEnds is for
        std::vector<size_t> BlockEnds;  // forced block ends, increasing, inside (0, LayoutBytes)
    };

    HRESULT DeflateInit(void** ccContext, size_t* destBytesRequired, const SHUFFLE_COMPRESS_PARAMETERS* params)
    {
        if (ccContext == nullptr || destBytesRequired == nullptr || params == nullptr)
        {
            return E_INVALIDARG;
        }
        *ccContext = nullptr;
        *destBytesRequired = 0;
        if (params->SizeInBytes > c_maxStreamBytes)
        {
            return E_INVALIDARG;
        }

        std::unique_ptr<DeflateContext> context;
        try
        {
            context = std::make_unique<DeflateContext>();
        }
        catch (const std::bad_alloc&)
        {
            return E_OUTOFMEMORY;
        }
        const int initResult = deflateInit2(&context->Stream, c_level, Z_DEFLATED, c_windowBits, c_memLevel, Z_DEFAULT_STRATEGY);
        if (initResult != Z_OK)
        {
            return initResult == Z_MEM_ERROR ? E_OUTOFMEMORY : E_FAIL;
        }

        const GACL_STREAM_LAYOUT* layout = GACL_Compression_GetStreamLayout();
        if (layout != nullptr && layout->BlockEndCount != 0)
        {
            try
            {
                for (size_t s = 0; s < layout->SectionCount; s++)
                {
                    context->LayoutBytes += layout->Sections[s].Size;
                }
                context->BlockEnds.assign(layout->BlockEnds, layout->BlockEnds + layout->BlockEndCount);
            }
            catch (const std::bad_alloc&)
            {
                deflateEnd(&context->Stream);
                return E_OUTOFMEMORY;
            }
        }

        // deflateBound() without a stream is zlib's bound for any settings, and each forced end can add at most a stored block's
        // 5 byte header
        *destBytesRequired = size_t(deflateBound(Z_NULL, uLong(std::max<size_t>(params->SizeInBytes, 1)))) + 5 * context->BlockEnds.size() + 64;
        *ccContext = context.release();
        return S_OK;
    }

    HRESULT DeflateCompress(void* ccContext, void* dest, size_t* destBytes, const void* src, size_t srcBytes)
    {
        DeflateContext* context = static_cast<DeflateContext*>(ccContext);
        if (context == nullptr || destBytes == nullptr || dest == nullptr || (src == nullptr && srcBytes != 0))
        {
            return E_INVALIDARG;
        }
        const size_t capacity = *destBytes;
        *destBytes = 0;
        if (srcBytes > c_maxStreamBytes)
        {
            return E_INVALIDARG;
        }

        z_stream& stream = context->Stream;
        if (deflateReset(&stream) != Z_OK)
        {
            return E_FAIL;
        }

        // the block ends are for the stream the layout describes
        const std::vector<size_t> noEnds;
        const std::vector<size_t>& ends = srcBytes == context->LayoutBytes ? context->BlockEnds : noEnds;

        const Bytef* input = static_cast<const Bytef*>(src);
        stream.next_out = static_cast<Bytef*>(dest);
        stream.avail_out = uInt(std::min<size_t>(capacity, UINT_MAX));
        size_t offset = 0;
        for (size_t k = 0; k <= ends.size(); k++)
        {
            const bool last = k == ends.size();
            const size_t end = last ? srcBytes : ends[k];
            stream.next_in = const_cast<Bytef*>(input + offset);
            stream.avail_in = uInt(end - offset);

            // Z_BLOCK ends the DEFLATE block and keeps the window; with output space left, all input is consumed
            const int result = deflate(&stream, last ? Z_FINISH : Z_BLOCK);
            if (last ? result != Z_STREAM_END : (result != Z_OK || stream.avail_in != 0 || stream.avail_out == 0))
            {
                return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
            }
            offset = end;
        }

        *destBytes = size_t(stream.total_out);
        return S_OK;
    }

    HRESULT DeflateCleanup(void* ccContext)
    {
        DeflateContext* context = static_cast<DeflateContext*>(ccContext);
        if (context != nullptr)
        {
            deflateEnd(&context->Stream);
            delete context;
        }
        return S_OK;
    }
}

void gacl::Deflate_InstallRoutines()
{
    GACL_Compression_InitRoutine = &DeflateInit;
    GACL_Compression_CompressRoutine = &DeflateCompress;
    GACL_Compression_CleanupRoutine = &DeflateCleanup;
}
