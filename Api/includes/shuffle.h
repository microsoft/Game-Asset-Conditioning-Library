//-------------------------------------------------------------------------------------
// shuffle.h
//
// Game Asset Conditioning Library - Microsoft toolkit for game asset compression
//
// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.
//
//-------------------------------------------------------------------------------------

#pragma once

#include "dxgiformat.h"
#include "winerror.h"

#if defined (__cplusplus)
extern "C" {
#endif

enum GACL_SHUFFLE_TRANSFORM
{
    GACL_SHUFFLE_TRANSFORM_NONE = 0,

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC1_224          = 0x01,  // 3 streams (1:1:2):         color_0, color_1, index bit stream   (DSTORAGE_GACL_SHUFFLE_TRANSFORM_BC1)

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC3_116224       = 0x02,  // 6 streams (1:1:6:2:2:4)    alpha_0, alpha_1, Alpha index, color_0, color_1, color index stream (DSTORAGE_GACL_SHUFFLE_TRANSFORM_BC3)

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC4_116          = 0x03,  // 3 streams (1:1:6)          red_0, red_1, red index stream (DSTORAGE_GACL_SHUFFLE_TRANSFORM_BC4)

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC5_116116       = 0x04,  // 6 streams (1:1:6:1:1:6)    red_0, red_1, red index stream, green_0, green_1, green index stream (DSTORAGE_GACL_SHUFFLE_TRANSFORM_BC5)

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC7_SPLIT        = 0x05,  // mode-specific streams and transforms, control bytes within compressed stream	(better compression, slower reverse transform,
                                                          // supported from the DirectStorage 1.4 GA release)
                                                          // stores mode 8 (reserved) blocks as their mode alone (decoded as zeros), so the encoder doesn't use it for
                                                          // textures whose mode 8 blocks carry data: a Split request then falls back to ZSTD_ONLY

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC7_JOIN         = 0x06,  // mode-specific transforms, no statics/low-entropy handling, no stream header (Fast unshuffle, less compression for large streams, experimental)

    GACL_SHUFFLE_TRANSFORM_ZSTD_ONLY             = 0x07,

    // v2 (experimental) shuffle patterns
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC1_44           = 0x08,  // 2 streams (1:1):            interleaved color_0 + color_1, index bit stream

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC3_664          = 0x09,  // 3 streams (3:3:2)           alpha_0 + alpha_1 + color_0 + color_1, Alpha index, color index stream

    GACL_SHUFFLE_TRANSFORM_ZSTD_BC5_2266         = 0x0A,  // 4 streams (2:2:6:6)         red_0+red_1, green_0+green_1, red index stream, green index stream (experimental)

    // Extensible BCn streams (experimental), one id per block format: an in-stream parameter header (streamheader.h)
    // names one of the format's shuffle patterns (BC1_224 or BC1_44; BC3_116224 or BC3_664; BC4_116; BC5_116116 or
    // BC5_2266; BC7 Join) and carries its parameters, e.g. the space curve width (the stream is curved iff that
    // parameter is present) or the BC7 Join statics masks and byte remap (which the encoder only tries above the default
    // zstd level: it slows the GPU decode). BC1, BC3, BC4 and BC5 streams use index prediction unless a header parameter
    // turns part of it off (the encoder picks BC1 and BC3 color index prediction per stream). Streams short of
    // duplicate blocks code blocks in the header, which are slower to decode. Reversed by UnshuffleBCnEx.hlsl in
    // ceil((n / G + n % G) / 256) thread groups for a stream of n blocks of B bytes (n = stream size / B) and G blocks
    // per thread:
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC1_EX           = 0x0B,  // B 8, G 2
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC3_EX           = 0x0C,  // B 16, G 4
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC4_EX           = 0x0D,  // B 8, G 4
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC5_EX           = 0x0E,  // B 16, G 4
    GACL_SHUFFLE_TRANSFORM_ZSTD_BC7_EX           = 0x0F,  // B 16, G 1

    // masks for API callers
    // The transforms a DirectStorage release reverses, for callers that target that release:
    GACL_SHUFFLE_TRANSFORM_GROUP_DS_1_4_PREVIEW   = 0x8004,    // BC1\3\4\5 (0x01-0x04): DirectStorage 1.4 preview
    GACL_SHUFFLE_TRANSFORM_GROUP_DS_1_4_GA        = 0x8005,    // adds BC7 Split (0x05): DirectStorage 1.4 GA release
    GACL_SHUFFLE_TRANSFORM_GROUP_ANY_SUPPORTED    = GACL_SHUFFLE_TRANSFORM_GROUP_DS_1_4_GA,  // The latest release: this define will change value over time
    GACL_SHUFFLE_TRANSFORM_GROUP_ANY_EXPERIMENTAL = 0xff00,    // Allow experimental transforms that were not compiled out at build time
};

/// <summary>
/// This function re-orders texture memory to be screen-adjacent.
///
/// The space curve is defined as a 16KB region.
/// For 16 byte elements, this means a 32x32 element square (128x128 pixels)
/// For 8 byte elements, this means a 64x32 element horizontal rectangle (256x128 pixels)
/// For other size elements, the texture is not eligible for curved transforms currently.
///
/// These 16KB micro-tiles are then z-ordered across the texture, which means it can only be applied to
/// textures that are a power of 2 micro-tiles in each direction.  The below would the micro tile ordering
/// for a BC7 texture that was 1024x512 pixels:
///
///      0   1   4   5  16  17  20  21
///
///      2   3   6   7  18  19  22  23
///
///      8   9  12  13  24  25  28  29
///
///     10  11  14  15  26  27  30  31
///
/// The GACL internally uses this function when curved shuffle patterns are selected.  Distance between matches
/// is reduced, and this reduces the encoding cost of those matches for zstd, typically yielding 1-2% compression.
///
/// More importantly, when allowing curved transforms, then any RDO applied to the texture should be done after
/// converting to space curve layout.  Block-Level Entropy Reduction at higher setting applied in this way typically
/// results in 10-20% additional savings due to screen adjacency yielding a higher number of similar (mergeable)
/// block before hitting any specified error\deviation limits.
///
/// The function can be called without source and destination to test if the stream is elligable for space curve transforms.
///
/// </summary>
/// <param name="dest">Destination buffer, optional, filled with curved or uncurved data on exit</param>
/// <param name="src">Source buffer, optional</param>
/// <param name="size">Size of source and destination buffers</param>
/// <param name="elementSizeBytes">Block compressed element size</param>
/// <param name="widthInPixels">Texture width in pixels, used to determine eligibility</param>
/// <param name="forward">Specifies when to transform "forward" into curved memory layout, or "reverse" back to initial memory layout</param>
/// <returns>True if the texture meets space curve dimentionality requirements, else false</returns>

_Success_(dest!=nullptr && src != nullptr)
GACL_API bool GACL_Shuffle_ApplySpaceCurve(
    _Out_writes_bytes_opt_(sizeBytes) uint8_t* dest,
    _In_reads_opt_(sizeBytes) const uint8_t* src,
    size_t sizeBytes,
    size_t elementSizeBytes,
    size_t widthInPixels,
    bool forward
);

/// <summary>
/// As above, but applies the same curved transform to decoded linear pixel data.
/// </summary>
_Success_(dest != nullptr && src != nullptr)
GACL_API bool GACL_Shuffle_ApplySpaceCurveDecoded(
    _Out_writes_bytes_opt_(sizeBytes) uint8_t* dest,
    _In_reads_opt_(sizeBytes) const uint8_t* src,
    size_t sizeBytes,
    size_t encodedElementSizeBytes,
    size_t decodedPixelSizeBytes,
    size_t widthInPixels,
    bool forward
);

GACL_API const wchar_t* GACL_ShuffleCompress_GetFileExtensionForTransform(GACL_SHUFFLE_TRANSFORM transformId);

/// <summary>
///  This structure is passed into GACL_ShuffleCompress_BCn(), guiding the shuffle+compress operations.
/// </summary>

struct SHUFFLE_COMPRESS_PARAMETERS
{
    /*  Required parameters for any call, though technically TextureData can be null to disallow uncurved transforms */
    size_t SizeInBytes;                                                 // Size of input texture stream(s), as well as the destination buffer size
    DXGI_FORMAT Format;                                                 // BCn format of the input textures stream(s)
    const uint8_t* TextureData;                                         // Texture data in linear (row-major) memory layout

    /*  Optional parameters that guide compression */
    union COMPRESS_SETTINGS{
        struct COMPRESS_SETTINGS_DEFAULT                                // parameters for the default zstd compression handler
        {
            int ZstdCompressionLevel;                                   // requested compression level.  0 indicates gacl should use default settings to ensure btopt zstd strategy and 3 byte match
            int TargetBlockSize;                                        // zstd Target block size, use to ensure block-level parallelism
        } Default;
        void* Ptr;                                                      // Used for custom compression overrides, if a developer needs more than >64 bits of data
        uint64_t Inline;                                                // Used for custom compression overrides, if a developer needs more than <=64 bits of data
    } CompressSettings;

    /*  Optional parameters relating to curved transforms  */
    struct CURVED_TRANSFORM_INPUTS
    {
        size_t WidthInPixels;                                           // Texture width, required for correct applicaiton of 16KB micro-tile space curve
        const uint8_t* TextureData;                                     // Texture data that has RDO applied in curved space (Data may be curved or linear)
        bool DataIsCurved;                                              // specifies whether texture data is _already_ in 16KB micro-tile curved memory layout
    } CurvedTransforms;
};


typedef HRESULT(*PGACL_COMPRESSION_INITROUTINE) (_Out_ void** ccContext, _Out_ size_t* destBytesRequired, _In_ const SHUFFLE_COMPRESS_PARAMETERS* params);
typedef HRESULT(*PGACL_COMPRESSION_COMPRESSROUTINE) (_In_ void* context, _Out_writes_(*destBytes) void* dest, _Inout_ size_t* destBytes, _In_reads_(srcBytes) const void* src, size_t srcBytes);
typedef HRESULT(*PGACL_COMPRESSION_CLEANUPROUTINE) (_In_ void* pContext);

// Replaceable compression routines, GACL's zstd routines by default.  GACL only knows the zstd level (CompressSettings.Default)
// while all three defaults are installed: with any of them replaced, it makes its level-dependent encoder choices as at the default
// level, so the transforms and searches it only tries above that level (which trade decode or encode speed for size) stay off.
GACL_API extern PGACL_COMPRESSION_INITROUTINE GACL_Compression_InitRoutine;
GACL_API extern PGACL_COMPRESSION_COMPRESSROUTINE GACL_Compression_CompressRoutine;
GACL_API extern PGACL_COMPRESSION_CLEANUPROUTINE GACL_Compression_CleanupRoutine;


/// <summary>
/// Layout of the stream the compression routines are handed, for routines that adapt to the stream's content: GACL's default zstd
/// routines end a zstd block (with new entropy tables) at each of the layout's block ends, and a custom routine can do the same,
/// e.g. a DEFLATE encoder that starts a new block (with new Huffman tables) there.  See GACL_Compression_GetStreamLayout().
/// </summary>

enum GACL_STREAM_SECTION_KIND
{
    GACL_STREAM_SECTION_KIND_HEADER = 0,        // the parameter header of an EX stream (streamheader.h), which may code blocks itself
    GACL_STREAM_SECTION_KIND_BLOCKS = 1,        // whole blocks, unshuffled: the stream of an unshuffled transform, or the blocks a shuffle pattern leaves at the end of a stream
    GACL_STREAM_SECTION_KIND_ENDPOINTS = 2,     // shuffled endpoint (color or alpha) fields
    GACL_STREAM_SECTION_KIND_INDICES = 3,       // shuffled index fields (BC7 Split: the fields of its misc sections)
    GACL_STREAM_SECTION_KIND_OTHER = 4,         // byte data: GACL_Compression_CompressBuffer() data, and the header, mode stream, tables and scraps of a BC7 Split stream
};

struct GACL_STREAM_SECTION
{
    size_t Offset;                              // byte offset of the section in the stream
    size_t Size;                                // byte count, never 0
    size_t ElementSize;                         // bytes per element (block, field or unit), which Size is a multiple of; 1 for byte data
    GACL_STREAM_SECTION_KIND Kind;
};

struct GACL_STREAM_LAYOUT
{
    GACL_SHUFFLE_TRANSFORM Transform;           // the stream's transform: NONE for GACL_Compression_CompressBuffer() data, ZSTD_ONLY for unshuffled BCn data
    bool Curved;                                // the stream's blocks are in space curve order (an EX or BC7 Split stream that records a space curve)
    size_t SectionCount;
    const GACL_STREAM_SECTION* Sections;        // in stream order, covering the stream exactly
    size_t BlockEndCount;
    const size_t* BlockEnds;                    // boundary aware encoding: where a compressor should end a block, increasing, inside (0, the stream's size)
};

/// <summary>
/// Returns the layout of the stream being compressed on the calling thread, or nullptr outside the compression routines.
///
/// Valid from the init routine's entry to the cleanup routine's return, for calls GACL makes on the calling thread: the stream
/// passed to the compress routine is the one described (its srcBytes is the layout's size, at most params->SizeInBytes).  GACL
/// sets it for GACL_Compression_CompressBuffer() and every candidate stream of GACL_ShuffleCompress_BCn().  The section kinds
/// follow the transform, e.g. a BC1_224 stream of n blocks has an ENDPOINTS section of n * 2 bytes (color_0, 2 byte elements),
/// one of n * 2 bytes (color_1), and an INDICES section of n * 4 bytes, followed by any BLOCKS the pattern leaves over.  A BC7
/// Split stream reports each mode's color section as ENDPOINTS and its misc section as INDICES, or each of their unit planes
/// when the stream's section layout transposes them.
///
/// Boundary aware encoding: the block ends are where the stream's compressed blocks should end, so each block's entropy tables
/// (e.g. DEFLATE's Huffman tables) code one kind of data.  Each section starts a block, but an EX header joins the section after
/// it, and the blocks a pattern leaves over join the section before them.  In curved streams each section is also split into
/// ceil(Size / 64KB) runs of whole elements, as equal as possible.  So a linear stream's block ends are section offsets, and a
/// stream of one section (GACL_Compression_CompressBuffer() data, or linear unshuffled blocks) has none.  GACL's default zstd
/// routines end zstd blocks there (see GACL_Compression_DefaultCompressRoutine()), and gacl.exe -deflate ends DEFLATE blocks
/// there.  A GACL built with GACL_BOUNDARY_AWARE_ENCODING defined as 0 reports no block ends, so both compress as before.
/// </summary>
/// <returns>The layout, owned by GACL, or nullptr when no compression routine is running on the calling thread</returns>

GACL_API const GACL_STREAM_LAYOUT* GACL_Compression_GetStreamLayout(void);


/// <summary>
/// Default compression init routine.
///
/// This function will initialize a zstd compression context that will enforce the following settings
/// to maintain compression ratios while enabling future CPU-offload implementations of decompression
/// to achieve higher throughput.
/// 256KB max window size(enforced at the GACL zstd call site)
/// Strategy >= btopt(to allow for 3 byte matching)
/// Min match size = 3
/// Target block size(smaller blocks allow for more parallelism)
/// </summary>
/// <param name="ccContext">Returns a zstd compression context to the GACL</param>
/// <param name="destBytesRequired">Returns the required size for the compressed destination buffer for a given input size, which
/// counts a 3 byte block header for each of the stream layout's block ends (GACL_Compression_GetStreamLayout())</param>
/// <param name="params">Shuffle+Compress parameters, passed in when calling GACL_ShuffleCompress_BCn()</param>
/// <returns>HRESULT indicating success or failure</returns>

GACL_API HRESULT GACL_Compression_DefaultInitRoutine(
    _Out_ void** ccContext,
    _Out_ size_t* destBytesRequired,
    _In_ const SHUFFLE_COMPRESS_PARAMETERS* params
);


/// <summary>
/// Default compress routine
///
/// Performs zstd compression on the input stream with the context provided.  Boundary aware encoding: a stream with block ends
/// (GACL_Compression_GetStreamLayout(), when srcBytes is the layout's size) is compressed as one frame, with its content size,
/// flushed at each block end (ZSTD_compressStream2() with ZSTD_e_flush), so a zstd block ends at each.  Other streams, and one whose
/// destination is too small for its block ends' block headers (e.g. sized by ZSTD_compressBound()), are compressed with
/// ZSTD_compress2().
/// </summary>
/// <param name="context">Compression context previously returned by the Init routine</param>
/// <param name="dest">Destination buffer for compressed stream</param>
/// <param name="destBytes">Bytes written to destination</param>
/// <param name="src">Souce buffer of uncompressed data</param>
/// <param name="srcBytes">Byte count of source buffer</param>
/// <returns>HRESULT indicating success or failure</returns>

GACL_API HRESULT GACL_Compression_DefaultCompressRoutine(
    _In_ void* context,
    _Out_writes_(*destBytes) void* dest,
    _Inout_ size_t* destBytes,
    _In_reads_(srcBytes) const void* src,
    size_t srcBytes
);


/// <summary>
/// Default compression cleanup routine.
///
/// Frees the zstd compression context.
/// </summary>
/// <param name="pContext">Pointer to previously allocated compression context.</param>
/// <returns>HRESULT indicating success or failure</returns>

GACL_API HRESULT GACL_Compression_DefaultCleanupRoutine(
    _In_ void* pContext
);




/// <summary>
///  Optional settings for GACL_Compression_CompressBuffer(). Pass nullptr to accept the GACL defaults.
///
///  These are the same knobs as SHUFFLE_COMPRESS_PARAMETERS::CompressSettings::Default, restated
///  here so a caller compressing non-texture data does not have to construct a texture parameter
///  block it cannot meaningfully fill in.
/// </summary>

struct GACL_COMPRESS_BUFFER_PARAMETERS
{
    int ZstdCompressionLevel;                                           // Requested compression level. 0 lets GACL pick a level that guarantees the btopt strategy and 3-byte minimum match.
    int TargetBlockSize;                                                // zstd target block size, used to ensure block-level parallelism. 0 selects GACL_ZSTD_TARGET_COMPRESSED_BLOCK_SIZE.
};


/// <summary>
/// Compresses an arbitrary data stream with GACL's constrained zstd settings, applying no shuffle
/// transform.
///
/// This is the companion to GACL_ShuffleCompress_BCn() for data that has no applicable shuffle:
/// non-BCn formats, block compressed data too small or oddly shaped to shuffle usefully, and
/// general (non-texture) package data. The output can decompressed on the GPU through
/// DirectStorage with CompressionFormat = DSTORAGE_COMPRESSION_FORMAT_ZSTD and
/// GaclTransformType = DSTORAGE_GACL_SHUFFLE_TRANSFORM_NONE - there is no reverse transform to
/// apply. Using this rather than calling zstd directly is what guarantees the 256KB window,
/// >=btopt strategy, 3-byte minimum match and target block size that the GPU decompressor requires.
///
/// Compression goes through the same GACL_Compression_*Routine hooks as GACL_ShuffleCompress_BCn(),
/// so a caller that has overridden those gets one handler for texture and non-texture data alike.
/// The internally constructed parameter block reports Format = DXGI_FORMAT_UNKNOWN, which is how a
/// custom handler can tell that the payload is not a BCn stream.
///
/// Like GACL_ShuffleCompress_BCn(), one size covers both buffers: sizeInBytes is the source length
/// and is always a sufficient destination capacity.  Data that does not compress smaller is
/// reported as S_FALSE with nothing written, so the caller stores the original bytes.
/// </summary>
/// <param name="dest">Destination buffer for compressed data. Untouched unless S_OK is returned.</param>
/// <param name="sizeInBytes">Byte count of the source buffer, and the capacity of the destination.</param>
/// <param name="destBytesWritten">On exit, the number of bytes written to the destination. 0 unless S_OK is returned.</param>
/// <param name="src">Source buffer to compress.</param>
/// <param name="params">Optional compression settings, see GACL_COMPRESS_BUFFER_PARAMETERS. May be nullptr.</param>
/// <returns>HRESULT indicating success or failure. S_FALSE indicates uncompressible content, with no compressed data copied to the destination.</returns>

_Success_(return == S_OK)
GACL_API HRESULT GACL_Compression_CompressBuffer(
    _Out_writes_bytes_to_opt_(sizeInBytes, *destBytesWritten) uint8_t* dest,
    size_t sizeInBytes,
    _Out_ size_t* destBytesWritten,
    _In_reads_bytes_(sizeInBytes) const uint8_t* src,
    _In_opt_ const GACL_COMPRESS_BUFFER_PARAMETERS* params
);


/// <summary>
/// Transforms a given Block Compressed (BCn) input data stream to improve compressibility, followed by compression.
///
/// Each BCn mode may have multiple transforms that are tried, with the smallest compressed result returned to
/// the caller, along with the transform ID that is used to reverse the operation at load\runtime.
///
/// Transforms for which there is no current GPU-based reverse transform within DirectStorage are considered
/// experimental or proposed for future support.  GACL_SHUFFLE_TRANSFORM_GROUP_ANY_SUPPORTED requests the transforms of the
/// latest DirectStorage release: the BC1\3\4\5 shuffles, and BC7 Split from the DirectStorage 1.4 GA release.  Callers that
/// target an earlier release request its group instead, e.g. GACL_SHUFFLE_TRANSFORM_GROUP_DS_1_4_PREVIEW (no BC7 shuffle).
///
/// Default compression is zstd, with some specific setting intended to balance compression ratio and
/// throughput on anticipated future cpu offload implementations of zstd decompression.
/// </summary>
/// <param name="dest">Destination buffer for compressed data. It's size must be equal to the input data stream.</param>
/// <param name="destTransformId">On entry, either a functional support level like GACL_SHUFFLE_TRANSFORM_GROUP_ANY_SUPPORTED, or a specific transform ID.  On exit, indicated the transform selected.</param>
/// <param name="destBytesWritten">On exit, the number of bytes written to the destination.</param>
/// <param name="inParams">Input parameters for the shuffle and compression stages, see SHUFFLE_COMPRESS_PARAMETERS.</param>
/// <returns>HRESULT indicating success or failute.  S_FALSE indicates uncompressible content, with no compressed data copied to the destination.</returns>
_Success_(return == S_OK)
GACL_API HRESULT GACL_ShuffleCompress_BCn(
    _Out_writes_bytes_to_(params.SizeInBytes, *destBytesWritten) uint8_t* dest,
    _Inout_ GACL_SHUFFLE_TRANSFORM* destTransformId,
    _Out_ size_t* destBytesWritten,
    _In_ SHUFFLE_COMPRESS_PARAMETERS& params
);

#if defined (__cplusplus)
}
#endif
