[![Build](https://github.com/microsoft/Game-Asset-Conditioning-Library/actions/workflows/build.yml/badge.svg)](https://github.com/microsoft/Game-Asset-Conditioning-Library/actions/workflows/build.yml)
[![Test](https://github.com/microsoft/Game-Asset-Conditioning-Library/actions/workflows/test.yml/badge.svg)](https://github.com/microsoft/Game-Asset-Conditioning-Library/actions/workflows/test.yml)

# Introduction

---

The Game Asset Conditioning Library (GACL) contains several components that help improve compression of game assets.
Texture assets are the primary focus, since those make up the largest portion of most games package size.

In the near future, it is anticipated that we will see optimized CPU offload implementations of ZStandard (Zstd) being developed by hardware vendors. Zstd (https://github.com/facebook/zstd) support is included in DirectStorage 1.4 as part of this effort.

The GACL starts with zstd compression as a baseline, and then provides several tools for improving compression ratios while ensuring
high throughput from the anticipated decompression implementations.  Two approaches of lossy texture data rate
distortion optimization (RDO) are included, block-level and component-level entropy reduction.  Shuffle transforms can be applied prior
to compression to losslessly further improve compression ratios of [block compressed BCn](https://learn.microsoft.com/en-us/windows/win32/direct3d11/texture-block-compression-in-direct3d-11) data streams, with DirectStorage supporting and
implementing the reverse transform at data retrieval time.

---

# Supported Functionality

---

GACL's current supported functionality is linked to the DirectStorage 1.4 GA release, which decompresses GACL's zstd streams and reverses
its supported shuffle transforms (BC1\\3\\4\\5, and BC7 Split) at load time; see [Shuffle and Compression](#shuffle-and-compression-shuffleh).
Experimental features, enabled via `GACL_EXPERIMENTAL` or requested with `GACL_SHUFFLE_TRANSFORM_GROUP_ANY_EXPERIMENTAL` (gacl.exe `-sce`),
are not supported by a DirectStorage release yet, and are likely to evolve or be replaced.

We would love to hear from you - please use [GitHub Issues](https://github.com/microsoft/Game-Asset-Conditioning-Library/issues) to report bugs, share results, or suggest improvements. Pull requests are also welcome; see [CONTRIBUTING.md](CONTRIBUTING.md) for details.

# Getting Started

---

GACL is buildable via Visual Studio, version 2022 or newer. The Visual Studio 2022
`v143` and Visual Studio 2026 `v145` toolsets are both supported; see
[Toolset selection](#toolset-selection).

## vcpkg package install

GACL can be consumed as a vcpkg port named `microsoft-gacl`, which installs the public headers
and static library.

From a manifest-based consumer project:

1. Add `"microsoft-gacl"` to `vcpkg.json`.
2. Configure with the vcpkg toolchain file.
3. Use `find_package(GACL CONFIG REQUIRED)` and link to `GACL::gacl_lib`.

See [Samples/VcpkgConsumer/README.md](Samples/VcpkgConsumer/README.md) for a complete consumer
example.

1. Installation process
Install latest Visual Studio 2022 from here:  [https://aka.ms/vs/17/release/vs\_enterprise.exe](https://aka.ms/vs/17/release/vs_enterprise.exe)
Enable "Desktop Development with C++" in Workloads
2. Software dependencies
   - For lossy ML based implementation:
      - For model download (highly suggested), run the CLER set up script `Tools\scripts\setupCLER.ps1`.
      - We currently support CPU-based model inference. Check out other ORT NuGet packages and execution providers for GPU support: https://onnxruntime.ai/docs/install/
   - zstd is resolved from the standard vcpkg port. GACL applies its 256 KB window clamp in-library.
3. The solution file "gacl.sln" can be found in the root folder

# Description of Components

---

Apart from external dependencies, the Game Asset Conditiontioning Library is split into a core functional library designed for
integration into content pipelines which import textures, and a front end tool intended for simplified scenarios.

## Projects within this solution include:

* zstd - Consumed via the standard vcpkg port, with GACL enforcing 256 KB-window-aligned compression defaults in-library.
* zlib - Consumed via the standard vcpkg port, used only by gacl.exe's `-deflate` option.
* gacl\_lib - Core library that contains APIs for RDO and Shuffle transforms, builds into static lib.
* gacl\_exe - Builds the gacl.exe front end tool that loads textures and applies selected transforms.
* Tests/... - gtest based projects used for validation.
* Shaders/... - Shaders implementing unshuffle runtime functionality.
* Samples/... - Standalone samples showing DirectStorage or raw compute shader usage at runtime.

# Build and Test

---

Before building in Visual Studio, restore dependencies through vcpkg. The repository configures
vcpkg through [Directory.Build.Props](Directory.Build.Props), so clone-and-build does not require
git submodule initialization.

The default package source is nuget.org. If direct access to nuget.org is restricted, set
`GACL_NUGET_SOURCE` to an approved NuGet v3 service index before restoring or building. The same
setting is used by the MSBuild package restore and the vcpkg overlay ports:

```powershell
$env:GACL_NUGET_SOURCE = "https://<approved-nuget-v3-service-index>"
.\Tools\scripts\restorePackages.ps1
```

The configured feed must mirror the NuGet packages used by the solution and overlay ports. Leave
`GACL_NUGET_SOURCE` unset to use the public NuGet service.

Primary build solution can be found at:

`<root>\gacl.sln`

Gtest-based validation projects can be found in the "tests" folder or solution area, and can be directly launched with F5 within Visual Studio.

## Toolset selection

`gacl.sln` builds with either Visual Studio 2022 (`v143`) or Visual Studio 2026 (`v145`).
The toolset is detected automatically from whichever Visual Studio drives the build. To force a
specific toolset, pass `/p:GaclPlatformToolset=v143` or `/p:GaclPlatformToolset=v145`.

Toolset-dependent outputs and vcpkg dependencies are kept separate:

| | v143 (VS 2022) | v145 (VS 2026) |
| --- | --- | --- |
| Build output | `bin\v143\x64\<Config>\` | `bin\v145\x64\<Config>\` |
| vcpkg triplet | `x64-windows-v143-static-md` | `x64-windows-v145-static-md` |

The overlay triplets in `build\triplets\` pin `VCPKG_PLATFORM_TOOLSET`. Without that pin, vcpkg
selects the newest installed MSVC toolset, which can produce incompatible static libraries on a
machine with both Visual Studio versions installed.

# Primary API

---

Top level include (**gacl.h**) will pull in additional headers for the primary functional areas (**shuffle.h**, **blockentropy.h**, **ml\_RDO.h**).
These correspond to three general functional areas:

* Shuffle+Compress
* Block-Level Entropy Reduction (BLER)
* Component-Level Entropy Reduction (CLER)

> Note on experimental\\future features: These are turned off by default using the `GACL_EXPERIMENTAL` C++ define.  See `gacl.h` for further information on experimental features.

## Block-level Entropy Reduction, aka BLER (blockentropy.h):

BLER is a lossy RDO algorithm that reduces entropy within a texture by unifying whole BCn blocks that are visually close, but not identical.
It currently supports BC1-5 \& BC7.  To guide the replacement of encoded BCn data, it examines the decoded R8G8B8A8 representation of
each 4x4 block of pixels.  A second API is included to quickly convert linear data into the required format.

BLER is generally able to reduce the compressed stream size by up to 50% while maintaining PSNR values of 40dB+.

```
void GACL_RDO_BlockLevelEntropyReduce(  
    uint32_t numBlocks,
    void* encodedData,  
    uint32_t bcElementSizeBytes,  
    void* decodedR8G8B8A8,  
    float uniqueBlockReduce,
    float maxDistSq = 64.0f * 4.0f,  
    float avgDistSq = 64.0f * 0.5f
);
```



```
void GACL_RDO_R8G8B8A8LinearToBlockGrouped(
    uint8_t* blockGroupedData,  
    const uint8_t* linearR8G8B8A8Data,  
    size_t rowPitch,
    size_t width,  
    size_t height  
);
```

BLER will only unify blocks within the same 256KB window, consistent with the zstd compression settings applied at the shuffle+compress stage. For
tiles or small textures, maximum distance\\reference limit does not have any compression ratio implications.

For large textures, 256KB may only represent a narrow strip of the texture in linear layout.  Experimental curved shuffle transforms (discussed below)
move data within a stream into z-ordered 16KB micro-tiles, ensuring each 16KB\\64KB\\256KB blocks of memory is screen-adjacent.  This maximizes the
ability of RDO to reduce texture sizes, especially for large textures.  Once curved transforms are supported in DirectStorage requests, applying RDO
in 'curved' space will produce higher quality and compression ratios for the same texture and RDO settings.  The gacl.exe front end tool contains an
example of this flow, applying BLER twice (once to linear data, once to curved data) if experimental shuffle+compress is enabled.  Then both streams
of entropy reduced data are included in the Shuffle+Compress request.

## Shuffle and Compression (shuffle.h):

Shuffle+Compress are two lossless processing stages that are handled as a single request for a given texture data stream.  The API will attempt
multiple different shuffle transforms based upon `destTransformId` and `params`, returning the shuffled+compressed data stream for the
shuffle transform that compressed the smallest.  Streams may be individual tiles, groups of tiles, mips, or any other scope of texture data.  At
runtime, the reverse stages (decompression + unshuffle) are required to restore the original data stream.

Currently shuffles for BC1\\3\\4\\5 are supported, with unshuffle operations supported within DirectStorage 1.4.  The BC7 Split shuffle
(`ZSTD_BC7_SPLIT`, transform ID 0x05) is supported from the DirectStorage 1.4 GA release, which adds its unshuffle.
`GACL_SHUFFLE_TRANSFORM_GROUP_ANY_SUPPORTED` (gacl.exe `-sc`) requests the transforms of the latest DirectStorage release, BC7 Split
included; callers that target the DirectStorage 1.4 preview request `GACL_SHUFFLE_TRANSFORM_GROUP_DS_1_4_PREVIEW` instead, which
compresses BC7 with zstd alone.

Experimental shuffle transforms, requested with `GACL_SHUFFLE_TRANSFORM_GROUP_ANY_EXPERIMENTAL` (gacl.exe `-sce`) or a specific transform ID,
add alternate BC1\\3\\5 shuffle patterns (`ZSTD_BC1_44`, `ZSTD_BC3_664`, `ZSTD_BC5_2266`), the headerless BC7 Join transform, and the
extensible `_EX` transforms, one per format (`ZSTD_BC1_EX` to `ZSTD_BC7_EX`, transform IDs 0x0B-0x0F).  An `_EX` stream begins with a small
header that names its shuffle pattern and carries its parameters, such as the space curve width of a curved stream.  The header takes the place
of duplicate blocks (streams with too few duplicates code some blocks into the header), so the stream stays the size of the texture data.
BC1\\3\\4\\5 `_EX` streams also use index prediction.  GPU unshuffle shaders for these transforms and for BC7 Split, with their thread group
dispatch, are in [Shaders/Shuffle](Shaders/Shuffle/readme.md); DirectStorage 1.4 supports transform IDs 0x01-0x04, and its GA release 0x05
(BC7 Split).

Shuffle+Compress will generally yield up to a relative 10% reduction in compressed stream size, as compared to the same stream compressed with zstd without
shuffling.  Savings can vary widely by texture.

```
HRESULT GACL_ShuffleCompress_BCn(
    uint8_t* dest,
    GACL_SHUFFLE_TRANSFORM& destTransformId,  
    size_t& destBytesWritten,  
    SHUFFLE_COMPRESS_PARAMETERS& params   
);
```

Returns `S_OK` if shuffle+compress reduced the size of the data, in which case the compressed stream is written to `dest`. The transform ID
in `destTransformID` will be used in Direct Storage read requests for queueing the matching unshuffle transform at runtime.

Returns `S_FALSE` if shuffle+compress did not produce any reduction in size.  In this case a title should package the asset in uncompressed form.

Shuffle+Compress requests use zstd compression by default, but can be customized by replacing the three global compression function pointers below:

```
typedef HRESULT(*PGACL_COMPRESSION_INITROUTINE)
(void** ccContext, size_t* destBytesRequired, const SHUFFLE_COMPRESS_PARAMETERS* params);
typedef HRESULT(*PGACL_COMPRESSION_COMPRESSROUTINE) ( void* context, void* dest, size_t* destBytes, const void* src, size_t srcBytes);
typedef HRESULT(*PGACL_COMPRESSION_CLEANUPROUTINE) ( void* pContext);

extern PGACL_COMPRESSION_INITROUTINE GACL_Compression_InitRoutine;
extern PGACL_COMPRESSION_COMPRESSROUTINE GACL_Compression_CompressRoutine;
extern PGACL_COMPRESSION_CLEANUPROUTINE GACL_Compression_CleanupRoutine;
```

GACL only knows the zstd level (`CompressSettings.Default`) while all three default routines are installed.  With any of them replaced, it
makes its level-dependent encoder choices as at the default level: the transforms and searches it only tries above that level, which trade
decode or encode speed for size, stay off.

A replacement routine can also see what it is compressing.  From its init call to its cleanup's return, `GACL_Compression_GetStreamLayout()`
returns the layout of the stream on the calling thread: its transform, whether its blocks are in space curve order, its sections (header,
unshuffled blocks, endpoints, indices or byte data) with their offsets, sizes and element sizes, and its block ends.

### Boundary aware encoding

A shuffled stream is a series of sections holding different kinds of data, e.g. a BC1 stream's endpoints, then its indices.  An entropy
coder codes each kind best with tables fitted to it, so with boundary aware encoding a compressor ends its blocks (each with its own
entropy tables) at the stream's section boundaries.  The layout's `BlockEnds` are where: each section starts a block, but an EX header
joins the section after it, and the blocks a shuffle pattern leaves over join the section before them.  In curved streams, each section is
also split into ceil(size / 64KB) runs of whole elements, as equal as possible.  The rule was picked by zstd and zlib size sweeps of
BC1/3/4/5/7 textures, as one rule for every format.

GACL's default zstd routines end zstd blocks there.  Each stream is still one zstd frame with its content size, flushed (`ZSTD_e_flush`)
at each block end, so the blocks after it fit their entropy tables to their own data while matches still reach back across it.  zstd
ends other blocks between them as before.  A stream with no block ends is compressed as before, with `ZSTD_compress2`.

gacl.exe's `-deflate` option ends DEFLATE blocks (and so Huffman tables) there.  It compresses with zlib for platforms whose decompression
hardware only decodes DEFLATE, each output one standard zlib stream, see [Api/gaclexe/Deflate.cpp](Api/gaclexe/Deflate.cpp).

Boundary aware encoding is on by default.  A GACL built with `GACL_BOUNDARY_AWARE_ENCODING` defined as 0 reports no block ends, so both
compress as before.

## Space Curves and transforms

Texture data typically exists in linear (row-major) form until it is uploaded to GPU memory.  This means locations within a 2D texture that
may be near\\adjacent in screen space may be a far distance in memory layout.  For example, a 4K\*4K BC7 mip would require 16MB of memory, and a
single strip of 1024 4x4 elements would represent 16KB of memory.  i.e. two pixels that are adjacent vertically might be 16KB away in memory.

Future CPU offload implementations for zstd decompression may not support references across such a large texture, and the GACL limits zstd compression
to window and distances of <= 256KB.  For the above 4K BC7 example, 256KB would represent of strip of 64 pixels.

When compressing a texture into discrete chunks\\blocks, screen adjacent regions typically produce higher compression ratios than strips of a
texture.  This is partially from higher chances of repeat byte sequences, and partially from reduced distance and encoding cost to those matches.

When applying RDO, there is higher chance to finding "near similar" blocks when searching in a screen-adjacent pattern.

To enable these screen adjacency gains, the GACL introduces the concept of curved transforms, *which are currently experimental*, apart from
curved BC7 Split streams (supported from the DirectStorage 1.4 GA release).

Any texture with a height and width that are both a power of 2 BCn elements in each direction, and with a total size that is a multiple of 16KB is
eligible for curved space transforms.  Curved textures are arranged as a z-order series of 16KB micro tiles.  For example, a BC7 mip 1024 pixels
(256 elements) wide, and 512 pixels (128 elements) high would be broken into 32 micro tiles as below:

|    |    |    |    |    |    |    |    |
|----|----|----|----|----|----|----|----|
|  0 |  1 |  4 |  5 | 16 | 17 | 20 | 21 |
|  2 |  3 |  6 |  7 | 18 | 19 | 22 | 23 |
|  8 |  9 | 12 | 13 | 24 | 25 | 28 | 29 |
| 10 | 11 | 14 | 15 | 26 | 27 | 30 | 31 |

Each screen-adjacent set of 4 (2x2) micro tiles represent a screen-adjacent 64KB block.  Likewise sets of 16 (4x4) micro tiles represent screen
adjacent 256KB blocks.  One API allows for converting textures to (forward) or from (reverse) curved space, so that RDO or other
compression-improvement operations can be completed in curved space.  BC7 Split streams record the curve width in their header, and the
DirectStorage 1.4 GA release reverses the curve when it unshuffles them.  Future releases of DirectStorage will include unshuffle shaders that
reverse curved data of the other formats: the experimental `_EX` transforms record the curve width in the stream header, and their unshuffle
shaders reverse the curve.

```
bool GACL_Shuffle_ApplySpaceCurve(
    uint8_t* dest,
    const uint8_t* src,
    size_t size,
    size_t elementSizeBytes,
    size_t widthInPixels,
    bool forward
);
```

## Component-level Entropy Reduction (Experimental/RDO\_ML/ML\_RDO.h):

Component-Level Entropy Reduction (CLER) is a lossy RDO algorithm that will attempt to reduce the number of unique values for certain fields within
the block compressed (BCn) data, while using perceptual quality measurement models to minimize loss of detail.  Currently CLER supports BC1 textures.

This feature is experimental and under active development to improve performance.
Execution of this function on a single 4k texture may take many seconds depending on hardware.

Requires `GACL_EXPERIMENTAL` or `GACL_INCLUDE_CLER` to be defined. See `gacl.h`.

```
void GACL_RDO_ComponentLevelEntropyReduce(
    void* encodedData,
    uint32_t imageWidth,  
    uint32_t imageHeight, 
    void* referenceR8G8B8A8,  
    DXGI_FORMAT format
    RDOOptions& options
);
```

This experimental feature supports BC1, performing advanced entropy reduction using color endpoint clustering and ML-based perceptual loss metrics on a modifiable buffer of BC texture data, and also an optional R8B8G8A8 reference image. Below are the supporting types:

```
struct RDOOptions {
    int maxClusters = -1;                        - Maximum number of clusters (default: selects based on image size)
    int minClusters = 1;                         - Minimum number of clusters
    int iterations = 7;                          - Number of clustering iterations
    RDOLossMetric metric = RDOLossMetric::LPIPS; - Loss metric to use, see RDOLossMetric
    float lossMin = 0.05f;                       - Minimum loss bound
    float lossMax = 0.1f;                        - Maximum loss bound
    int numThreads = 0;                          - Number of threads (0 = auto)
    bool usePlusPlus = true;                     - Use k-means++ initialization
    bool useClusterRDO = true;                   - Enable advanced RDO and use of loss metric
    bool isGammaFormat = false;                  - Indicates sRGB/gamma format
    void* onnxModelPtr = nullptr;                - Internal pointer for ONNX model (managed by library)
);

enum class RDOLossMetric{
    MSE,      - Mean Squared Error
    RMSE,     - Root Mean Squared Error
    VGG,      - VGG ml-based perceptual loss
    LPIPS,    - LPIPS ml-based perceptual loss
);

enum class RDO_ErrorCode : int
```

| Error code | Value | Meaning |
|-----------------|-----------------|-----------------|
| 0     | OK     | Success     |
| 1     | OK_NoAdvancedRDO     | Success, but advanced RDO not used     |
| 10     | NullEncodedData     | Input data pointer is null     |
| 11     | UnsupportedEncodedFormat     | Encoded format not supported    |
| 12     | InvalidImageDimensions     | Image width or height is zero or invalid     |
| 13     | InvalidBCElementSize     | Block-compressed element size is invalid     |
| 14     | UnsupportedBaseFormat     | Base format not supported      |
| 20     | InvalidClusterRange     | Cluster count parameters are out of range     |
| 21     | InvalidLossRange     |Loss bounds are invalid (min > max, or out of [0,1])    |
| 30     | ClusteredSizeMismatch     | Internal error: clustered data size mismatch     |
| 31     | ModesSizeMismatch     | Internal error: modes data size mismatch     |
| 32     | UnsupportedFormatNotImplemented     |Format is not implemented yet      |
| 40     | InternalException     | Internal exception occurred during processing     |
| 50     | UnknownError     | Unknown error    |

# Credits

---

The GACL library is the work of Richard Meyer, Meredith Green, Paul Edelstein and Zuoming Shi, with further contributions from Di Tang, Simon Craddick, Danny Chen, and Adeline Braun.
