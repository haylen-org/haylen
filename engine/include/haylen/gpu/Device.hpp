#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/InplaceFunction.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/CaptureTool.hpp"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu {

// The graphics device of the RHI of Haylen: the buffers, images, samplers, programs and pipelines that the renderers of the engine create, and the passes, draws and dispatches they record, with no type of the graphics API behind it. Each graphics API has its device, which draws into the surface of the window the platform opened, and the renderers of every dimension share it. Every method runs on the frame thread. Methods that create an object throw `std::runtime_error` with a clear sentence when the device has no room for it or rejects it.
class Device {
  public:
    // Whether the programs of the language read storage buffers, which every language but `Glsl300es` and `None` does.
    [[nodiscard]] static constexpr bool readsStorageBuffers(Language language) noexcept {
        return language != Language::Glsl300es && language != Language::None;
    }

    // The formats of images. The depth formats belong to depth and stencil attachments, and a device that lacks `Depth24Stencil8` gives `Depth32FloatStencil8` its place. The block compressed formats of the BC, ETC2, EAC and ASTC families hold blocks of pixels that a device samples as they are, which images take only as textures and never as attachments, and the `Hdr` formats of ASTC hold the blocks of its HDR profile.
    enum class PixelFormat : std::uint8_t {
        R8,
        Rg8,
        Rgba8,
        Rgba8Srgb,
        Bgra8,
        Rgb10A2,
        Rg11B10Float,
        R16Float,
        Rg16Float,
        Rgba16Float,
        R32Float,
        Rg32Float,
        Rgba32Float,
        Depth16,
        Depth32Float,
        Depth24Stencil8,
        Depth32FloatStencil8,
        Bc1,
        Bc1Srgb,
        Bc2,
        Bc2Srgb,
        Bc3,
        Bc3Srgb,
        Bc4,
        Bc4Snorm,
        Bc5,
        Bc5Snorm,
        Bc6hUfloat,
        Bc6hFloat,
        Bc7,
        Bc7Srgb,
        Etc2Rgb8,
        Etc2Rgb8Srgb,
        Etc2Rgb8A1,
        Etc2Rgb8A1Srgb,
        Etc2Rgba8,
        Etc2Rgba8Srgb,
        EacR11,
        EacR11Snorm,
        EacRg11,
        EacRg11Snorm,
        Astc4x4,
        Astc4x4Srgb,
        Astc4x4Hdr,
        Astc5x4,
        Astc5x4Srgb,
        Astc5x4Hdr,
        Astc5x5,
        Astc5x5Srgb,
        Astc5x5Hdr,
        Astc6x5,
        Astc6x5Srgb,
        Astc6x5Hdr,
        Astc6x6,
        Astc6x6Srgb,
        Astc6x6Hdr,
        Astc8x5,
        Astc8x5Srgb,
        Astc8x5Hdr,
        Astc8x6,
        Astc8x6Srgb,
        Astc8x6Hdr,
        Astc8x8,
        Astc8x8Srgb,
        Astc8x8Hdr,
        Astc10x5,
        Astc10x5Srgb,
        Astc10x5Hdr,
        Astc10x6,
        Astc10x6Srgb,
        Astc10x6Hdr,
        Astc10x8,
        Astc10x8Srgb,
        Astc10x8Hdr,
        Astc10x10,
        Astc10x10Srgb,
        Astc10x10Hdr,
        Astc12x10,
        Astc12x10Srgb,
        Astc12x10Hdr,
        Astc12x12,
        Astc12x12Srgb,
        Astc12x12Hdr,
    };

    static constexpr std::size_t kPixelFormatCount = 83;

    // The formats of vertex attributes. The normalized and float formats feed float inputs of the shader, from 0 to 1 for an unsigned one and from -1 to 1 for a signed one, and `UByte4`, `Short2`, `UShort4` and `UInt` feed integer inputs. `UInt1010102Normalized` packs three values of 10 bits from the lowest bit on and a fourth one of 2 bits into one word. Every graphics API has every one of them.
    enum class VertexFormat : std::uint8_t {
        Float,
        Float2,
        Float3,
        Float4,
        Half2,
        Half4,
        UByte4,
        UByte4Normalized,
        Byte4Normalized,
        Short2,
        Short2Normalized,
        UShort2Normalized,
        Short4Normalized,
        UShort4,
        UShort4Normalized,
        UInt,
        UInt1010102Normalized,
    };

    // The bytes that one value of a vertex format takes.
    [[nodiscard]] static constexpr int getSize(VertexFormat format) noexcept {
        switch (format) {
        case VertexFormat::Float2:
        case VertexFormat::Half4:
        case VertexFormat::Short4Normalized:
        case VertexFormat::UShort4:
        case VertexFormat::UShort4Normalized:
            return 8;
        case VertexFormat::Float3:
            return 12;
        case VertexFormat::Float4:
            return 16;
        case VertexFormat::Float:
        case VertexFormat::Half2:
        case VertexFormat::UByte4:
        case VertexFormat::UByte4Normalized:
        case VertexFormat::Byte4Normalized:
        case VertexFormat::Short2:
        case VertexFormat::Short2Normalized:
        case VertexFormat::UShort2Normalized:
        case VertexFormat::UInt:
        case VertexFormat::UInt1010102Normalized:
            break;
        }

        return 4;
    }

    enum class Primitive : std::uint8_t {
        Triangles,
        TriangleStrip,
        Lines,
        LineStrip,
        Points,
    };

    enum class IndexType : std::uint8_t {
        None,
        Uint16,
        Uint32,
    };

    enum class BlendFactor : std::uint8_t {
        Zero,
        One,
        SourceColor,
        OneMinusSourceColor,
        SourceAlpha,
        OneMinusSourceAlpha,
        DestinationColor,
        OneMinusDestinationColor,
        DestinationAlpha,
        OneMinusDestinationAlpha,
        SourceAlphaSaturated,
        BlendColor,
        OneMinusBlendColor,
    };

    enum class BlendOperation : std::uint8_t {
        Add,
        Subtract,
        ReverseSubtract,
        Minimum,
        Maximum,
    };

    // The channels a pipeline writes into a color target, as bits.
    enum class ColorMask : std::uint8_t {
        None = 0,
        Red = 1,
        Green = 2,
        Blue = 4,
        Alpha = 8,
        Rgb = 7,
        All = 15,
    };

    enum class CompareFunction : std::uint8_t {
        Never,
        Less,
        Equal,
        LessEqual,
        Greater,
        NotEqual,
        GreaterEqual,
        Always,
    };

    enum class StencilOperation : std::uint8_t {
        Keep,
        Zero,
        Replace,
        IncrementClamp,
        DecrementClamp,
        Invert,
        IncrementWrap,
        DecrementWrap,
    };

    enum class CullMode : std::uint8_t {
        None,
        Front,
        Back,
    };

    enum class FrontFace : std::uint8_t {
        CounterClockwise,
        Clockwise,
    };

    enum class Filter : std::uint8_t {
        Nearest,
        Linear,
    };

    // How a sampler reads coordinates outside the image, where `ClampToBorder` reads the border color of the sampler and needs `Capabilities::borderColors`.
    enum class Wrap : std::uint8_t {
        ClampToEdge,
        Repeat,
        MirroredRepeat,
        ClampToBorder,
    };

    // The border colors that every graphics API with border colors has.
    enum class BorderColor : std::uint8_t {
        TransparentBlack,
        OpaqueBlack,
        OpaqueWhite,
    };

    // The stages of programs: the vertex and fragment stages of a render program, and the one stage of a compute program.
    enum class Stage : std::uint8_t {
        Vertex,
        Fragment,
        Compute,
    };

    // The stages of a program that read a uniform block: one of the stages of a render program or both where both declare the block the same way, or the stage of a compute program.
    struct Stages {
        bool vertex = false;
        bool fragment = false;
        bool compute = false;

        [[nodiscard]] constexpr bool has(Stage stage) const noexcept {
            switch (stage) {
            case Stage::Vertex:
                return vertex;
            case Stage::Fragment:
                return fragment;
            case Stage::Compute:
                return compute;
            }

            return false;
        }

        friend constexpr bool operator==(const Stages&, const Stages&) = default;
    };

    // The types of images: a flat image, an array of flat layers, a volume of slices, a cube of six square faces, and an array of cubes, whose layers hold six faces for each cube and which needs `Capabilities::cubeArrays`.
    enum class TextureType : std::uint8_t {
        Flat,
        Array,
        Volume,
        Cube,
        CubeArray,
    };

    enum class SampleType : std::uint8_t {
        Float,
        UnfilterableFloat,
        Depth,
        SignedInteger,
        UnsignedInteger,
    };

    enum class SamplerType : std::uint8_t {
        Filtering,
        NonFiltering,
        Comparison,
    };

    // How the contents of a buffer change. An immutable buffer keeps the data it was made with. A dynamic buffer keeps its contents and takes new bytes for ranges of it through `writeBuffer` and `copyBuffer` between passes, which the passes after them read and the passes before them never see. A stream buffer takes new contents every frame through `writeBuffer` and holds in a frame only what that frame wrote into it, such as the vertices of the draws of the frame.
    enum class BufferUpdate : std::uint8_t {
        Immutable,
        Dynamic,
        Stream,
    };

    // What a buffer serves as: the vertices and the indices of draws, the bytes of uniform blocks, the storage buffers that stages read and compute programs write, the arguments of indirect draws and dispatches, and the source and the destination of copies, where reading it back is a copy too. A uniform buffer is no vertex, index, storage or indirect buffer too, since Direct3D 11 binds a constant buffer as nothing else, and an index buffer is no vertex buffer, since WebGL2 binds a buffer of indices only to copies. Storage needs a device whose stages read storage buffers, `Capabilities::hasStorageBuffers`, or that runs compute programs, holds whole words of 4 bytes and is immutable or dynamic, never a stream, and only a dynamic one takes the writes of compute programs, while indirect arguments need `Capabilities::indirectBuffers`.
    struct BufferUsage {
        bool vertex = false;
        bool index = false;
        bool uniform = false;
        bool storage = false;
        bool indirect = false;
        bool copySource = false;
        bool copyDestination = false;

        friend bool operator==(const BufferUsage&, const BufferUsage&) = default;
    };

    // A texture keeps the pixels it was made with, a dynamic image of any type takes new pixels for regions of a mip level and a layer of it through `writeImages`, a render target is a color attachment of offscreen passes that draws sample later, a depth stencil image is the depth and stencil attachment of offscreen passes, and a storage image is a flat, array or volume image of one sample that compute programs write a mip level at a time through storage image slots and that draws and compute programs sample later, of a format whose `FormatSupport::storage` holds on a device with `Capabilities::compute`. Dynamic images, render targets and storage images of a format whose `FormatSupport::mipmaps` holds fill their smaller mip levels from their first one through `generateMipmaps`. A dynamic image of a block compressed format takes its blocks through `copyBlocks` alone, holds no value in a mip level and a layer until a copy wrote them, and needs a format whose `FormatSupport::blockCopies` holds. A shading rate image is a flat image of `PixelFormat::R8` of one mip level that takes its bytes through `copyBlocks` alone and that only the `shadingRates` of passes read, on a device with a `Capabilities::shadingRateTile`: each byte is the size of the pixels that the fragment stage shades in one tile of the pass, the exponent of the width in its bits 2 and 3 and the exponent of the height in its bits 0 and 1, so 0 shades every pixel, 1 one pixel for two rows, 4 one for two columns and 5 one for two of each, the largest that the engine writes, and a new image shades every pixel.
    enum class ImageKind : std::uint8_t {
        Texture,
        Dynamic,
        RenderTarget,
        DepthStencil,
        Storage,
        ShadingRate,
    };

    enum class Load : std::uint8_t {
        Clear,
        Keep,
        DontCare,
    };

    // Whether a pass keeps what it drew into an attachment once it ends, which tile GPUs skip writing back to memory when the pass discards it.
    enum class Store : std::uint8_t {
        Store,
        Discard,
    };

    // How a depth resolve turns the samples of each pixel into one depth: the depth of its first sample, the smallest of them or the largest of them.
    enum class DepthResolve : std::uint8_t {
        SampleZero,
        Min,
        Max,
    };

    // The handles of the objects of a device, whose id 0 names nothing.
    struct Buffer {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Buffer, Buffer) = default;
    };

    struct Image {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Image, Image) = default;
    };

    struct Sampler {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Sampler, Sampler) = default;
    };

    struct Program {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Program, Program) = default;
    };

    struct Pipeline {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Pipeline, Pipeline) = default;
    };

    struct Bundle {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(Bundle, Bundle) = default;
    };

    struct QuerySet {
        std::uint64_t id = 0;
        [[nodiscard]] bool isValid() const noexcept {
            return id != 0;
        }
        friend bool operator==(QuerySet, QuerySet) = default;
    };

    static constexpr std::size_t kMaxVertexBuffers = 4;
    static constexpr std::size_t kMaxColorTargets = 4;
    static constexpr std::size_t kMaxBlocks = 8;
    static constexpr std::size_t kMaxStorageBuffers = 8;

    // The most occlusion queries of a set, which every graphics API with such queries takes.
    static constexpr int kMaxQueries = 4096;

    // The fewest storage buffers that each stage of a device whose language reads storage buffers reads, which every device of a desktop and every Vulkan, Metal, Direct3D and WebGPU device meets, so an OpenGL ES device that reads fewer runs the language without them.
    static constexpr int kMinStorageBuffers = 4;
    static constexpr std::size_t kMaxTextures = 32;
    static constexpr std::size_t kMaxSamplers = 12;
    static constexpr std::size_t kMaxStorageImages = 4;
    static constexpr std::size_t kMaxAttributes = 16;

    // The views that a pass of several views draws at once, such as the two eyes of a headset, which the vertex stages of programs that require `multiview` read as `gl_ViewIndex`.
    static constexpr int kMultiviewViews = 2;

    // The offsets of the uniform buffers that blocks read are multiples of this many bytes, the strictest alignment of the graphics APIs.
    static constexpr std::size_t kUniformBufferAlignment = 256;

    // The rows of blocks that `copyBlocks` reads start at multiples of this many bytes from each other, and the first one at a multiple of `kBlockOffsetAlignment` in its buffer, the strictest alignments of the graphics APIs.
    static constexpr std::size_t kBlockRowAlignment = 256;
    static constexpr std::size_t kBlockOffsetAlignment = 512;

    // The bytes of a record of the arguments of an indirect draw, without indices and with them.
    static constexpr std::size_t kDrawArgumentsSize = 16;
    static constexpr std::size_t kIndexedDrawArgumentsSize = 20;

    // What a device does with one pixel format. A texture of the format is made and sampled with `sample`, filtered linearly through texture slots of the type `SampleType::Float` with `filter`, while the others are sampled only through slots of `SampleType::UnfilterableFloat` with samplers of `SamplerType::NonFiltering`, drawn into as a render target or a depth stencil image with `render`, blended into with `blend`, written by shaders as a storage image with `storage`, and its dynamic images and render targets fill their smaller mip levels on the GPU through `generateMipmaps` with `mipmaps`. The dynamic images of a block compressed format with `blockCopies` take the blocks that compute programs encode through `copyBlocks`. A depth format with `compareFilter` takes samplers with a compare function and linear filters, which blend the comparisons of the four nearest texels, as the soft edges of shadow maps need, while a depth format without it compares through nearest filters alone. The sample counts that its attachments take are bits whose values are the counts, so 5 holds one sample and four, and a multisampled color format also resolves into an image of one sample, while a format that the device does not draw into takes none. The sampled counts are the counts above one of the multisampled images of the format that programs read sample by sample through multisampled texture slots, on a device with `Capabilities::multisampledTextures`, and none elsewhere.
    struct FormatSupport {
        bool sample = false;
        bool filter = false;
        bool render = false;
        bool blend = false;
        bool storage = false;
        bool mipmaps = false;
        bool blockCopies = false;
        bool compareFilter = false;
        std::uint8_t sampleCounts = 0;
        std::uint8_t sampledCounts = 0;

        friend bool operator==(const FormatSupport&, const FormatSupport&) = default;
    };

    // A frame of a video that a producer outside the device made in a buffer of the platform, such as a frame of a camera, a decoder or a renderer of a plugin, which programs sample at the slots of stream frames without a copy of its pixels. The handle is a `CVPixelBufferRef` over an IOSurface for `PixelBuffer`, an `IOSurfaceRef` for `IoSurface`, an `AHardwareBuffer*` for `HardwareBuffer`, the id of a `VideoFrame` of the page for `VideoFrame` and the NT handle of a shared Direct3D 11 texture for `SharedHandle`, while a `DmaBuf` names the file descriptor of its first plane in `handle`, with its `stride`, `offset` and format `modifier`, and of its chroma plane in `chromaHandle`, -1 where both planes share one. The pixels are `Rgba8` or `Bgra8` in one plane, or video in a luma plane and a chroma plane of half the width and height, 8 bits for `Nv12` and the high 10 of 16 bits for `P010`, whose colors follow its `matrix` and `range`, which the slot of a frame converts as a program samples it. A producer names both for every frame of video, except that a buffer of Android may leave either one `Unknown` where its producer does not know it, and the device then takes the one that the driver picks for the buffer, which may also hold its video in a layout of its driver. The `fence` is what the device waits for before it samples the frame, -1 for a frame that its producer finished: a sync file descriptor on Android and Linux or the NT handle of a shared fence of Direct3D, which reaches `fenceValue` once the frame is done, and the device duplicates what it hands its graphics API. The producer keeps the buffer as it is, and the fence open, until the device runs `release`, once on the frame thread when the GPU no longer reads the buffer, or at once when the import fails, so a producer that recycles its buffers, such as a pool of a camera, takes a buffer back only then.
    struct ExternalFrame {
        // Whether the format holds video in a luma and a chroma plane.
        [[nodiscard]] static constexpr bool isVideo(FrameFormat value) noexcept {
            return value == FrameFormat::Nv12 || value == FrameFormat::P010;
        }

        FrameKind kind = FrameKind::PixelBuffer;
        std::uint64_t handle = 0;
        int width = 0;
        int height = 0;
        FrameFormat format = FrameFormat::Rgba8;
        ColorMatrix matrix = ColorMatrix::Unknown;
        ColorRange range = ColorRange::Unknown;
        std::uint32_t stride = 0;
        std::uint32_t offset = 0;
        std::int64_t chromaHandle = -1;
        std::uint32_t chromaStride = 0;
        std::uint32_t chromaOffset = 0;
        std::uint64_t modifier = 0;
        std::int64_t fence = -1;
        std::uint64_t fenceValue = 0;
        core::InplaceFunction<void()> release{};
        std::string_view label{};
        Image kept{};
    };

    // What the device and its graphics API can do, which the renderers read instead of the API. A capability that a device lacks is never used by the engine.
    struct Capabilities {
        // The largest side of a flat image and of the layers of an array, the most layers of an array and of a cube array, the largest side and the most slices of a volume, and the largest side of the faces of a cube and of a cube array, in pixels.
        int maxImageSize = 0;
        int maxArrayLayers = 0;
        int maxVolumeSize = 0;
        int maxCubeSize = 0;

        // Whether images take the type `TextureType::CubeArray` and programs sample them, which OpenGL ES before 3.2 and WebGL2 lack.
        bool cubeArrays = false;

        // Whether `makeView` makes views of ranges of the mip levels and layers of images, which OpenGL ES without a texture view extension and WebGL2 lack.
        bool imageViews = false;

        // Whether programs read the samples of multisampled images one by one through multisampled texture slots, as a resolve of its own does, which OpenGL ES before 3.1 and WebGL2 lack.
        bool multisampledTextures = false;

        // Whether a pass draws depth into a layer after the first of a depth stencil image of an array, a cube or a cube array, which a driver of the table of driver issues lacks.
        bool depthLayers = false;

        // Whether a draw whose pipeline writes no color keeps the depth that its fragment stage writes, which a driver of the table of driver issues lacks.
        bool colorlessFragmentDepth = true;

        // Whether a draw that samples a depth image through a sampler that does not compare keeps the comparisons of its other samplers, which the shadows of 3D need and a driver of the table of driver issues lacks.
        bool depthReadsBesideComparisons = true;

        // The range of depth in clip space that the vertex stages write and the device maps onto the depth of its attachments: `0` to `1` on Metal, Direct3D, Vulkan and WebGPU, and on OpenGL, OpenGL ES and WebGL2 where the driver takes the range through clip control, and `-1` to `1` on those without it, whose projections take the range.
        math::Mat4::DepthRange depthRange = math::Mat4::DepthRange::ZeroToOne;

        // Whether each color target of a pipeline takes a blend and a write mask of its own, rather than all of them those of the first target.
        bool independentBlend = false;

        // The modes of the depth resolves of passes, as bits whose values are 1 shifted left by the value of each `DepthResolve`, 0 on a device without depth resolves, which Direct3D 11, OpenGL, OpenGL ES, WebGL2 and WebGPU lack.
        std::uint8_t depthResolves = 0;

        // Whether transient images take no memory, since tile GPUs keep them in the memory of their tiles for the pass alone, rather than the memory of an image of their size.
        bool memorylessAttachments = false;

        // Whether the GPU is the one of a phone, a tablet, a television or a headset, which shares a small budget of power with the whole device: Metal outside the Mac, Vulkan with lazily allocated memory and OpenGL ES. WebGPU and WebGL2 do not tell it, so it is `false` on a page.
        bool mobileGpu = false;

        // Whether the device measures the time the GPU takes for each frame.
        bool gpuTiming = false;

        // Whether the device measures the time the GPU takes for each pass of a frame, while `setPassTiming` asks for it.
        bool passTiming = false;

        // Whether passes run occlusion queries, which tell whether any sample of the draws between their begin and their end passed the depth and stencil tests.
        bool occlusionQueries = false;

        // The most samples of anisotropic filtering that a sampler takes, 1 on a device without it.
        int maxAnisotropy = 1;

        // The largest bias of the level of detail that a sampler adds, in either direction, 0 on a device whose samplers take no bias.
        float maxLodBias = 0.0F;

        // Whether samplers read a border color outside the image, through `Wrap::ClampToBorder`.
        bool borderColors = false;

        // The most bytes of one buffer of any usage, which also bounds the bytes of a texture that fills with a color. A buffer within it still needs the memory.
        std::size_t maxBufferSize = 0;

        // The most storage buffers that the vertex stage and the fragment stage of a program read, which is 0 in both on a device whose language compiles without storage buffers, such as WebGL2, OpenGL ES 3.0 and an OpenGL ES device that reads fewer than `kMinStorageBuffers` in a stage, and the largest storage buffer that a stage reads, in bytes.
        int maxVertexStorageBuffers = 0;
        int maxFragmentStorageBuffers = 0;
        std::size_t maxStorageBufferSize = 0;

        // Whether buffers serve as the arguments of indirect draws and dispatches, which OpenGL ES 3.0 and WebGL2 lack.
        bool indirectBuffers = false;

        // Whether one indirect draw runs its records of arguments as one command of the graphics API, which Direct3D 12, Vulkan with `multiDrawIndirect` and OpenGL 4.3 do, while the other devices run a command for each record with the same result, and whether a count that the GPU wrote tells how many of the records it draws, which Direct3D 12, Vulkan 1.2 or `VK_KHR_draw_indirect_count` and OpenGL 4.6 or `GL_ARB_indirect_parameters` offer. Without the count, a renderer draws the records that the CPU counted.
        bool multiDrawIndirect = false;
        bool indirectDrawCount = false;

        // Whether the records of indirect draws start their instances at another one than 0, which moves the reads of the vertex buffers that step once for each instance. OpenGL ES without `GL_EXT_base_instance`, a GPU of Vulkan without `drawIndirectFirstInstance` and a browser without the feature `indirect-first-instance` read 0 alone.
        bool indirectFirstInstance = false;

        // Whether a bundle runs as commands that the graphics API recorded once, which WebGPU does through its render bundles, while the other devices run the recorded calls again in each pass that runs the bundle, with the same pixels.
        bool nativeBundles = false;

        // Whether the device runs compute programs, which every device of Metal, Direct3D, Vulkan and WebGPU and of OpenGL 4.3 and OpenGL ES 3.1 or newer does and WebGL2 and OpenGL ES 3.0 do not, with the most storage buffers and storage images that a compute program reads and writes, whether it reads the storage images it writes, which the Apple GPUs before the A11 do not, the most invocations of a workgroup along each axis and in all, and the most workgroups that a dispatch runs along each axis.
        bool compute = false;
        int maxComputeStorageBuffers = 0;
        int maxStorageImages = 0;
        bool readableStorageImages = false;
        std::array<int, 3> maxWorkgroupSize{};
        int maxWorkgroupInvocations = 0;
        int maxWorkgroupCount = 0;

        // Whether programs whose fragment stages require `subgroups` run, with the basic, vote, arithmetic, ballot and shuffle functions of subgroups: Vulkan 1.1 devices that have them in fragment stages, Metal on GPUs of the families Apple 7 and Mac 2 and WebGPU with the feature `subgroups`, while Direct3D 11, Direct3D 12, whose code the shader compiler writes without them, OpenGL, OpenGL ES and WebGL2 lack them.
        bool subgroups = false;

        // Whether passes draw `kMultiviewViews` views at once with programs whose vertex stages require `multiview`: Vulkan, Metal on GPUs with layered rendering, OpenGL and OpenGL ES with `GL_OVR_multiview2`, WebGL2 with `OVR_multiview2` and Direct3D 12 with view instancing on a driver of shader model 6.1, while Direct3D 11 and WebGPU lack them.
        bool multiview = false;

        // Whether the device draws into the textures that `importImage` takes, which every device of a graphics API does, and into the framebuffers of an owner outside it, which only the devices of OpenGL, OpenGL ES and WebGL2 do.
        bool externalImages = false;
        bool externalFramebuffers = false;

        // The kinds and the formats of the frames that `importFrame` takes, as bits whose values are 1 shifted left by the value of each `FrameKind` and `FrameFormat`, 0 on a device that imports none.
        std::uint8_t frameImports = 0;
        std::uint8_t frameFormats = 0;

        // Whether the device draws into images of an owner outside it with the foveation that the owner gives them, which the device of Metal has and the device of Vulkan has on a GPU with maps of the density of fragments.
        bool foveatedImages = false;

        // The side in pixels of the square tiles whose shading rates an image of `ImageKind::ShadingRate` holds, a power of two, or 0 on a device without variable rate shading by an image, which only Direct3D 12 of the second tier of it and Vulkan with `VK_KHR_fragment_shading_rate` have.
        int shadingRateTile = 0;

        // The most bytes of one uniform block of a program, which a uniform buffer feeds or `applyUniforms` takes.
        std::size_t maxUniformBlockSize = 0;

        // What the device does with each pixel format, by `PixelFormat`.
        std::array<FormatSupport, kPixelFormatCount> formats{};

        [[nodiscard]] constexpr const FormatSupport& getFormat(PixelFormat format) const noexcept {
            return formats[static_cast<std::size_t>(format)];
        }
        [[nodiscard]] constexpr bool hasStorageBuffers() const noexcept {
            return maxVertexStorageBuffers > 0 && maxFragmentStorageBuffers > 0;
        }
        [[nodiscard]] constexpr bool hasFrameImport(FrameKind kind) const noexcept {
            return (frameImports & (1U << static_cast<unsigned>(kind))) != 0;
        }
        [[nodiscard]] constexpr bool hasFrameFormat(FrameFormat format) const noexcept {
            return (frameFormats & (1U << static_cast<unsigned>(format))) != 0;
        }
        [[nodiscard]] constexpr bool hasDepthResolve(DepthResolve mode) const noexcept {
            return (depthResolves & (1U << static_cast<unsigned>(mode))) != 0;
        }
        [[nodiscard]] constexpr FormatSupport& getFormat(PixelFormat format) noexcept {
            return formats[static_cast<std::size_t>(format)];
        }

        // Whether a render target or a depth stencil image of the format takes the sample count, which is one of the bits of the `sampleCounts` of its `FormatSupport`.
        [[nodiscard]] constexpr bool takesSamples(PixelFormat format, int sampleCount) const noexcept {
            return sampleCount > 0 && std::has_single_bit(static_cast<unsigned>(sampleCount)) && (getFormat(format).sampleCounts & static_cast<unsigned>(sampleCount)) != 0;
        }

        friend bool operator==(const Capabilities&, const Capabilities&) = default;
    };

    // A buffer of the size, or of the size of its data, with at least one usage. An immutable buffer comes with its data and is no copy destination, and the others may start with it. A stream buffer is never the source or the destination of a copy, since each frame holds its own contents.
    // The `kept` of each description names the handle that the object had on a lost device, as `continueHandles` explains, or none for a new object.
    struct BufferDesc {
        std::size_t size = 0;
        std::span<const std::byte> data{};
        BufferUsage usage{};
        BufferUpdate update = BufferUpdate::Immutable;
        std::string_view label{};
        Buffer kept{};
    };

    // The pixels of a texture come with the image, one span per mip level from the largest, each holding every layer of its level, and the other kinds start without pixels. The layers count the slices of a volume, the layers of an array, the six faces of a cube and six faces for each cube of a cube array, in the order +X, -X, +Y, -Y, +Z and -Z. A transient image is a flat render target or depth stencil image of one mip level and one layer whose contents never leave the pass that draws into it, which takes no memory on a device with `Capabilities::memorylessAttachments`: each pass clears it or leaves it undefined and discards it, and nothing samples it, views it, resolves into it or reads it back.
    struct ImageDesc {
        TextureType type = TextureType::Flat;
        int width = 0;
        int height = 0;
        int layers = 1;
        int mipLevels = 1;
        int sampleCount = 1;
        PixelFormat format = PixelFormat::Rgba8;
        ImageKind kind = ImageKind::Texture;
        bool transient = false;
        std::span<const std::span<const std::byte>> levels{};
        std::string_view label{};
        Image kept{};
    };

    // A view of a range of the mip levels and layers of an image that is no view, which draws sample as a texture of the type of the view, while attachments name the mip level and the layer of the image itself. A view takes the type of its image, or `TextureType::Array` for faces of a cube or a cube array. The layers count faces as the image does, so a cube view takes six of them and a cube array view whole cubes from a layer that is a multiple of six. A volume view takes every slice, so `baseLayer` is 0 and `layers` the slices of the volume. A multisampled image has no views. Views need `Capabilities::imageViews`.
    struct ViewDesc {
        Image image{};
        TextureType type = TextureType::Flat;
        int baseMipLevel = 0;
        int mipLevels = 1;
        int baseLayer = 0;
        int layers = 1;
        std::string_view label{};
        Image kept{};
    };

    // The filters, the wrap of each axis with the border color that `Wrap::ClampToBorder` reads, the levels of detail that lookups stay within with the bias they add, the most samples of anisotropic filtering and an optional compare function, within the capabilities of the device and with linear filters for anisotropy.
    struct SamplerDesc {
        Filter minification = Filter::Linear;
        Filter magnification = Filter::Linear;
        Filter mipmap = Filter::Nearest;
        Wrap wrapU = Wrap::ClampToEdge;
        Wrap wrapV = Wrap::ClampToEdge;
        Wrap wrapW = Wrap::ClampToEdge;
        float minLod = 0.0F;
        float maxLod = 1000.0F;
        float lodBias = 0.0F;
        int maxAnisotropy = 1;
        std::optional<CompareFunction> compare{};
        BorderColor borderColor = BorderColor::TransparentBlack;
        std::string_view label{};
        Sampler kept{};
    };

    // An image of the graphics API that something outside the device owns and hands it to draw into, such as the image of an eye that an XR runtime gives a frame: a texture, a layer of an array of textures or a face of a cube texture, of a color or a depth format, or on OpenGL, OpenGL ES and WebGL2 a framebuffer whose attachments its owner keeps. The handle is the name of the texture or the framebuffer on OpenGL, OpenGL ES and WebGL2, an `id<MTLTexture>` on Metal, a `VkImage` on Vulkan, an `ID3D11Texture2D` or an `ID3D12Resource` on Direct3D and a `WGPUTexture` on WebGPU. The layer of a cube names its face in the order positive x, negative x, positive y, negative y, positive z and negative z of its six layers. A color image is a render target and a depth image a depth stencil image of one mip level, which passes draw into and nothing samples, views or reads back, and a framebuffer is the one attachment of the passes that draw into it, which draw into the depth that its owner keeps. The foveation, 0 for none, is the object of the graphics API by which every pass that draws into the image shades fewer pixels away from where the person looks, with `Capabilities::foveatedImages`: an `id<MTLRasterizationRateMap>` on Metal, whose screen size is the size of the image while its texture holds fewer pixels, and on Vulkan the `VkImage` of a map of density in the format `VK_FORMAT_R8G8_UNORM`, with a layer for each layer of the image, which its owner keeps in the layout `VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT`, so passes draw into the image as into an image of its whole size on both.
    struct ExternalImage {
        enum class Kind : std::uint8_t {
            Texture,
            Cube,
            Framebuffer,
        };

        Kind kind = Kind::Texture;
        std::uint64_t handle = 0;
        int width = 0;
        int height = 0;
        int layer = 0;
        int layers = 1;
        PixelFormat format = PixelFormat::Rgba8;
        std::uint64_t foveation = 0;
        std::string_view label{};
        Image kept{};
    };

    // One stage of a program in the language of the device, with the source it runs and its entry point, and the profile that HLSL compiles it for. SPIR-V and DXIL come as the bytes of the module, and the language of a port as the bytes its shader tool wrote.
    struct StageCode {
        std::string_view source{};
        std::span<const std::byte> bytecode{};
        std::string_view entry{};
        std::string_view profile{};
    };

    // A uniform block of a program at its bind slot, with the stages that read it, at least one, the binding number that the language of the device gives it in each of them and its descriptor set or bind group where the language has them. The OpenGL languages find a block by its name, `glslName`, and bind it to the binding point of its slot.
    struct BlockBinding {
        int slot = 0;
        Stages stages{.vertex = true};
        std::uint32_t size = 0;
        int binding = 0;
        int set = 0;
        std::string_view glslName{};
    };

    // A storage buffer of a program at its bind slot, with the bytes of its members before the array without a size that may end it, the bytes of each element of that array, or 0 without one, and the binding number and the descriptor set or bind group that the language of the device gives it. A render program reads it and needs a device whose language reads storage buffers, and a compute program reads it or, when it is writable, also writes it.
    struct StorageBinding {
        int slot = 0;
        Stage stage = Stage::Vertex;
        std::uint32_t size = 0;
        std::uint32_t stride = 0;
        int binding = 0;
        int set = 0;
        bool writable = false;
    };

    // A storage image of a compute program at its bind slot, which the program writes, and reads too when it is readable, which only an image of `R32Float` is, through the format of the image and the type of the slot, flat, array or volume, with the binding number and the descriptor set or bind group that the language of the device gives it. The OpenGL languages bind it to the image unit of its binding number.
    struct StorageImageBinding {
        int slot = 0;
        TextureType type = TextureType::Flat;
        PixelFormat format = PixelFormat::Rgba8;
        bool readable = false;
        int binding = 0;
        int set = 0;
    };

    // A texture slot of a program. A multisampled slot reads a flat multisampled image sample by sample, never through a filter, so its sample type is `UnfilterableFloat` or an integer one, and it needs `Capabilities::multisampledTextures`.
    struct TextureBinding {
        int slot = 0;
        Stage stage = Stage::Fragment;
        TextureType type = TextureType::Flat;
        SampleType sampleType = SampleType::Float;
        bool multisampled = false;
        int binding = 0;
        int set = 0;
    };

    struct SamplerBinding {
        int slot = 0;
        Stage stage = Stage::Fragment;
        SamplerType type = SamplerType::Filtering;
        int binding = 0;
        int set = 0;
    };

    // A texture and a sampler that the OpenGL languages combine into one sampler object under the name.
    struct TexturePair {
        Stage stage = Stage::Fragment;
        int texture = 0;
        int sampler = 0;
        std::string_view glslName{};
    };

    // A stream frame of a program, which samples an image that `importFrame` made, or another flat image of floats, at the texture slot `texture` of its stage at its base level. The device binds what the language reads: in MSL, HLSL and the OpenGL languages, whose frames have `planes`, the luma of a frame of video, or the one plane of any other image, at that slot, its chroma, or that plane again, at the texture slot `chroma` and its conversion at the uniform block `conversion`, which the program lists among its textures and blocks and the bindings leave empty, while SPIR-V reads a combined image sampler and WGSL an external texture at that slot. An image that `importFrame` made samples only at the slot of a frame.
    struct FrameBinding {
        struct Planes {
            int chroma = 0;
            int conversion = 0;
        };

        Stage stage = Stage::Fragment;
        int texture = 0;
        std::optional<Planes> planes{};
    };

    // A vertex input of a program, which HLSL reads through the semantic `TEXCOORD` with the location as its index and OpenGL by its name.
    struct Attribute {
        int location = 0;
        std::string_view name{};
    };

    // A render program runs its vertex and fragment stages, and a compute program its compute stage alone, in workgroups of the size that its code declares and that the program repeats, whose bindings all lie in the compute stage. Only a compute program takes storage images and writable storage buffers. A render program whose vertex stage requires `multiview` draws `kMultiviewViews` views, on a device with `Capabilities::multiview`, and every other program one. The bits of `constants` are the ids of the boolean specialization constants that the program sets to true, which the code of Metal, WGSL and SPIR-V declares as function constants, overrides and specialization constants that are false unless a device sets them, so the programs that share one code each specialize it, while the code of the other languages holds the values already and their devices leave them.
    struct ProgramDesc {
        StageCode vertex{};
        StageCode fragment{};
        StageCode compute{};
        std::array<int, 3> workgroupSize{1, 1, 1};
        std::span<const Attribute> attributes{};
        std::span<const BlockBinding> blocks{};
        std::span<const StorageBinding> storageBuffers{};
        std::span<const StorageImageBinding> storageImages{};
        std::span<const TextureBinding> textures{};
        std::span<const SamplerBinding> samplers{};
        std::span<const TexturePair> pairs{};
        std::span<const FrameBinding> frames{};
        int views = 1;
        std::uint64_t constants = 0;
        std::string_view label{};
        Program kept{};

        [[nodiscard]] bool isCompute() const noexcept {
            return !compute.entry.empty();
        }
    };

    struct VertexBufferLayout {
        int stride = 0;
        bool perInstance = false;
    };

    // Where an attribute lies in each vertex of its buffer. The strides and the offsets are multiples of 4 bytes, and a value ends within the stride of its buffer, as the strictest graphics APIs ask.
    struct VertexAttribute {
        int location = 0;
        int buffer = 0;
        int offset = 0;
        VertexFormat format = VertexFormat::Float;
    };

    struct Blend {
        bool enabled = false;
        BlendFactor sourceColor = BlendFactor::One;
        BlendFactor destinationColor = BlendFactor::Zero;
        BlendOperation colorOperation = BlendOperation::Add;
        BlendFactor sourceAlpha = BlendFactor::One;
        BlendFactor destinationAlpha = BlendFactor::Zero;
        BlendOperation alphaOperation = BlendOperation::Add;

        friend bool operator==(const Blend&, const Blend&) = default;
    };

    struct ColorTarget {
        PixelFormat format = PixelFormat::Rgba8;
        ColorMask writeMask = ColorMask::All;
        Blend blend{};
    };

    struct StencilFace {
        CompareFunction compare = CompareFunction::Always;
        StencilOperation fail = StencilOperation::Keep;
        StencilOperation depthFail = StencilOperation::Keep;
        StencilOperation pass = StencilOperation::Keep;

        friend bool operator==(const StencilFace&, const StencilFace&) = default;
    };

    // The depth and stencil tests of a pipeline, which draw into the depth stencil attachment of the format, or into none when it has no format.
    struct DepthStencil {
        std::optional<PixelFormat> format{};
        CompareFunction depthCompare = CompareFunction::Always;
        bool depthWrite = false;
        bool stencilEnabled = false;
        StencilFace stencilFront{};
        StencilFace stencilBack{};
        std::uint8_t stencilReadMask = 0xFF;
        std::uint8_t stencilWriteMask = 0xFF;
        float depthBias = 0.0F;
        float depthBiasSlope = 0.0F;
    };

    // A pipeline that draws into the swapchain takes the color format, the depth format and the sample count of the swapchain, whatever its targets name, and the others draw into the attachments their formats and sample count describe. A pipeline without color targets draws depth alone, such as into a shadow map, and names the format of its depth stencil attachment. A device without `independentBlend` applies the blend and the write mask of the first color target to all of them. A pipeline that names a queue compiles in the background and the device returns at once, so it draws only once `getPipelineState` answers `Ready`: Metal and WebGPU compile the pipelines that a renderer makes together side by side on threads of the system, Vulkan and Direct3D 12 compile them on the queue, OpenGL lets the driver finish the program where it has `KHR_parallel_shader_compile`, and a device without any of these compiles it at once. The queue must live until the pipeline compiled or the queue stopped. A pipeline without a queue compiles when it is made, and one of the swapchain never names a queue. A pipeline with `alphaToCoverage` draws into several samples, so one of the swapchain asks for it only where the swapchain has them. The draws of a pipeline with `coarseShading` take the shading rates of the image of their pass, and the draws of every other pipeline, or in a pass without such an image, shade every pixel.
    struct PipelineDesc {
        Program program{};
        std::span<const VertexBufferLayout> buffers{};
        std::span<const VertexAttribute> attributes{};
        Primitive primitive = Primitive::Triangles;
        IndexType indexType = IndexType::None;
        std::span<const ColorTarget> colors{};
        DepthStencil depthStencil{};
        CullMode cullMode = CullMode::None;
        FrontFace frontFace = FrontFace::CounterClockwise;
        int sampleCount = 1;
        bool alphaToCoverage = false;
        bool swapchain = false;
        bool coarseShading = false;
        core::SerialQueue* compileQueue = nullptr;
        std::string_view label{};
        Pipeline kept{};
    };

    // How far a device came with a pipeline: `Compiling` while it compiles in the background, `Ready` once a pass may apply it, and `Failed` when its compilation failed, after the device logged why.
    enum class PipelineState : std::uint8_t {
        Ready,
        Compiling,
        Failed,
    };

    // How far a device came with the stages of a program that `prepareProgram` started, which any copy tells. A preparation of its own has nothing to wait for, such as that of a device that compiles its stages when a pipeline is made.
    class Preparation final {
      public:
        Preparation() = default;
        explicit Preparation(std::function<bool()> finished) : done(std::move(finished)) {}

        // Whether making the program waits for no stage any more, also when one of them failed, whose reason `makeProgram` then gives.
        [[nodiscard]] bool isDone() const {
            return !done || done();
        }

      private:
        std::function<bool()> done;
    };

    // How many pipelines a device made: those that the driver compiled, and those that it took from the pipelines it had, which an earlier run of the app kept. A driver that does not tell the two apart counts every pipeline as compiled.
    struct PipelineCounts {
        std::uint64_t compiled = 0;
        std::uint64_t restored = 0;

        friend bool operator==(const PipelineCounts&, const PipelineCounts&) = default;
    };

    // A compute pipeline runs a compute program, which a device without `Capabilities::compute` never makes. One that names a queue compiles in the background by the same rules as a `PipelineDesc`, so it runs a dispatch only once `getPipelineState` answers `Ready`, and one without a queue compiles when it is made.
    struct ComputePipelineDesc {
        Program program{};
        core::SerialQueue* compileQueue = nullptr;
        std::string_view label{};
        Pipeline kept{};
    };

    // A color attachment of an offscreen pass, at a mip level and a layer of its image, with the image of one sample that resolves a multisampled attachment into a mip level and a layer of its own when the pass ends. The layer of a volume is its slice at that mip level.
    struct ColorAttachment {
        Image image{};
        int mipLevel = 0;
        int layer = 0;
        Load load = Load::Clear;
        Store store = Store::Store;
        math::Color clear = math::Color::transparent();
        Image resolve{};
        int resolveMipLevel = 0;
        int resolveLayer = 0;
    };

    // The depth and stencil attachment of an offscreen pass, at a mip level and a layer of its image, such as one cascade of an array of shadow maps or one face of a cube of shadows. A layer after the first needs `Capabilities::depthLayers`. A multisampled depth of a format without stencil resolves into a mip level and a layer of a depth stencil image of one sample and the same format when the pass ends, by a mode of `Capabilities::depthResolves`, since Vulkan resolves the stencil of a format that has it with the depth unless the GPU resolves them apart.
    struct DepthStencilAttachment {
        Image image{};
        int mipLevel = 0;
        int layer = 0;
        Load depthLoad = Load::Clear;
        Store depthStore = Store::Discard;
        float clearDepth = 1.0F;
        Load stencilLoad = Load::Clear;
        Store stencilStore = Store::Discard;
        std::uint8_t clearStencil = 0;
        Image resolve{};
        int resolveMipLevel = 0;
        int resolveLayer = 0;
        DepthResolve resolveMode = DepthResolve::SampleZero;
    };

    // A pass draws into the swapchain of a surface when it names no attachment, the window for the surface 0 or a surface that `addSurface` made, clearing its color, depth and stencil as its loads say. The swapchain passes of a frame into one surface follow one another, since a device may present a surface once a pass into another surface leaves it. A swapchain pass that keeps the contents keeps the depth, the stencil and the multisampled color only when it directly follows the swapchain pass of the same surface whose contents it keeps, with no debug group pushed or popped and no write into a dynamic buffer or copy of buffers between them. After an offscreen pass, a debug group, such a write or a copy between them, a window of one sample keeps its color alone, and a multisampled window keeps no color, so a renderer of a multisampled window draws the offscreen passes of a frame before its swapchain passes. An offscreen pass of `kMultiviewViews` views draws each draw into the layer of every attachment and the layer after it, one for each view, so its attachments are layers of arrays, cubes or cube arrays of one sample without resolves, and only the pipelines of programs of as many views draw in it.
    struct PassDesc {
        std::span<const ColorAttachment> colors{};
        std::optional<DepthStencilAttachment> depthStencil{};
        Load load = Load::Clear;
        math::Color clear = math::Color::transparent();
        float clearDepth = 1.0F;
        std::uint8_t clearStencil = 0;
        std::string_view label{};
        int surface = 0;
        int views = 1;

        // The set whose occlusion queries the pass runs, or none. Only a pass into images of one view runs queries, since Metal draws the swapchain passes of a surface that follow one another as one pass, whose queries share one set, and the graphics APIs count the samples of several views in different ways.
        QuerySet queries{};

        // The image of the shading rates of the pass, or none, which holds a byte for each tile of `Capabilities::shadingRateTile` pixels of the pass from its first row and column on, and may hold more. Only an offscreen pass of one view into images of the device takes one.
        Image shadingRates{};
    };

    // A set of occlusion queries, from 1 to `kMaxQueries` of them.
    struct QuerySetDesc {
        int count = 1;
        std::string_view label{};
        QuerySet kept{};
    };

    // The time that the GPU took for a pass or a compute pass of a frame, with the label of its description. The GPU overlaps the work of the passes that follow one another, so the time of a pass counts from the end of the pass before it. A device that draws a swapchain pass that keeps what the one right before it drew as part of that one counts its time there. The number of the frame grows with each frame that the device commits, measured or not, so a reader tells a new time from one that it already read, and it starts again with the device that replaces a lost one.
    struct PassTime {
        std::string_view label{};
        bool compute = false;
        double seconds = 0.0;
        std::uint64_t frame = 0;
    };

    // The seconds that the GPU took for a frame, with the number of the frame as in `PassTime`.
    struct GpuFrameTime {
        double seconds = 0.0;
        std::uint64_t frame = 0;
    };

    // A uniform buffer that feeds the uniform block of a slot from an offset that is a multiple of `kUniformBufferAlignment`, with the bytes of the block from there.
    struct BufferRange {
        Buffer buffer{};
        std::size_t offset = 0;

        friend bool operator==(const BufferRange&, const BufferRange&) = default;
    };

    // The buffers, images and samplers that the draws after `applyBindings` read. Each uniform block of the program reads the uniform buffer at its slot when the bindings name one there, and otherwise the bytes that `applyUniforms` gives its slot. Each storage buffer of the program reads the whole storage buffer at its slot, which holds at least the bytes of its members before its array without a size and one record of that array. The offset into a vertex buffer is a multiple of 4 and the offset into the index buffer a multiple of the size of an index, as Metal and WebGPU ask.
    struct Bindings {
        std::array<Buffer, kMaxVertexBuffers> vertexBuffers{};
        std::array<int, kMaxVertexBuffers> vertexOffsets{};
        Buffer indexBuffer{};
        int indexOffset = 0;
        std::array<BufferRange, kMaxBlocks> uniformBuffers{};
        std::array<Buffer, kMaxStorageBuffers> storageBuffers{};
        std::array<Image, kMaxTextures> textures{};
        std::array<Sampler, kMaxSamplers> samplers{};

        friend bool operator==(const Bindings&, const Bindings&) = default;
    };

    // A mip level of a storage image that a compute program writes through a storage image slot.
    struct StorageImage {
        Image image{};
        int mipLevel = 0;

        friend bool operator==(const StorageImage&, const StorageImage&) = default;
    };

    // The buffers, images and samplers that the dispatches after `applyComputeBindings` read and write. Each uniform block of the program reads the uniform buffer at its slot, which a compute pass always names, each storage buffer of the program reads, and writes when it is writable, the whole storage buffer at its slot, and each storage image of the program a mip level of the storage image at its slot, which no texture of the bindings samples at once.
    struct ComputeBindings {
        std::array<BufferRange, kMaxBlocks> uniformBuffers{};
        std::array<Buffer, kMaxStorageBuffers> storageBuffers{};
        std::array<StorageImage, kMaxStorageImages> storageImages{};
        std::array<Image, kMaxTextures> textures{};
        std::array<Sampler, kMaxSamplers> samplers{};

        friend bool operator==(const ComputeBindings&, const ComputeBindings&) = default;
    };

    // The draws that one call of `drawIndirect` reads from a buffer of the usage `indirect` that is no stream: `count` records of arguments from `offset` on, each `stride` bytes after the one before it, or right after it for a stride of 0. A record of a pipeline without indices holds four 32-bit counts, the vertices, the instances, the first vertex and the first instance, in `kDrawArgumentsSize` bytes, and a record of a pipeline with indices holds five, the indices, the instances, the first index, a signed base added to each index and the first instance, in `kIndexedDrawArgumentsSize` bytes. The first instance of every record is 0 on a device without `indirectFirstInstance`, and the first index counts from the start of the index buffer, whose offset in the bindings is 0, since OpenGL reads no other. With a count buffer, a 32-bit count at `countOffset` of a buffer of the usage `indirect` that is no stream tells how many of the records the call draws, at most `count`, on a device with `indirectDrawCount`. The offsets and the stride are multiples of 4.
    struct IndirectDraws {
        Buffer arguments{};
        std::size_t offset = 0;
        int count = 1;
        std::size_t stride = 0;
        Buffer countBuffer{};
        std::size_t countOffset = 0;
    };

    // The attachments of the passes that a bundle runs in, which every pipeline that the bundle applies draws into: the swapchain, whatever formats the bundle names, or the formats of its colors and its depth stencil with its sample count and its views.
    struct BundleDesc {
        std::span<const PixelFormat> colors{};
        std::optional<PixelFormat> depthStencil{};
        int sampleCount = 1;
        int views = 1;
        bool swapchain = false;
        std::string_view label{};
    };

    // A rectangle of the pixels of an image, from the first row and the first column of the pixels it was made with.
    struct Region {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;

        // The smallest region that holds both regions.
        [[nodiscard]] constexpr Region merged(Region other) const noexcept {
            const int left = std::min(x, other.x);
            const int top = std::min(y, other.y);
            const int right = std::max(x + width, other.x + other.width);
            const int bottom = std::max(y + height, other.y + other.height);
            return {left, top, right - left, bottom - top};
        }

        // The pixels that both regions hold, a region without pixels when they are apart.
        [[nodiscard]] constexpr Region intersected(Region other) const noexcept {
            const int left = std::max(x, other.x);
            const int top = std::max(y, other.y);
            const int right = std::min(x + width, other.x + other.width);
            const int bottom = std::min(y + height, other.y + other.height);
            return {left, top, std::max(right - left, 0), std::max(bottom - top, 0)};
        }

        [[nodiscard]] constexpr bool isEmpty() const noexcept {
            return width <= 0 || height <= 0;
        }

        friend bool operator==(Region, Region) = default;
    };

    // New pixels for a region of a mip level and a layer of a dynamic image, which replace the pixels of that region and keep the others. The layer of a volume is its slice at that mip level. The pixels hold the rows of the region one after another, `region.width` pixels each with no gap between rows.
    struct ImageWrite {
        Image image{};
        int mipLevel = 0;
        int layer = 0;
        Region region{};
        std::span<const std::byte> pixels{};
    };

    // How many objects of one kind exist, out of the room the device holds for them now.
    struct Pool {
        std::string_view name{};
        int used = 0;
        int size = 0;
    };

    // The tool that captures the frames of the device, which the process loads before the device exists, or `CaptureTool::None` with the sentence that says what is missing and how to get it.
    struct CaptureSupport {
        CaptureTool tool = CaptureTool::None;
        std::string missing{};
    };

    // The range of the swapchains of the device: whether they hold the extended range that `DeviceOptions::extendedRange` asked for when the device was made, so every swapchain pipeline draws into `Rgba16Float`, and the sentence that says why the device makes no swapchain of extended range on this system, empty where it makes one.
    struct DynamicRange {
        bool extended = false;
        std::string missing{};
    };

    // The colors of the swapchains of the device: whether they show the colors of Display P3 that `DeviceOptions::displayP3` asked for when the device was made, and the sentence that says why the device makes no swapchain of Display P3 on this system, empty where it makes one. A swapchain of standard range that shows Display P3 takes encoded colors of Display P3, so whatever draws into it converts the colors of sRGB first, while a swapchain of extended range holds the colors of Display P3 as colors of sRGB below 0 and above 1 and takes them as they are.
    struct Gamut {
        bool displayP3 = false;
        std::string missing{};
    };

    // The object of the graphics API behind an image of the device, its format and the state it rests in between the calls of the device: a `VkImage` with its `VkFormat` and its `VkImageLayout` on Vulkan, an `ID3D12Resource` with its `DXGI_FORMAT` and its `D3D12_RESOURCE_STATES` on Direct3D 12, an `ID3D11Resource` with its `DXGI_FORMAT` on Direct3D 11, an `id<MTLTexture>` with its `MTLPixelFormat` on Metal, the name of a texture or of a renderbuffer of a multisampled image with its internal format on OpenGL, OpenGL ES and WebGL2, and a `WGPUTexture` with its `WGPUTextureFormat` on WebGPU, where the APIs without states rest in 0. A view stands for the object of the image it views, with its own format on the APIs whose views keep one, and a frame of video that a browser hands as an external texture has no texture, so its handle is 0 on WebGPU. The id and the format of the image stand in for both on the null device.
    struct NativeImage {
        std::uint64_t handle = 0;
        std::uint32_t format = 0;
        std::uint32_t state = 0;
    };

    // The object of the graphics API behind a buffer of the device, the bytes before the buffer in it and the state it rests in between the calls of the device: a `VkBuffer` on Vulkan, an `ID3D12Resource` with its `D3D12_RESOURCE_STATES` on Direct3D 12, an `ID3D11Buffer` on Direct3D 11, an `id<MTLBuffer>` on Metal, the name of a buffer on OpenGL, OpenGL ES and WebGL2 and a `WGPUBuffer` on WebGPU, where the APIs without states rest in 0. A buffer that shares a native buffer with others starts at its offset. On Direct3D 12, a buffer that the device never writes between passes shares a resource that promotes from the common state on its own for what reads it, so it rests in 0 and its uses move nothing.
    struct NativeBuffer {
        std::uint64_t handle = 0;
        std::uint64_t offset = 0;
        std::uint32_t state = 0;
    };

    // An image or a buffer of the device that the commands of a native scope use, and the state of the graphics API that the scope asks for it as it begins or leaves it in as it ends: a `VkImageLayout` on Vulkan and a `D3D12_RESOURCE_STATES` on Direct3D 12, while every other API ignores the state.
    struct NativeUse {
        Image image{};
        Buffer buffer{};
        std::uint32_t state = 0;
    };

    // What a native scope hands the code that records into it: the object that records commands, a `VkCommandBuffer` on Vulkan, an `ID3D12GraphicsCommandList` on Direct3D 12, the `ID3D11DeviceContext` of the device on Direct3D 11, an `id<MTLCommandBuffer>` on Metal and a `WGPUCommandEncoder` on WebGPU, while OpenGL, OpenGL ES and WebGL2 record through their context, which is current on the frame thread. Inside a pass, the encoder of the pass, an `id<MTLRenderCommandEncoder>` on Metal and a `WGPURenderPassEncoder` on WebGPU, where the other APIs record the pass into the commands themselves, the target of the pass, the `VkRenderPass` of Vulkan, 0 where its passes render dynamically, the `D3D12_CPU_DESCRIPTOR_HANDLE` of the render target view of the first color of Direct3D 12 and the framebuffer of OpenGL, OpenGL ES and WebGL2, and the native formats of the first color and of the depth and the samples of the pass, so the code makes pipelines that draw into it, where the default framebuffer of a window names no format on OpenGL, OpenGL ES and WebGL2. Outside a pass the fields after the commands are 0, and every field is 0 where the frame records nothing, such as on a lost device or in a swapchain pass whose window shows nothing, where the code records nothing either.
    struct NativeScope {
        std::uint64_t commands = 0;
        std::uint64_t encoder = 0;
        std::uint64_t target = 0;
        std::uint32_t colorFormat = 0;
        std::uint32_t depthFormat = 0;
        int samples = 0;
    };

    // The layout of the pixels that the copy of a render target hands over, whatever the format of the image: four bytes a pixel, which clamp each channel to the range from 0 to 1, or four floats of 32 bits a pixel in the byte order of the machine, which keep each channel as the format stores it, above 1, below 0, infinite or not a number. Both give red, green, blue and alpha in that order, and a channel the format lacks reads as a sampler reads it, zero for color and one for alpha.
    enum class ReadbackLayout : std::uint8_t {
        Rgba8,
        RgbaFloat,
    };

    // A copy to memory the CPU reads, which `poll` hands over once the GPU finished it, and never again. The pixels of a render target come in the `ReadbackLayout` that the read names, from its top row, and a multisampled image is read through its resolve image. The bytes of a buffer come as they are.
    class Readback {
      public:
        virtual ~Readback() = default;
        [[nodiscard]] virtual std::optional<std::vector<std::uint8_t>> poll() = 0;
    };

    Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    virtual ~Device() = default;

    [[nodiscard]] virtual Language getLanguage() const noexcept = 0;
    [[nodiscard]] virtual Api getApi() const noexcept = 0;
    [[nodiscard]] virtual const Capabilities& getCapabilities() const noexcept = 0;

    // The objects of the graphics API that the device draws with, which a runtime that draws with the same GPU takes, such as the XR runtime of the system.
    [[nodiscard]] virtual NativeHandles getNativeHandles() const noexcept = 0;

    // The native object of an image or a buffer, which a plugin reads to work on it through the graphics API, such as a plugin that scales the image of a frame. Throws `ContractError` of the rule `MissingObject` for an object that does not exist.
    [[nodiscard]] virtual NativeImage getNativeImage(Image image) const = 0;
    [[nodiscard]] virtual NativeBuffer getNativeBuffer(Buffer buffer) const = 0;

    // A native scope hands a plugin the commands of the frame, between passes or inside the pass that is open, so the plugin records commands of the graphics API itself, such as a pass of an SDK that scales the image of a frame or the draws of an interface. Between passes the device first ends what it records and makes every write of the frame visible to the scope, and moves each image and buffer that `uses` names into the state it asks for, while inside a pass the scope names none and keeps the attachments of the pass. Between the two calls every call that records, a pass, a draw, a dispatch, a write, a copy, a readback, a debug group or the commit, breaks the contract, and `endNativeScope` takes back the states that the scope left the images and buffers of its uses in, which name each of them once, makes every write of the scope visible to what follows and returns them to their resting states. A pass then goes on as it began, with the viewport and the scissor over its attachments, the default stencil reference and blend color and no pipeline or bindings. Throws `ContractError` of the rule `NativeScope` for a scope inside a scope, a bundle or a compute pass, for uses inside a pass, for an image or a buffer that `uses` names twice and for an end that leaves a use out or names one that the scope did not use, of the rule `MissingObject` for an object that does not exist, and with validation, on Direct3D 12, for a state that the debug layer finds the resource not in. Whoever calls the device itself ends the scope also when its commands fail, since the frame ends only the scopes of the service `haylen.gpu.NativeInterop`.
    [[nodiscard]] virtual NativeScope beginNativeScope(std::span<const NativeUse> uses) = 0;
    virtual void endNativeScope(std::span<const NativeUse> left) = 0;

    // The name of the GPU as its API reports it, or an empty text where it reports none.
    [[nodiscard]] virtual std::string getAdapterName() const = 0;

    // The time of the last frame that the GPU finished, which stays until it finishes another, where the API measures it.
    [[nodiscard]] virtual std::optional<GpuFrameTime> getGpuFrameTime() const noexcept = 0;

    // Measures the passes of the frames that begin from now on, or stops, on a device with `Capabilities::passTiming`, while every other device ignores it. The measuring costs a little of every pass, so it is off until something reads the times.
    virtual void setPassTiming(bool enabled) = 0;

    // The times of the passes of the last frame that the GPU finished, in the order they ran, which the device reads without waiting a few frames after that frame, or nothing until then and while nothing measures them. A frame of more passes than the device measures leaves the last ones out. The span and its labels stay until the device commits the next frame.
    [[nodiscard]] virtual std::span<const PassTime> getPassTimes() const noexcept = 0;

    // The seconds from the moment the platform read the input of the last frame that the window showed, when the wait for the display before that frame returned, until the display showed it, where the graphics API reports when its frames reach the display.
    [[nodiscard]] virtual std::optional<double> getInputAge() const noexcept = 0;

    // Fills `pools` with the pools of the device in the storage it holds, so a reader that keeps the vector allocates nothing once it grew.
    virtual void readPools(std::vector<Pool>& pools) const = 0;

    // The bytes of memory that the device holds for later beyond what its objects take, such as memory blocks that hold no object and the chunks of its upload rings that its last frames left empty, which `trim` gives back. A reader may ask in every frame, since the answer allocates nothing.
    [[nodiscard]] virtual std::size_t getSpareBytes() const noexcept = 0;

    // Whether the device stopped working, such as after a reset of the GPU or a lost context, after which the platform creates a new device that takes over the objects of the lost one. A lost device records nothing and fails its reads, without throwing. Each object that it is asked to make or to import takes a handle of its own that names nothing there, under which the new device makes the object.
    [[nodiscard]] virtual bool isLost() const noexcept = 0;

    [[nodiscard]] virtual Buffer makeBuffer(const BufferDesc& desc) = 0;
    [[nodiscard]] virtual Image makeImage(const ImageDesc& desc) = 0;
    [[nodiscard]] virtual Sampler makeSampler(const SamplerDesc& desc) = 0;
    [[nodiscard]] virtual Program makeProgram(const ProgramDesc& desc) = 0;
    [[nodiscard]] virtual Pipeline makePipeline(const PipelineDesc& desc) = 0;
    [[nodiscard]] virtual Pipeline makeComputePipeline(const ComputePipelineDesc& desc) = 0;

    // Makes a view of a range of the mip levels and layers of an image, which bindings take in the place of an image. Destroying the image destroys its views with it, and destroying a view leaves its image as it was.
    [[nodiscard]] virtual Image makeView(const ViewDesc& desc) = 0;

    // Makes an image over an image of the graphics API that something outside the device owns, which the device draws into without owning it, so destroying it leaves the image of its owner as it was. The image stays valid only while its owner keeps it, such as one frame of an XR session. Needs `Capabilities::externalImages`, and a framebuffer `Capabilities::externalFramebuffers`.
    [[nodiscard]] virtual Image importImage(const ExternalImage& desc) = 0;

    // Makes a texture of one mip level over a frame of a buffer of the platform, which draws sample without a copy and which a pass never draws into. The device takes the frame with its fence and its release. Needs the kind of the frame in `Capabilities::frameImports` and its format in `Capabilities::frameFormats`.
    [[nodiscard]] virtual Image importFrame(ExternalFrame&& desc) = 0;

    // Starts compiling the stages of a program where the API compiles them when the program is made, so making it later waits less. A device that compiles on a worker does it on the queue of preparations, which runs one preparation at a time on the workers of the task pool, so however many programs a shader holds, a few threads that live as long as the engine call the driver to prepare them. The engine calls it on the frame thread, it copies what it needs from the description, and the preparation it returns tells when the stages compiled.
    [[nodiscard]] virtual Preparation prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) = 0;

    // How far the device came with a pipeline, which no pass and no dispatch may apply until this answers `Ready`, since applying any other one throws `ContractError`. A device takes the pipelines that compiled at the start of a render pass and as it commits a frame.
    [[nodiscard]] virtual PipelineState getPipelineState(Pipeline pipeline) const = 0;

    // The pipelines that the device made since it started, by whether the driver compiled them or took them from what it had, so a frame where `compiled` grew paid for the compiler. A graphics API that compiles whole programs, such as OpenGL, counts its programs.
    [[nodiscard]] virtual PipelineCounts getPipelineCounts() const noexcept = 0;

    // Writes what the driver compiled since the last call into the file of `DeviceOptions::pipelineCache` on the queue, from which the next run of the app takes it. A device does nothing without a file, once nothing new compiled, or where the system keeps the pipelines of an app itself, as Metal and browsers do. The engine calls it on the frame thread between frames, some time after the last pipeline compiled and as the app goes to the background.
    virtual void keepPipelines(core::SerialQueue& queue) = 0;

    // Makes a set of occlusion queries on a device with `Capabilities::occlusionQueries`.
    [[nodiscard]] virtual QuerySet makeQuerySet(const QuerySetDesc& desc) = 0;

    // Whether any sample of the draws of the query passed the depth and stencil tests in the last frame that ran the query and that the GPU finished, or nothing until such a frame finished. The device reads the answers without waiting, so they come a few frames after the frame that asked.
    [[nodiscard]] virtual std::optional<bool> getOcclusionResult(QuerySet queries, int index) const = 0;

    // Starts the handles of a device that replaces a lost one past those of the devices lost before it, before it makes any object, so a handle that anything still keeps from them names nothing here. An object of the lost device keeps its handle through the `kept` of its description. The kept objects come before every new one, which could otherwise take the slot of a handle that is still to come, and a kept handle whose slot is taken breaks the rule `KeptHandle` of the contract.
    // The device that stands in for a lost one makes nothing, and the handles that it answers start past the slots of the lost one, so none of them takes the place of an object that comes back. The device that replaces the lost one passes no slots.
    virtual void continueHandles(std::uint32_t losses, std::size_t slots) noexcept = 0;

    // The largest number of a slot that a handle of the device names, past which the handles of its stand-in start.
    [[nodiscard]] virtual std::size_t getLastSlot() const noexcept = 0;

    // Destroys an object once the frames in flight that use it finished on the GPU.
    virtual void destroy(Buffer buffer) noexcept = 0;
    virtual void destroy(Image image) noexcept = 0;
    virtual void destroy(Sampler sampler) noexcept = 0;

    // The pipelines made from the program go on drawing and dispatching, since a pipeline needs its program only while it is made.
    virtual void destroy(Program program) noexcept = 0;

    virtual void destroy(Pipeline pipeline) noexcept = 0;
    virtual void destroy(Bundle bundle) noexcept = 0;
    virtual void destroy(QuerySet queries) noexcept = 0;

    // Writes data into a buffer that is not immutable at an offset that is a multiple of 4, outside a pass. A stream buffer takes the write before the passes of the frame that read it, and a frame may write several parts of one stream buffer, each at most once. A dynamic buffer takes writes of whole words at any point between passes, which the passes and copies after them read.
    virtual void writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) = 0;

    // Copies bytes from a buffer that is a copy source into another one that is a copy destination outside a pass, at offsets that are multiples of 4 and of a size that is a positive one, which the passes and copies after it read.
    virtual void copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) = 0;

    // Copies the blocks of a whole mip level and layer from a storage buffer that is a copy source into a dynamic image of a block compressed format with `FormatSupport::blockCopies` or into a shading rate image, whose blocks are its bytes, at any point between passes, which the passes after it read. The buffer holds the rows of blocks of the level from the offset on, the top row first, each block in the bytes of its format. The offset is a multiple of `kBlockOffsetAlignment`, every row takes the bytes of its blocks rounded up to a multiple of `kBlockRowAlignment`, the last one too, and a level smaller than a block holds one whole block on each side it lacks, so a compute program writes one layout for every graphics API.
    virtual void copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) = 0;

    // Replaces the pixels of regions of mip levels and layers of dynamic images, none of them in a block compressed format, every image of a frame in one call before its first pass and its first `generateMipmaps`, so a device stages them all before it copies any of them. The region of each write lies inside its mip level and layer, and no two writes of the call reach the same pixel, so a device copies only the pixels that changed, in any order, and no copy of the call waits for another.
    virtual void writeImages(std::span<const ImageWrite> writes) = 0;

    // Fills every smaller mip level of every layer of a dynamic image or a render target from its first level, each level a box filter of the level above it, outside a pass, which the passes after it read. The format of the image takes `FormatSupport::mipmaps`, and the image has more than one mip level and one sample.
    virtual void generateMipmaps(Image image) = 0;

    virtual void beginPass(const PassDesc& desc) = 0;

    // The quarter turns of the images of the pass that is open, as `SurfaceTurn` describes, by which its draws turn the positions they write in clip space, while the device turns their viewports and scissors itself. Only a swapchain pass whose window system turns the images back as it shows them, such as a phone of Android held across its panel, has turns.
    [[nodiscard]] virtual int getPassTurns() const noexcept = 0;
    virtual void applyViewport(const math::Rect2D& pixels) = 0;
    virtual void applyScissor(const math::Rect2D& pixels) = 0;
    virtual void applyPipeline(Pipeline pipeline) = 0;
    virtual void applyBindings(const Bindings& bindings) = 0;
    virtual void applyUniforms(int slot, std::span<const std::byte> data) = 0;

    // Every pass begins with a stencil reference of 0 and a transparent blend color, whatever the pass before it applied.
    virtual void applyStencilReference(std::uint8_t value) = 0;
    virtual void applyBlendColor(math::Color value) = 0;
    virtual void draw(int first, int count, int instances) = 0;

    // Draws the records that `indirect` names, on a device with `indirectBuffers`, as `draw` draws with the pipeline, the bindings and the uniforms applied before it, in a pass of one view. The counts come from the GPU, so the device checks only that the records and the count lie inside their buffers.
    virtual void drawIndirect(const IndirectDraws& indirect) = 0;
    virtual void endPass() = 0;

    // Runs the query of the set of the pass over the draws and the bundles until its end, which comes before the pass ends. Queries never nest, and a frame runs each query of a set at most once.
    virtual void beginOcclusionQuery(int index) = 0;
    virtual void endOcclusionQuery() = 0;

    // A bundle records the draws of a part of a frame that stays the same from frame to frame once, and runs them in the passes of later frames with one call, so the CPU of those frames skips them. Between `beginBundle` and `endBundle`, outside a pass, a bundle takes `applyPipeline`, `applyBindings`, `draw` and `drawIndirect` with the rules of a pass, whose pipelines draw into the attachments that its description names, and no other call. Its bindings name no stream buffer and a uniform buffer for every uniform block of its programs, since their bytes change from frame to frame. A pass whose attachments match the bundle runs it with `runBundle` and leaves it without a pipeline and without bindings, while its viewport, its scissor, its stencil reference and its blend color stay as the pass applied them. A bundle reads the buffers, images and samplers it names as they are when it runs, so a renderer that writes them gives each frame new contents, and records it again only when its draws change. Running a bundle that names a pipeline, a buffer, an image or a sampler that was destroyed breaks the contract.
    virtual void beginBundle(const BundleDesc& desc) = 0;
    [[nodiscard]] virtual Bundle endBundle() = 0;
    virtual void runBundle(Bundle bundle) = 0;

    // A compute pass runs dispatches between the passes of a frame, each of them in workgroups of the size of the program along each axis. Each dispatch sees what the dispatches before it wrote, the passes and the compute passes after the pass see what it wrote, and the indirect dispatch reads its three counts of workgroups from a buffer of indirect arguments at an offset that is a multiple of 4, which no writable storage slot of its bindings names.
    virtual void beginComputePass(std::string_view label) = 0;
    virtual void applyComputePipeline(Pipeline pipeline) = 0;
    virtual void applyComputeBindings(const ComputeBindings& bindings) = 0;
    virtual void dispatch(int x, int y, int z) = 0;
    virtual void dispatchIndirect(Buffer buffer, std::size_t offset) = 0;
    virtual void endComputePass() = 0;

    // Names the commands until the matching pop in the captures and traces of GPU debuggers.
    virtual void pushDebugGroup(std::string_view name) = 0;
    virtual void popDebugGroup() = 0;

    // Submits the passes of the frame and presents the swapchain of every surface that a pass drew into.
    virtual void commit() = 0;

    // Presents the swapchains of the frame that records in one transaction with the changes that the platform makes to its window in the same frame, such as the places of native views, where the graphics API takes part in the transaction of the window, as Metal does in the transaction of Core Animation. A device without such a transaction presents as always and says why in its code. The commit of the frame ends the request, so each frame that moves something of the window asks again.
    virtual void presentWithWindow() = 0;

    // Waits until every surface that the frames since the last wait presented can take another frame, which the platform calls between frames, outside a pass and after the readbacks that it started for the frame it committed, before it reads the input of the next one, so that input reaches the screen as soon as the displays allow. A frame that presented nothing leaves nothing to wait for.
    virtual void waitForDisplay() = 0;

    // Whether the GPU can take another frame without the device waiting for its frames in flight. A device that waits for them as it opens a frame or in `waitForDisplay` answers `true`. A device whose thread may never wait, such as the one of WebGPU in a page, answers `false` while the GPU still runs as many frames as it keeps in flight, and the platform then plays no frame until it answers `true`, so the GPU never falls behind by more frames than that.
    [[nodiscard]] virtual bool canTakeFrame() const noexcept = 0;

    // Where the graphics API paces the window itself, such as through a display link of the layer of the window, calls `due` on the frame thread whenever the window can take another frame, at the frames per second or at every refresh for 0, and returns `true`, so the platform plays a frame at each call. Returns `false` where the platform paces the frames itself. An empty `due` stops the pacing, as for a window that shows nothing, and the platform paces the frames itself until it asks again.
    [[nodiscard]] virtual bool paceWindow(int framesPerSecond, std::function<void()> due) = 0;

    // Gives back to the system the memory that the device holds for later, outside a pass. What the GPU finished with goes at once and the rest as the frames in flight finish, so a trim never waits for the GPU. While no frame is in flight or open, the objects destroyed since the last frame go at once too. A device that holds nothing for later says why in its code.
    virtual void trim() = 0;

    // Makes the swapchain follow a new size of the drawable and of its window in pixels, from the next frame.
    virtual void resizeSurface(const Surface::Size& size) = 0;

    // Lets go of the surface while the platform has none, such as an Android app in the background, and takes the new one when it comes back, keeping every object the device made. It lets go between a commit and the first swapchain pass of the next frame, since a frame that drew into the surface presents it. A frame without a surface records nothing into the swapchain.
    virtual void detachSurface() = 0;
    virtual void attachSurface(const Surface& surface) = 0;

    // Makes a swapchain on a surface beyond the window, such as a window of the app on another display, with the color format, the samples and the depth and stencil of the swapchain of the window, so the swapchain pipelines draw into it too. Returns its number from 1, which swapchain passes name, and which no other surface takes while it lives. Throws `std::runtime_error` when the device cannot draw into the surface.
    [[nodiscard]] virtual int addSurface(const Surface& surface) = 0;

    // Makes the swapchain of a surface that `addSurface` made follow a new size of its drawable and of its window in pixels, from the next frame.
    virtual void resizeSurface(int surface, const Surface::Size& size) = 0;

    // Lets go of a surface that `addSurface` made, whose objects the frames in flight still draw into wait for them, between a commit and the first pass of the next frame into it.
    virtual void removeSurface(int surface) = 0;

    // Starts copying a region of the pixels of the first mip level and layer of a render target, the first slice of a volume, of the width and the height from its top row and its first column, in the layout that names how the copy hands them over, which must come after the frame that renders it was committed.
    [[nodiscard]] virtual std::unique_ptr<Readback> readImage(Image image, int width, int height, ReadbackLayout layout) = 0;

    // Starts copying a range of a buffer that is a copy source, at an offset that is a multiple of 4 and of a size that is a positive one, outside a pass. The copy reads what the committed frames left in the buffer, so it comes after the frame that wrote it was committed.
    [[nodiscard]] virtual std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) = 0;

    [[nodiscard]] virtual CaptureSupport getCaptureSupport() const = 0;

    [[nodiscard]] virtual DynamicRange getDynamicRange() const = 0;
    [[nodiscard]] virtual Gamut getGamut() const = 0;

    // Starts recording every command of the device into a capture of its capture tool, between frames, at a path without its extension, which the tool adds. Throws `std::logic_error` without a capture tool or while a capture records, and `std::runtime_error` when the tool refuses to start.
    virtual void beginCapture(const std::filesystem::path& path) = 0;

    // Ends the capture after the commit of the last frame it records, and returns the path of the file that the tool wrote. Throws `std::logic_error` when no capture records, and `std::runtime_error` when the tool wrote no file.
    [[nodiscard]] virtual std::filesystem::path endCapture() = 0;
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Device::PixelFormat> : EnumTable<haylen::gpu::Device::PixelFormat> {
    static constexpr std::array<Entry, 83> kNames{{
        {"r8", Value::R8}, {"rg8", Value::Rg8}, {"rgba8", Value::Rgba8}, {"rgba8Srgb", Value::Rgba8Srgb}, {"bgra8", Value::Bgra8}, {"rgb10A2", Value::Rgb10A2}, {"rg11B10Float", Value::Rg11B10Float}, {"r16Float", Value::R16Float}, {"rg16Float", Value::Rg16Float}, {"rgba16Float", Value::Rgba16Float}, {"r32Float", Value::R32Float}, {"rg32Float", Value::Rg32Float}, {"rgba32Float", Value::Rgba32Float}, {"depth16", Value::Depth16}, {"depth32Float", Value::Depth32Float}, {"depth24Stencil8", Value::Depth24Stencil8}, {"depth32FloatStencil8", Value::Depth32FloatStencil8}, {"bc1", Value::Bc1}, {"bc1Srgb", Value::Bc1Srgb}, {"bc2", Value::Bc2}, {"bc2Srgb", Value::Bc2Srgb}, {"bc3", Value::Bc3}, {"bc3Srgb", Value::Bc3Srgb}, {"bc4", Value::Bc4}, {"bc4Snorm", Value::Bc4Snorm}, {"bc5", Value::Bc5}, {"bc5Snorm", Value::Bc5Snorm}, {"bc6hUfloat", Value::Bc6hUfloat}, {"bc6hFloat", Value::Bc6hFloat}, {"bc7", Value::Bc7}, {"bc7Srgb", Value::Bc7Srgb}, {"etc2Rgb8", Value::Etc2Rgb8}, {"etc2Rgb8Srgb", Value::Etc2Rgb8Srgb}, {"etc2Rgb8A1", Value::Etc2Rgb8A1}, {"etc2Rgb8A1Srgb", Value::Etc2Rgb8A1Srgb}, {"etc2Rgba8", Value::Etc2Rgba8}, {"etc2Rgba8Srgb", Value::Etc2Rgba8Srgb}, {"eacR11", Value::EacR11}, {"eacR11Snorm", Value::EacR11Snorm}, {"eacRg11", Value::EacRg11}, {"eacRg11Snorm", Value::EacRg11Snorm}, {"astc4x4", Value::Astc4x4}, {"astc4x4Srgb", Value::Astc4x4Srgb}, {"astc4x4Hdr", Value::Astc4x4Hdr}, {"astc5x4", Value::Astc5x4}, {"astc5x4Srgb", Value::Astc5x4Srgb}, {"astc5x4Hdr", Value::Astc5x4Hdr}, {"astc5x5", Value::Astc5x5}, {"astc5x5Srgb", Value::Astc5x5Srgb}, {"astc5x5Hdr", Value::Astc5x5Hdr}, {"astc6x5", Value::Astc6x5}, {"astc6x5Srgb", Value::Astc6x5Srgb}, {"astc6x5Hdr", Value::Astc6x5Hdr}, {"astc6x6", Value::Astc6x6}, {"astc6x6Srgb", Value::Astc6x6Srgb}, {"astc6x6Hdr", Value::Astc6x6Hdr}, {"astc8x5", Value::Astc8x5}, {"astc8x5Srgb", Value::Astc8x5Srgb}, {"astc8x5Hdr", Value::Astc8x5Hdr}, {"astc8x6", Value::Astc8x6}, {"astc8x6Srgb", Value::Astc8x6Srgb}, {"astc8x6Hdr", Value::Astc8x6Hdr}, {"astc8x8", Value::Astc8x8}, {"astc8x8Srgb", Value::Astc8x8Srgb}, {"astc8x8Hdr", Value::Astc8x8Hdr}, {"astc10x5", Value::Astc10x5}, {"astc10x5Srgb", Value::Astc10x5Srgb}, {"astc10x5Hdr", Value::Astc10x5Hdr}, {"astc10x6", Value::Astc10x6}, {"astc10x6Srgb", Value::Astc10x6Srgb}, {"astc10x6Hdr", Value::Astc10x6Hdr}, {"astc10x8", Value::Astc10x8}, {"astc10x8Srgb", Value::Astc10x8Srgb}, {"astc10x8Hdr", Value::Astc10x8Hdr}, {"astc10x10", Value::Astc10x10}, {"astc10x10Srgb", Value::Astc10x10Srgb}, {"astc10x10Hdr", Value::Astc10x10Hdr}, {"astc12x10", Value::Astc12x10}, {"astc12x10Srgb", Value::Astc12x10Srgb}, {"astc12x10Hdr", Value::Astc12x10Hdr}, {"astc12x12", Value::Astc12x12}, {"astc12x12Srgb", Value::Astc12x12Srgb}, {"astc12x12Hdr", Value::Astc12x12Hdr},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::IndexType> : EnumTable<haylen::gpu::Device::IndexType> {
    static constexpr std::array<Entry, 3> kNames{{
        {"none", Value::None},
        {"uint16", Value::Uint16},
        {"uint32", Value::Uint32},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::TextureType> : EnumTable<haylen::gpu::Device::TextureType> {
    static constexpr std::array<Entry, 5> kNames{{
        {"flat", Value::Flat},
        {"array", Value::Array},
        {"volume", Value::Volume},
        {"cube", Value::Cube},
        {"cubeArray", Value::CubeArray},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::BufferUpdate> : EnumTable<haylen::gpu::Device::BufferUpdate> {
    static constexpr std::array<Entry, 3> kNames{{
        {"immutable", Value::Immutable},
        {"dynamic", Value::Dynamic},
        {"stream", Value::Stream},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::Load> : EnumTable<haylen::gpu::Device::Load> {
    static constexpr auto kNames = std::to_array<Entry>({
        {"clear", haylen::gpu::Device::Load::Clear},
        {"keep", haylen::gpu::Device::Load::Keep},
        {"dontCare", haylen::gpu::Device::Load::DontCare},
    });
};

template <> struct EnumNames<haylen::gpu::Device::Store> : EnumTable<haylen::gpu::Device::Store> {
    static constexpr auto kNames = std::to_array<Entry>({
        {"store", haylen::gpu::Device::Store::Store},
        {"discard", haylen::gpu::Device::Store::Discard},
    });
};

template <> struct EnumNames<haylen::gpu::Device::BlendFactor> : EnumTable<haylen::gpu::Device::BlendFactor> {
    static constexpr std::array<Entry, 13> kNames{{
        {"zero", Value::Zero},
        {"one", Value::One},
        {"sourceColor", Value::SourceColor},
        {"oneMinusSourceColor", Value::OneMinusSourceColor},
        {"sourceAlpha", Value::SourceAlpha},
        {"oneMinusSourceAlpha", Value::OneMinusSourceAlpha},
        {"destinationColor", Value::DestinationColor},
        {"oneMinusDestinationColor", Value::OneMinusDestinationColor},
        {"destinationAlpha", Value::DestinationAlpha},
        {"oneMinusDestinationAlpha", Value::OneMinusDestinationAlpha},
        {"sourceAlphaSaturated", Value::SourceAlphaSaturated},
        {"blendColor", Value::BlendColor},
        {"oneMinusBlendColor", Value::OneMinusBlendColor},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::BlendOperation> : EnumTable<haylen::gpu::Device::BlendOperation> {
    static constexpr std::array<Entry, 5> kNames{{
        {"add", Value::Add},
        {"subtract", Value::Subtract},
        {"reverseSubtract", Value::ReverseSubtract},
        {"minimum", Value::Minimum},
        {"maximum", Value::Maximum},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::CompareFunction> : EnumTable<haylen::gpu::Device::CompareFunction> {
    static constexpr std::array<Entry, 8> kNames{{
        {"never", Value::Never},
        {"less", Value::Less},
        {"equal", Value::Equal},
        {"lessEqual", Value::LessEqual},
        {"greater", Value::Greater},
        {"notEqual", Value::NotEqual},
        {"greaterEqual", Value::GreaterEqual},
        {"always", Value::Always},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::StencilOperation> : EnumTable<haylen::gpu::Device::StencilOperation> {
    static constexpr std::array<Entry, 8> kNames{{
        {"keep", Value::Keep},
        {"zero", Value::Zero},
        {"replace", Value::Replace},
        {"incrementClamp", Value::IncrementClamp},
        {"decrementClamp", Value::DecrementClamp},
        {"invert", Value::Invert},
        {"incrementWrap", Value::IncrementWrap},
        {"decrementWrap", Value::DecrementWrap},
    }};
};

template <> struct EnumNames<haylen::gpu::Device::DepthResolve> : EnumTable<haylen::gpu::Device::DepthResolve> {
    static constexpr std::array<Entry, 3> kNames{{
        {"sampleZero", Value::SampleZero},
        {"min", Value::Min},
        {"max", Value::Max},
    }};
};

} // namespace haylen::core
