// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `de8b2a91258689f7f441e968fd5e62878cc7239439848f55104070765d8b23a1`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/BlendFactor.hpp"
#include "haylen/gpu/BlendOperation.hpp"
#include "haylen/gpu/BorderColor.hpp"
#include "haylen/gpu/BufferUpdate.hpp"
#include "haylen/gpu/CaptureTool.hpp"
#include "haylen/gpu/CompareFunction.hpp"
#include "haylen/gpu/CullMode.hpp"
#include "haylen/gpu/DepthResolve.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/ExternalImageKind.hpp"
#include "haylen/gpu/Filter.hpp"
#include "haylen/gpu/FrontFace.hpp"
#include "haylen/gpu/GlContextClient.hpp"
#include "haylen/gpu/GraphicsPacerClient.hpp"
#include "haylen/gpu/GraphicsPreparationClient.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"
#include "haylen/gpu/ImageKind.hpp"
#include "haylen/gpu/IndexType.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/gpu/Load.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/gpu/NativeInteropClient.hpp"
#include "haylen/gpu/PipelineState.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/gpu/PixelLayout.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/gpu/Primitive.hpp"
#include "haylen/gpu/SampleType.hpp"
#include "haylen/gpu/SamplerType.hpp"
#include "haylen/gpu/Stage.hpp"
#include "haylen/gpu/StencilOperation.hpp"
#include "haylen/gpu/Store.hpp"
#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/gpu/TextureType.hpp"
#include "haylen/gpu/VertexFormat.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"
#include "haylen/gpu/Wrap.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GraphicsDevice`, which calls the table of its provider. A GPU device: the buffers, images, samplers, programs and pipelines that the renderers of the engine make, and the passes, draws and dispatches they record, with no type of the graphics API behind it. The engine draws every frame through one of them, so a plugin that makes one draws the whole engine through a graphics API or a driver of its own, and one that wraps the device under it changes a call and forwards the rest. Every function runs on the frame thread, and a call that breaks the rules of the device fails with `invalid`, or with `stale` for an object that is gone. The structs and bytes that a call receives last for the call alone.
class GraphicsDeviceClient final {
  public:
    // What an occlusion query answers.
    enum class Occlusion : std::uint32_t {
        Pending,
        Hidden,
        Visible,
    };

    // What the device does with one pixel format.
    struct FormatSupport {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_FORMAT_SUPPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.FormatSupport";

        bool sample{};
        bool filter{};
        bool render{};
        bool blend{};
        bool storage{};
        bool mipmaps{};
        bool blockCopies{};
        bool compareFilter{};
        std::uint32_t sampleCounts{};
        std::uint32_t sampledCounts{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceFormatSupport toC(const FormatSupport& value) noexcept {
            HaylenGpuGraphicsDeviceFormatSupport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sample = value.sample;
            result.filter = value.filter;
            result.render = value.render;
            result.blend = value.blend;
            result.storage = value.storage;
            result.mipmaps = value.mipmaps;
            result.blockCopies = value.blockCopies;
            result.compareFilter = value.compareFilter;
            result.sampleCounts = value.sampleCounts;
            result.sampledCounts = value.sampledCounts;
            return result;
        }
        [[nodiscard]] static FormatSupport fromC(const HaylenGpuGraphicsDeviceFormatSupport& value) noexcept {
            FormatSupport result;
            result.sample = value.sample;
            result.filter = value.filter;
            result.render = value.render;
            result.blend = value.blend;
            result.storage = value.storage;
            result.mipmaps = value.mipmaps;
            result.blockCopies = value.blockCopies;
            result.compareFilter = value.compareFilter;
            result.sampleCounts = value.sampleCounts;
            result.sampledCounts = value.sampledCounts;
            result.next = value.header.next;
            return result;
        }
    };

    // The size of a surface in pixels.
    struct Size {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_SIZE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Size";

        std::int32_t width{};
        std::int32_t height{};
        std::int32_t windowWidth{};
        std::int32_t windowHeight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceSize toC(const Size& value) noexcept {
            HaylenGpuGraphicsDeviceSize result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.windowWidth = value.windowWidth;
            result.windowHeight = value.windowHeight;
            return result;
        }
        [[nodiscard]] static Size fromC(const HaylenGpuGraphicsDeviceSize& value) noexcept {
            Size result;
            result.width = value.width;
            result.height = value.height;
            result.windowWidth = value.windowWidth;
            result.windowHeight = value.windowHeight;
            result.next = value.header.next;
            return result;
        }
    };

    // A window that a device draws into, as the platform hands it over.
    struct Surface {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Surface";

        SurfaceKind kind{};
        std::uint64_t layer{};
        std::uint64_t window{};
        std::uint64_t display{};
        std::string_view canvas{};
        GlContextClient gl{};
        GraphicsDeviceClient::Size size{};
        std::int32_t sampleCount{};
        bool vsync{};
        bool transparent{};
        WindowTransactionsClient transactions{};
        std::uint64_t pacingVm{};
        std::uint64_t pacingActivity{};
        std::uint64_t refreshNanoseconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceSurface toC(const Surface& value) noexcept {
            HaylenGpuGraphicsDeviceSurface result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.layer = value.layer;
            result.window = value.window;
            result.display = value.display;
            result.canvas = haylen::core::ContractValues::toC(value.canvas);
            result.gl = value.gl.getObject();
            result.size = GraphicsDeviceClient::Size::toC(value.size);
            result.sampleCount = value.sampleCount;
            result.vsync = value.vsync;
            result.transparent = value.transparent;
            result.transactions = value.transactions.getObject();
            result.pacingVm = value.pacingVm;
            result.pacingActivity = value.pacingActivity;
            result.refreshNanoseconds = value.refreshNanoseconds;
            return result;
        }
        [[nodiscard]] static Surface fromC(const HaylenGpuGraphicsDeviceSurface& value) noexcept {
            Surface result;
            result.kind = static_cast<SurfaceKind>(value.kind);
            result.layer = value.layer;
            result.window = value.window;
            result.display = value.display;
            result.canvas = haylen::core::ContractValues::fromC(value.canvas);
            result.gl = GlContextClient(value.gl);
            result.size = GraphicsDeviceClient::Size::fromC(value.size);
            result.sampleCount = value.sampleCount;
            result.vsync = value.vsync;
            result.transparent = value.transparent;
            result.transactions = WindowTransactionsClient(value.transactions);
            result.pacingVm = value.pacingVm;
            result.pacingActivity = value.pacingActivity;
            result.refreshNanoseconds = value.refreshNanoseconds;
            result.next = value.header.next;
            return result;
        }
    };

    // What a buffer serves as. A uniform buffer is nothing else besides the source and the destination of copies, and an index buffer is no vertex buffer.
    struct BufferUsage {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BUFFER_USAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.BufferUsage";

        bool vertex{};
        bool index{};
        bool uniform{};
        bool storage{};
        bool indirect{};
        bool copySource{};
        bool copyDestination{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBufferUsage toC(const BufferUsage& value) noexcept {
            HaylenGpuGraphicsDeviceBufferUsage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertex = value.vertex;
            result.index = value.index;
            result.uniform = value.uniform;
            result.storage = value.storage;
            result.indirect = value.indirect;
            result.copySource = value.copySource;
            result.copyDestination = value.copyDestination;
            return result;
        }
        [[nodiscard]] static BufferUsage fromC(const HaylenGpuGraphicsDeviceBufferUsage& value) noexcept {
            BufferUsage result;
            result.vertex = value.vertex;
            result.index = value.index;
            result.uniform = value.uniform;
            result.storage = value.storage;
            result.indirect = value.indirect;
            result.copySource = value.copySource;
            result.copyDestination = value.copyDestination;
            result.next = value.header.next;
            return result;
        }
    };

    // A buffer to make.
    struct BufferOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BUFFER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.BufferOptions";

        std::uint64_t size{};
        std::span<const std::byte> data{};
        GraphicsDeviceClient::BufferUsage usage{};
        BufferUpdate update{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBufferOptions toC(const BufferOptions& value) noexcept {
            HaylenGpuGraphicsDeviceBufferOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.size = value.size;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.usage = GraphicsDeviceClient::BufferUsage::toC(value.usage);
            result.update = static_cast<std::uint32_t>(value.update);
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static BufferOptions fromC(const HaylenGpuGraphicsDeviceBufferOptions& value) noexcept {
            BufferOptions result;
            result.size = value.size;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.usage = GraphicsDeviceClient::BufferUsage::fromC(value.usage);
            result.update = static_cast<BufferUpdate>(value.update);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // An image to make.
    struct ImageOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ImageOptions";

        TextureType type{};
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t layers{};
        std::int32_t mipLevels{};
        std::int32_t sampleCount{};
        PixelFormat format{};
        ImageKind kind{};
        bool transient{};
        std::span<const HaylenBytes> levels{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceImageOptions toC(const ImageOptions& value) noexcept {
            HaylenGpuGraphicsDeviceImageOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.mipLevels = value.mipLevels;
            result.sampleCount = value.sampleCount;
            result.format = static_cast<std::uint32_t>(value.format);
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.transient = value.transient;
            result.levels = value.levels.data();
            result.levelsCount = value.levels.size();
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ImageOptions fromC(const HaylenGpuGraphicsDeviceImageOptions& value) noexcept {
            ImageOptions result;
            result.type = static_cast<TextureType>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.mipLevels = value.mipLevels;
            result.sampleCount = value.sampleCount;
            result.format = static_cast<PixelFormat>(value.format);
            result.kind = static_cast<ImageKind>(value.kind);
            result.transient = value.transient;
            result.levels = value.levelsCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.levels, value.levelsCount);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // A view of a range of the mip levels and layers of an image, which bindings take in the place of an image.
    struct ViewOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_VIEW_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ViewOptions";

        HaylenHandle image{};
        TextureType type{};
        std::int32_t baseMipLevel{};
        std::int32_t mipLevels{};
        std::int32_t baseLayer{};
        std::int32_t layers{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceViewOptions toC(const ViewOptions& value) noexcept {
            HaylenGpuGraphicsDeviceViewOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.image = value.image;
            result.type = static_cast<std::uint32_t>(value.type);
            result.baseMipLevel = value.baseMipLevel;
            result.mipLevels = value.mipLevels;
            result.baseLayer = value.baseLayer;
            result.layers = value.layers;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ViewOptions fromC(const HaylenGpuGraphicsDeviceViewOptions& value) noexcept {
            ViewOptions result;
            result.image = value.image;
            result.type = static_cast<TextureType>(value.type);
            result.baseMipLevel = value.baseMipLevel;
            result.mipLevels = value.mipLevels;
            result.baseLayer = value.baseLayer;
            result.layers = value.layers;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // A sampler to make.
    struct SamplerOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_SAMPLER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.SamplerOptions";

        Filter minification{};
        Filter magnification{};
        Filter mipmap{};
        Wrap wrapU{};
        Wrap wrapV{};
        Wrap wrapW{};
        float minLod{};
        float maxLod{};
        float lodBias{};
        std::int32_t maxAnisotropy{};
        bool compares{};
        CompareFunction compare{};
        BorderColor borderColor{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceSamplerOptions toC(const SamplerOptions& value) noexcept {
            HaylenGpuGraphicsDeviceSamplerOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.minification = static_cast<std::uint32_t>(value.minification);
            result.magnification = static_cast<std::uint32_t>(value.magnification);
            result.mipmap = static_cast<std::uint32_t>(value.mipmap);
            result.wrapU = static_cast<std::uint32_t>(value.wrapU);
            result.wrapV = static_cast<std::uint32_t>(value.wrapV);
            result.wrapW = static_cast<std::uint32_t>(value.wrapW);
            result.minLod = value.minLod;
            result.maxLod = value.maxLod;
            result.lodBias = value.lodBias;
            result.maxAnisotropy = value.maxAnisotropy;
            result.compares = value.compares;
            result.compare = static_cast<std::uint32_t>(value.compare);
            result.borderColor = static_cast<std::uint32_t>(value.borderColor);
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static SamplerOptions fromC(const HaylenGpuGraphicsDeviceSamplerOptions& value) noexcept {
            SamplerOptions result;
            result.minification = static_cast<Filter>(value.minification);
            result.magnification = static_cast<Filter>(value.magnification);
            result.mipmap = static_cast<Filter>(value.mipmap);
            result.wrapU = static_cast<Wrap>(value.wrapU);
            result.wrapV = static_cast<Wrap>(value.wrapV);
            result.wrapW = static_cast<Wrap>(value.wrapW);
            result.minLod = value.minLod;
            result.maxLod = value.maxLod;
            result.lodBias = value.lodBias;
            result.maxAnisotropy = value.maxAnisotropy;
            result.compares = value.compares;
            result.compare = static_cast<CompareFunction>(value.compare);
            result.borderColor = static_cast<BorderColor>(value.borderColor);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // An image of the graphics API that something outside the device owns, such as the image of an eye that an XR runtime gives a frame.
    struct ExternalImage {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ExternalImage";

        ExternalImageKind kind{};
        std::uint64_t handle{};
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t layer{};
        std::int32_t layers{};
        PixelFormat format{};
        std::uint64_t foveation{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceExternalImage toC(const ExternalImage& value) noexcept {
            HaylenGpuGraphicsDeviceExternalImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.format = static_cast<std::uint32_t>(value.format);
            result.foveation = value.foveation;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ExternalImage fromC(const HaylenGpuGraphicsDeviceExternalImage& value) noexcept {
            ExternalImage result;
            result.kind = static_cast<ExternalImageKind>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.format = static_cast<PixelFormat>(value.format);
            result.foveation = value.foveation;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // Tells the producer of a frame of the platform that the GPU no longer reads its buffer.
    struct FrameRelease {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_RELEASE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.FrameRelease";

        std::uint64_t handle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceFrameRelease toC(const FrameRelease& value) noexcept {
            HaylenGpuGraphicsDeviceFrameRelease result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.handle = value.handle;
            return result;
        }
        [[nodiscard]] static FrameRelease fromC(const HaylenGpuGraphicsDeviceFrameRelease& value) noexcept {
            FrameRelease result;
            result.handle = value.handle;
            result.next = value.header.next;
            return result;
        }
    };

    // A frame of a buffer of the platform that programs sample without a copy.
    struct ExternalFrame {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ExternalFrame";

        PlatformFrame frame{};
        HaylenCallback released{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceExternalFrame toC(const ExternalFrame& value) noexcept {
            HaylenGpuGraphicsDeviceExternalFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.frame = PlatformFrame::toC(value.frame);
            result.released = value.released;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ExternalFrame fromC(const HaylenGpuGraphicsDeviceExternalFrame& value) noexcept {
            ExternalFrame result;
            result.frame = PlatformFrame::fromC(value.frame);
            result.released = value.released;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // One stage of a program in the language of the device.
    struct StageCode {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_STAGE_CODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.StageCode";

        std::string_view source{};
        std::span<const std::byte> bytecode{};
        std::string_view entry{};
        std::string_view profile{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceStageCode toC(const StageCode& value) noexcept {
            HaylenGpuGraphicsDeviceStageCode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.source = haylen::core::ContractValues::toC(value.source);
            result.bytecode = haylen::core::ContractValues::toC(value.bytecode);
            result.entry = haylen::core::ContractValues::toC(value.entry);
            result.profile = haylen::core::ContractValues::toC(value.profile);
            return result;
        }
        [[nodiscard]] static StageCode fromC(const HaylenGpuGraphicsDeviceStageCode& value) noexcept {
            StageCode result;
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.bytecode = haylen::core::ContractValues::fromC(value.bytecode);
            result.entry = haylen::core::ContractValues::fromC(value.entry);
            result.profile = haylen::core::ContractValues::fromC(value.profile);
            result.next = value.header.next;
            return result;
        }
    };

    // A vertex input of a program.
    struct Attribute {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_ATTRIBUTE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Attribute";

        std::int32_t location{};
        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceAttribute toC(const Attribute& value) noexcept {
            HaylenGpuGraphicsDeviceAttribute result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.location = value.location;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Attribute fromC(const HaylenGpuGraphicsDeviceAttribute& value) noexcept {
            Attribute result;
            result.location = value.location;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // A uniform block of a program.
    struct BlockBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BLOCK_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.BlockBinding";

        std::int32_t slot{};
        bool vertex{};
        bool fragment{};
        bool compute{};
        std::uint32_t size{};
        std::int32_t binding{};
        std::int32_t set{};
        std::string_view glslName{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBlockBinding toC(const BlockBinding& value) noexcept {
            HaylenGpuGraphicsDeviceBlockBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = value.slot;
            result.vertex = value.vertex;
            result.fragment = value.fragment;
            result.compute = value.compute;
            result.size = value.size;
            result.binding = value.binding;
            result.set = value.set;
            result.glslName = haylen::core::ContractValues::toC(value.glslName);
            return result;
        }
        [[nodiscard]] static BlockBinding fromC(const HaylenGpuGraphicsDeviceBlockBinding& value) noexcept {
            BlockBinding result;
            result.slot = value.slot;
            result.vertex = value.vertex;
            result.fragment = value.fragment;
            result.compute = value.compute;
            result.size = value.size;
            result.binding = value.binding;
            result.set = value.set;
            result.glslName = haylen::core::ContractValues::fromC(value.glslName);
            result.next = value.header.next;
            return result;
        }
    };

    // A storage buffer of a program.
    struct StorageBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_STORAGE_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.StorageBinding";

        std::int32_t slot{};
        Stage stage{};
        std::uint32_t size{};
        std::uint32_t stride{};
        std::int32_t binding{};
        std::int32_t set{};
        bool writable{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceStorageBinding toC(const StorageBinding& value) noexcept {
            HaylenGpuGraphicsDeviceStorageBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = value.slot;
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.size = value.size;
            result.stride = value.stride;
            result.binding = value.binding;
            result.set = value.set;
            result.writable = value.writable;
            return result;
        }
        [[nodiscard]] static StorageBinding fromC(const HaylenGpuGraphicsDeviceStorageBinding& value) noexcept {
            StorageBinding result;
            result.slot = value.slot;
            result.stage = static_cast<Stage>(value.stage);
            result.size = value.size;
            result.stride = value.stride;
            result.binding = value.binding;
            result.set = value.set;
            result.writable = value.writable;
            result.next = value.header.next;
            return result;
        }
    };

    // A storage image of a compute program.
    struct StorageImageBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_STORAGE_IMAGE_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.StorageImageBinding";

        std::int32_t slot{};
        TextureType type{};
        PixelFormat format{};
        bool readable{};
        std::int32_t binding{};
        std::int32_t set{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceStorageImageBinding toC(const StorageImageBinding& value) noexcept {
            HaylenGpuGraphicsDeviceStorageImageBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = value.slot;
            result.type = static_cast<std::uint32_t>(value.type);
            result.format = static_cast<std::uint32_t>(value.format);
            result.readable = value.readable;
            result.binding = value.binding;
            result.set = value.set;
            return result;
        }
        [[nodiscard]] static StorageImageBinding fromC(const HaylenGpuGraphicsDeviceStorageImageBinding& value) noexcept {
            StorageImageBinding result;
            result.slot = value.slot;
            result.type = static_cast<TextureType>(value.type);
            result.format = static_cast<PixelFormat>(value.format);
            result.readable = value.readable;
            result.binding = value.binding;
            result.set = value.set;
            result.next = value.header.next;
            return result;
        }
    };

    // A texture slot of a program.
    struct TextureBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_TEXTURE_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.TextureBinding";

        std::int32_t slot{};
        Stage stage{};
        TextureType type{};
        SampleType sampleType{};
        bool multisampled{};
        std::int32_t binding{};
        std::int32_t set{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceTextureBinding toC(const TextureBinding& value) noexcept {
            HaylenGpuGraphicsDeviceTextureBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = value.slot;
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.type = static_cast<std::uint32_t>(value.type);
            result.sampleType = static_cast<std::uint32_t>(value.sampleType);
            result.multisampled = value.multisampled;
            result.binding = value.binding;
            result.set = value.set;
            return result;
        }
        [[nodiscard]] static TextureBinding fromC(const HaylenGpuGraphicsDeviceTextureBinding& value) noexcept {
            TextureBinding result;
            result.slot = value.slot;
            result.stage = static_cast<Stage>(value.stage);
            result.type = static_cast<TextureType>(value.type);
            result.sampleType = static_cast<SampleType>(value.sampleType);
            result.multisampled = value.multisampled;
            result.binding = value.binding;
            result.set = value.set;
            result.next = value.header.next;
            return result;
        }
    };

    // A sampler slot of a program.
    struct SamplerBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_SAMPLER_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.SamplerBinding";

        std::int32_t slot{};
        Stage stage{};
        SamplerType type{};
        std::int32_t binding{};
        std::int32_t set{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceSamplerBinding toC(const SamplerBinding& value) noexcept {
            HaylenGpuGraphicsDeviceSamplerBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = value.slot;
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.type = static_cast<std::uint32_t>(value.type);
            result.binding = value.binding;
            result.set = value.set;
            return result;
        }
        [[nodiscard]] static SamplerBinding fromC(const HaylenGpuGraphicsDeviceSamplerBinding& value) noexcept {
            SamplerBinding result;
            result.slot = value.slot;
            result.stage = static_cast<Stage>(value.stage);
            result.type = static_cast<SamplerType>(value.type);
            result.binding = value.binding;
            result.set = value.set;
            result.next = value.header.next;
            return result;
        }
    };

    // A texture and a sampler that the OpenGL languages combine into one sampler object.
    struct TexturePair {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_TEXTURE_PAIR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.TexturePair";

        Stage stage{};
        std::int32_t texture{};
        std::int32_t sampler{};
        std::string_view glslName{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceTexturePair toC(const TexturePair& value) noexcept {
            HaylenGpuGraphicsDeviceTexturePair result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.texture = value.texture;
            result.sampler = value.sampler;
            result.glslName = haylen::core::ContractValues::toC(value.glslName);
            return result;
        }
        [[nodiscard]] static TexturePair fromC(const HaylenGpuGraphicsDeviceTexturePair& value) noexcept {
            TexturePair result;
            result.stage = static_cast<Stage>(value.stage);
            result.texture = value.texture;
            result.sampler = value.sampler;
            result.glslName = haylen::core::ContractValues::fromC(value.glslName);
            result.next = value.header.next;
            return result;
        }
    };

    // A stream frame of a program, which samples an image that `importFrame` made, or another flat image of floats.
    struct FrameBinding {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.FrameBinding";

        Stage stage{};
        std::int32_t texture{};
        bool planes{};
        std::int32_t chroma{};
        std::int32_t conversion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceFrameBinding toC(const FrameBinding& value) noexcept {
            HaylenGpuGraphicsDeviceFrameBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.texture = value.texture;
            result.planes = value.planes;
            result.chroma = value.chroma;
            result.conversion = value.conversion;
            return result;
        }
        [[nodiscard]] static FrameBinding fromC(const HaylenGpuGraphicsDeviceFrameBinding& value) noexcept {
            FrameBinding result;
            result.stage = static_cast<Stage>(value.stage);
            result.texture = value.texture;
            result.planes = value.planes;
            result.chroma = value.chroma;
            result.conversion = value.conversion;
            result.next = value.header.next;
            return result;
        }
    };

    // A program to make. A render program has a vertex and a fragment stage, and a compute program a compute stage alone.
    struct ProgramOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_PROGRAM_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ProgramOptions";

        GraphicsDeviceClient::StageCode vertex{};
        GraphicsDeviceClient::StageCode fragment{};
        GraphicsDeviceClient::StageCode compute{};
        std::int32_t workgroupSizeX{};
        std::int32_t workgroupSizeY{};
        std::int32_t workgroupSizeZ{};
        std::span<const HaylenGpuGraphicsDeviceAttribute> attributes{};
        std::span<const HaylenGpuGraphicsDeviceBlockBinding> blocks{};
        std::span<const HaylenGpuGraphicsDeviceStorageBinding> storageBuffers{};
        std::span<const HaylenGpuGraphicsDeviceStorageImageBinding> storageImages{};
        std::span<const HaylenGpuGraphicsDeviceTextureBinding> textures{};
        std::span<const HaylenGpuGraphicsDeviceSamplerBinding> samplers{};
        std::span<const HaylenGpuGraphicsDeviceTexturePair> pairs{};
        std::span<const HaylenGpuGraphicsDeviceFrameBinding> frames{};
        std::int32_t views{};
        std::uint64_t constants{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceProgramOptions toC(const ProgramOptions& value) noexcept {
            HaylenGpuGraphicsDeviceProgramOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertex = GraphicsDeviceClient::StageCode::toC(value.vertex);
            result.fragment = GraphicsDeviceClient::StageCode::toC(value.fragment);
            result.compute = GraphicsDeviceClient::StageCode::toC(value.compute);
            result.workgroupSizeX = value.workgroupSizeX;
            result.workgroupSizeY = value.workgroupSizeY;
            result.workgroupSizeZ = value.workgroupSizeZ;
            result.attributes = value.attributes.data();
            result.attributesCount = value.attributes.size();
            result.blocks = value.blocks.data();
            result.blocksCount = value.blocks.size();
            result.storageBuffers = value.storageBuffers.data();
            result.storageBuffersCount = value.storageBuffers.size();
            result.storageImages = value.storageImages.data();
            result.storageImagesCount = value.storageImages.size();
            result.textures = value.textures.data();
            result.texturesCount = value.textures.size();
            result.samplers = value.samplers.data();
            result.samplersCount = value.samplers.size();
            result.pairs = value.pairs.data();
            result.pairsCount = value.pairs.size();
            result.frames = value.frames.data();
            result.framesCount = value.frames.size();
            result.views = value.views;
            result.constants = value.constants;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ProgramOptions fromC(const HaylenGpuGraphicsDeviceProgramOptions& value) noexcept {
            ProgramOptions result;
            result.vertex = GraphicsDeviceClient::StageCode::fromC(value.vertex);
            result.fragment = GraphicsDeviceClient::StageCode::fromC(value.fragment);
            result.compute = GraphicsDeviceClient::StageCode::fromC(value.compute);
            result.workgroupSizeX = value.workgroupSizeX;
            result.workgroupSizeY = value.workgroupSizeY;
            result.workgroupSizeZ = value.workgroupSizeZ;
            result.attributes = value.attributesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceAttribute>() : std::span<const HaylenGpuGraphicsDeviceAttribute>(value.attributes, value.attributesCount);
            result.blocks = value.blocksCount == 0 ? std::span<const HaylenGpuGraphicsDeviceBlockBinding>() : std::span<const HaylenGpuGraphicsDeviceBlockBinding>(value.blocks, value.blocksCount);
            result.storageBuffers = value.storageBuffersCount == 0 ? std::span<const HaylenGpuGraphicsDeviceStorageBinding>() : std::span<const HaylenGpuGraphicsDeviceStorageBinding>(value.storageBuffers, value.storageBuffersCount);
            result.storageImages = value.storageImagesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceStorageImageBinding>() : std::span<const HaylenGpuGraphicsDeviceStorageImageBinding>(value.storageImages, value.storageImagesCount);
            result.textures = value.texturesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceTextureBinding>() : std::span<const HaylenGpuGraphicsDeviceTextureBinding>(value.textures, value.texturesCount);
            result.samplers = value.samplersCount == 0 ? std::span<const HaylenGpuGraphicsDeviceSamplerBinding>() : std::span<const HaylenGpuGraphicsDeviceSamplerBinding>(value.samplers, value.samplersCount);
            result.pairs = value.pairsCount == 0 ? std::span<const HaylenGpuGraphicsDeviceTexturePair>() : std::span<const HaylenGpuGraphicsDeviceTexturePair>(value.pairs, value.pairsCount);
            result.frames = value.framesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceFrameBinding>() : std::span<const HaylenGpuGraphicsDeviceFrameBinding>(value.frames, value.framesCount);
            result.views = value.views;
            result.constants = value.constants;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // How a pipeline steps through a vertex buffer.
    struct VertexBufferLayout {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_VERTEX_BUFFER_LAYOUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.VertexBufferLayout";

        std::int32_t stride{};
        bool perInstance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceVertexBufferLayout toC(const VertexBufferLayout& value) noexcept {
            HaylenGpuGraphicsDeviceVertexBufferLayout result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.stride = value.stride;
            result.perInstance = value.perInstance;
            return result;
        }
        [[nodiscard]] static VertexBufferLayout fromC(const HaylenGpuGraphicsDeviceVertexBufferLayout& value) noexcept {
            VertexBufferLayout result;
            result.stride = value.stride;
            result.perInstance = value.perInstance;
            result.next = value.header.next;
            return result;
        }
    };

    // Where an attribute lies in each element of its buffer.
    struct VertexAttribute {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_VERTEX_ATTRIBUTE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.VertexAttribute";

        std::int32_t location{};
        std::int32_t buffer{};
        std::int32_t offset{};
        VertexFormat format{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceVertexAttribute toC(const VertexAttribute& value) noexcept {
            HaylenGpuGraphicsDeviceVertexAttribute result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.location = value.location;
            result.buffer = value.buffer;
            result.offset = value.offset;
            result.format = static_cast<std::uint32_t>(value.format);
            return result;
        }
        [[nodiscard]] static VertexAttribute fromC(const HaylenGpuGraphicsDeviceVertexAttribute& value) noexcept {
            VertexAttribute result;
            result.location = value.location;
            result.buffer = value.buffer;
            result.offset = value.offset;
            result.format = static_cast<VertexFormat>(value.format);
            result.next = value.header.next;
            return result;
        }
    };

    // How the colors of draws join those under them.
    struct Blend {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BLEND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Blend";

        bool enabled{};
        BlendFactor sourceColor{};
        BlendFactor destinationColor{};
        BlendOperation colorOperation{};
        BlendFactor sourceAlpha{};
        BlendFactor destinationAlpha{};
        BlendOperation alphaOperation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBlend toC(const Blend& value) noexcept {
            HaylenGpuGraphicsDeviceBlend result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.enabled = value.enabled;
            result.sourceColor = static_cast<std::uint32_t>(value.sourceColor);
            result.destinationColor = static_cast<std::uint32_t>(value.destinationColor);
            result.colorOperation = static_cast<std::uint32_t>(value.colorOperation);
            result.sourceAlpha = static_cast<std::uint32_t>(value.sourceAlpha);
            result.destinationAlpha = static_cast<std::uint32_t>(value.destinationAlpha);
            result.alphaOperation = static_cast<std::uint32_t>(value.alphaOperation);
            return result;
        }
        [[nodiscard]] static Blend fromC(const HaylenGpuGraphicsDeviceBlend& value) noexcept {
            Blend result;
            result.enabled = value.enabled;
            result.sourceColor = static_cast<BlendFactor>(value.sourceColor);
            result.destinationColor = static_cast<BlendFactor>(value.destinationColor);
            result.colorOperation = static_cast<BlendOperation>(value.colorOperation);
            result.sourceAlpha = static_cast<BlendFactor>(value.sourceAlpha);
            result.destinationAlpha = static_cast<BlendFactor>(value.destinationAlpha);
            result.alphaOperation = static_cast<BlendOperation>(value.alphaOperation);
            result.next = value.header.next;
            return result;
        }
    };

    // A color target of a pipeline.
    struct ColorTarget {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_COLOR_TARGET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ColorTarget";

        PixelFormat format{};
        std::uint32_t writeMask{};
        GraphicsDeviceClient::Blend blend{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceColorTarget toC(const ColorTarget& value) noexcept {
            HaylenGpuGraphicsDeviceColorTarget result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.format = static_cast<std::uint32_t>(value.format);
            result.writeMask = value.writeMask;
            result.blend = GraphicsDeviceClient::Blend::toC(value.blend);
            return result;
        }
        [[nodiscard]] static ColorTarget fromC(const HaylenGpuGraphicsDeviceColorTarget& value) noexcept {
            ColorTarget result;
            result.format = static_cast<PixelFormat>(value.format);
            result.writeMask = value.writeMask;
            result.blend = GraphicsDeviceClient::Blend::fromC(value.blend);
            result.next = value.header.next;
            return result;
        }
    };

    // The stencil test of the front or the back faces.
    struct StencilFace {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_STENCIL_FACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.StencilFace";

        CompareFunction compare{};
        StencilOperation fail{};
        StencilOperation depthFail{};
        StencilOperation pass{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceStencilFace toC(const StencilFace& value) noexcept {
            HaylenGpuGraphicsDeviceStencilFace result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.compare = static_cast<std::uint32_t>(value.compare);
            result.fail = static_cast<std::uint32_t>(value.fail);
            result.depthFail = static_cast<std::uint32_t>(value.depthFail);
            result.pass = static_cast<std::uint32_t>(value.pass);
            return result;
        }
        [[nodiscard]] static StencilFace fromC(const HaylenGpuGraphicsDeviceStencilFace& value) noexcept {
            StencilFace result;
            result.compare = static_cast<CompareFunction>(value.compare);
            result.fail = static_cast<StencilOperation>(value.fail);
            result.depthFail = static_cast<StencilOperation>(value.depthFail);
            result.pass = static_cast<StencilOperation>(value.pass);
            result.next = value.header.next;
            return result;
        }
    };

    // The depth and stencil tests of a pipeline.
    struct DepthStencil {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_DEPTH_STENCIL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.DepthStencil";

        bool attached{};
        PixelFormat format{};
        CompareFunction depthCompare{};
        bool depthWrite{};
        bool stencilEnabled{};
        GraphicsDeviceClient::StencilFace stencilFront{};
        GraphicsDeviceClient::StencilFace stencilBack{};
        std::uint32_t stencilReadMask{};
        std::uint32_t stencilWriteMask{};
        float depthBias{};
        float depthBiasSlope{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceDepthStencil toC(const DepthStencil& value) noexcept {
            HaylenGpuGraphicsDeviceDepthStencil result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.attached = value.attached;
            result.format = static_cast<std::uint32_t>(value.format);
            result.depthCompare = static_cast<std::uint32_t>(value.depthCompare);
            result.depthWrite = value.depthWrite;
            result.stencilEnabled = value.stencilEnabled;
            result.stencilFront = GraphicsDeviceClient::StencilFace::toC(value.stencilFront);
            result.stencilBack = GraphicsDeviceClient::StencilFace::toC(value.stencilBack);
            result.stencilReadMask = value.stencilReadMask;
            result.stencilWriteMask = value.stencilWriteMask;
            result.depthBias = value.depthBias;
            result.depthBiasSlope = value.depthBiasSlope;
            return result;
        }
        [[nodiscard]] static DepthStencil fromC(const HaylenGpuGraphicsDeviceDepthStencil& value) noexcept {
            DepthStencil result;
            result.attached = value.attached;
            result.format = static_cast<PixelFormat>(value.format);
            result.depthCompare = static_cast<CompareFunction>(value.depthCompare);
            result.depthWrite = value.depthWrite;
            result.stencilEnabled = value.stencilEnabled;
            result.stencilFront = GraphicsDeviceClient::StencilFace::fromC(value.stencilFront);
            result.stencilBack = GraphicsDeviceClient::StencilFace::fromC(value.stencilBack);
            result.stencilReadMask = value.stencilReadMask;
            result.stencilWriteMask = value.stencilWriteMask;
            result.depthBias = value.depthBias;
            result.depthBiasSlope = value.depthBiasSlope;
            result.next = value.header.next;
            return result;
        }
    };

    // A pipeline of draws to make.
    struct PipelineOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_PIPELINE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.PipelineOptions";

        HaylenHandle program{};
        std::span<const HaylenGpuGraphicsDeviceVertexBufferLayout> buffers{};
        std::span<const HaylenGpuGraphicsDeviceVertexAttribute> attributes{};
        Primitive primitive{};
        IndexType indexType{};
        std::span<const HaylenGpuGraphicsDeviceColorTarget> colors{};
        GraphicsDeviceClient::DepthStencil depthStencil{};
        CullMode cullMode{};
        FrontFace frontFace{};
        std::int32_t sampleCount{};
        bool alphaToCoverage{};
        bool swapchain{};
        bool coarseShading{};
        GraphicsQueueClient queue{};
        std::string_view label{};
        HaylenHandle kept{};
        bool colorOnly{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDevicePipelineOptions toC(const PipelineOptions& value) noexcept {
            HaylenGpuGraphicsDevicePipelineOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.program = value.program;
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.attributes = value.attributes.data();
            result.attributesCount = value.attributes.size();
            result.primitive = static_cast<std::uint32_t>(value.primitive);
            result.indexType = static_cast<std::uint32_t>(value.indexType);
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.depthStencil = GraphicsDeviceClient::DepthStencil::toC(value.depthStencil);
            result.cullMode = static_cast<std::uint32_t>(value.cullMode);
            result.frontFace = static_cast<std::uint32_t>(value.frontFace);
            result.sampleCount = value.sampleCount;
            result.alphaToCoverage = value.alphaToCoverage;
            result.swapchain = value.swapchain;
            result.coarseShading = value.coarseShading;
            result.queue = value.queue.getObject();
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            result.colorOnly = value.colorOnly;
            return result;
        }
        [[nodiscard]] static PipelineOptions fromC(const HaylenGpuGraphicsDevicePipelineOptions& value) noexcept {
            PipelineOptions result;
            result.program = value.program;
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenGpuGraphicsDeviceVertexBufferLayout>() : std::span<const HaylenGpuGraphicsDeviceVertexBufferLayout>(value.buffers, value.buffersCount);
            result.attributes = value.attributesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceVertexAttribute>() : std::span<const HaylenGpuGraphicsDeviceVertexAttribute>(value.attributes, value.attributesCount);
            result.primitive = static_cast<Primitive>(value.primitive);
            result.indexType = static_cast<IndexType>(value.indexType);
            result.colors = value.colorsCount == 0 ? std::span<const HaylenGpuGraphicsDeviceColorTarget>() : std::span<const HaylenGpuGraphicsDeviceColorTarget>(value.colors, value.colorsCount);
            result.depthStencil = GraphicsDeviceClient::DepthStencil::fromC(value.depthStencil);
            result.cullMode = static_cast<CullMode>(value.cullMode);
            result.frontFace = static_cast<FrontFace>(value.frontFace);
            result.sampleCount = value.sampleCount;
            result.alphaToCoverage = value.alphaToCoverage;
            result.swapchain = value.swapchain;
            result.coarseShading = value.coarseShading;
            result.queue = GraphicsQueueClient(value.queue);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.colorOnly = value.colorOnly;
            result.next = value.header.next;
            return result;
        }
    };

    // A pipeline of dispatches to make.
    struct ComputePipelineOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_COMPUTE_PIPELINE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ComputePipelineOptions";

        HaylenHandle program{};
        GraphicsQueueClient queue{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceComputePipelineOptions toC(const ComputePipelineOptions& value) noexcept {
            HaylenGpuGraphicsDeviceComputePipelineOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.program = value.program;
            result.queue = value.queue.getObject();
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static ComputePipelineOptions fromC(const HaylenGpuGraphicsDeviceComputePipelineOptions& value) noexcept {
            ComputePipelineOptions result;
            result.program = value.program;
            result.queue = GraphicsQueueClient(value.queue);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // A color attachment of an offscreen pass.
    struct ColorAttachment {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_COLOR_ATTACHMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ColorAttachment";

        HaylenHandle image{};
        std::int32_t mipLevel{};
        std::int32_t layer{};
        Load load{};
        Store store{};
        haylen::math::Color clear{0.0F, 0.0F, 0.0F, 0.0F};
        HaylenHandle resolve{};
        std::int32_t resolveMipLevel{};
        std::int32_t resolveLayer{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceColorAttachment toC(const ColorAttachment& value) noexcept {
            HaylenGpuGraphicsDeviceColorAttachment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.load = static_cast<std::uint32_t>(value.load);
            result.store = static_cast<std::uint32_t>(value.store);
            result.clear = haylen::core::ContractValues::toC(value.clear);
            result.resolve = value.resolve;
            result.resolveMipLevel = value.resolveMipLevel;
            result.resolveLayer = value.resolveLayer;
            return result;
        }
        [[nodiscard]] static ColorAttachment fromC(const HaylenGpuGraphicsDeviceColorAttachment& value) noexcept {
            ColorAttachment result;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.load = static_cast<Load>(value.load);
            result.store = static_cast<Store>(value.store);
            result.clear = haylen::core::ContractValues::fromC(value.clear);
            result.resolve = value.resolve;
            result.resolveMipLevel = value.resolveMipLevel;
            result.resolveLayer = value.resolveLayer;
            result.next = value.header.next;
            return result;
        }
    };

    // The depth and stencil attachment of an offscreen pass.
    struct DepthStencilAttachment {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_DEPTH_STENCIL_ATTACHMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.DepthStencilAttachment";

        HaylenHandle image{};
        std::int32_t mipLevel{};
        std::int32_t layer{};
        Load depthLoad{};
        Store depthStore{};
        float clearDepth{};
        Load stencilLoad{};
        Store stencilStore{};
        std::uint32_t clearStencil{};
        HaylenHandle resolve{};
        std::int32_t resolveMipLevel{};
        std::int32_t resolveLayer{};
        DepthResolve resolveMode{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceDepthStencilAttachment toC(const DepthStencilAttachment& value) noexcept {
            HaylenGpuGraphicsDeviceDepthStencilAttachment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.depthLoad = static_cast<std::uint32_t>(value.depthLoad);
            result.depthStore = static_cast<std::uint32_t>(value.depthStore);
            result.clearDepth = value.clearDepth;
            result.stencilLoad = static_cast<std::uint32_t>(value.stencilLoad);
            result.stencilStore = static_cast<std::uint32_t>(value.stencilStore);
            result.clearStencil = value.clearStencil;
            result.resolve = value.resolve;
            result.resolveMipLevel = value.resolveMipLevel;
            result.resolveLayer = value.resolveLayer;
            result.resolveMode = static_cast<std::uint32_t>(value.resolveMode);
            return result;
        }
        [[nodiscard]] static DepthStencilAttachment fromC(const HaylenGpuGraphicsDeviceDepthStencilAttachment& value) noexcept {
            DepthStencilAttachment result;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.depthLoad = static_cast<Load>(value.depthLoad);
            result.depthStore = static_cast<Store>(value.depthStore);
            result.clearDepth = value.clearDepth;
            result.stencilLoad = static_cast<Load>(value.stencilLoad);
            result.stencilStore = static_cast<Store>(value.stencilStore);
            result.clearStencil = value.clearStencil;
            result.resolve = value.resolve;
            result.resolveMipLevel = value.resolveMipLevel;
            result.resolveLayer = value.resolveLayer;
            result.resolveMode = static_cast<DepthResolve>(value.resolveMode);
            result.next = value.header.next;
            return result;
        }
    };

    // A pass of draws. A pass without attachments draws into the swapchain of its surface, whose load, clear color, clear depth and clear stencil are those of the pass.
    struct PassOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_PASS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.PassOptions";

        std::span<const HaylenGpuGraphicsDeviceColorAttachment> colors{};
        GraphicsDeviceClient::DepthStencilAttachment depthStencil{};
        Load load{};
        haylen::math::Color clear{0.0F, 0.0F, 0.0F, 0.0F};
        float clearDepth{};
        std::uint32_t clearStencil{};
        std::string_view label{};
        std::int32_t surface{};
        std::int32_t views{};
        HaylenHandle queries{};
        HaylenHandle shadingRates{};
        bool colorOnly{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDevicePassOptions toC(const PassOptions& value) noexcept {
            HaylenGpuGraphicsDevicePassOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.depthStencil = GraphicsDeviceClient::DepthStencilAttachment::toC(value.depthStencil);
            result.load = static_cast<std::uint32_t>(value.load);
            result.clear = haylen::core::ContractValues::toC(value.clear);
            result.clearDepth = value.clearDepth;
            result.clearStencil = value.clearStencil;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.surface = value.surface;
            result.views = value.views;
            result.queries = value.queries;
            result.shadingRates = value.shadingRates;
            result.colorOnly = value.colorOnly;
            return result;
        }
        [[nodiscard]] static PassOptions fromC(const HaylenGpuGraphicsDevicePassOptions& value) noexcept {
            PassOptions result;
            result.colors = value.colorsCount == 0 ? std::span<const HaylenGpuGraphicsDeviceColorAttachment>() : std::span<const HaylenGpuGraphicsDeviceColorAttachment>(value.colors, value.colorsCount);
            result.depthStencil = GraphicsDeviceClient::DepthStencilAttachment::fromC(value.depthStencil);
            result.load = static_cast<Load>(value.load);
            result.clear = haylen::core::ContractValues::fromC(value.clear);
            result.clearDepth = value.clearDepth;
            result.clearStencil = value.clearStencil;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.surface = value.surface;
            result.views = value.views;
            result.queries = value.queries;
            result.shadingRates = value.shadingRates;
            result.colorOnly = value.colorOnly;
            result.next = value.header.next;
            return result;
        }
    };

    // What the draws and the dispatches after them read, each list by the bind slots of the program, with 0 for a slot that it leaves empty.
    struct Bindings {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BINDINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Bindings";

        std::span<const HaylenHandle> vertexBuffers{};
        std::span<const int32_t> vertexOffsets{};
        HaylenHandle indexBuffer{};
        std::int32_t indexOffset{};
        std::span<const HaylenHandle> uniformBuffers{};
        std::span<const uint64_t> uniformOffsets{};
        std::span<const HaylenHandle> storageBuffers{};
        std::span<const HaylenHandle> textures{};
        std::span<const HaylenHandle> samplers{};
        std::span<const HaylenHandle> storageImages{};
        std::span<const int32_t> storageLevels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBindings toC(const Bindings& value) noexcept {
            HaylenGpuGraphicsDeviceBindings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertexBuffers = value.vertexBuffers.data();
            result.vertexBuffersCount = value.vertexBuffers.size();
            result.vertexOffsets = value.vertexOffsets.data();
            result.vertexOffsetsCount = value.vertexOffsets.size();
            result.indexBuffer = value.indexBuffer;
            result.indexOffset = value.indexOffset;
            result.uniformBuffers = value.uniformBuffers.data();
            result.uniformBuffersCount = value.uniformBuffers.size();
            result.uniformOffsets = value.uniformOffsets.data();
            result.uniformOffsetsCount = value.uniformOffsets.size();
            result.storageBuffers = value.storageBuffers.data();
            result.storageBuffersCount = value.storageBuffers.size();
            result.textures = value.textures.data();
            result.texturesCount = value.textures.size();
            result.samplers = value.samplers.data();
            result.samplersCount = value.samplers.size();
            result.storageImages = value.storageImages.data();
            result.storageImagesCount = value.storageImages.size();
            result.storageLevels = value.storageLevels.data();
            result.storageLevelsCount = value.storageLevels.size();
            return result;
        }
        [[nodiscard]] static Bindings fromC(const HaylenGpuGraphicsDeviceBindings& value) noexcept {
            Bindings result;
            result.vertexBuffers = value.vertexBuffersCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.vertexBuffers, value.vertexBuffersCount);
            result.vertexOffsets = value.vertexOffsetsCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.vertexOffsets, value.vertexOffsetsCount);
            result.indexBuffer = value.indexBuffer;
            result.indexOffset = value.indexOffset;
            result.uniformBuffers = value.uniformBuffersCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.uniformBuffers, value.uniformBuffersCount);
            result.uniformOffsets = value.uniformOffsetsCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(value.uniformOffsets, value.uniformOffsetsCount);
            result.storageBuffers = value.storageBuffersCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.storageBuffers, value.storageBuffersCount);
            result.textures = value.texturesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.textures, value.texturesCount);
            result.samplers = value.samplersCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.samplers, value.samplersCount);
            result.storageImages = value.storageImagesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.storageImages, value.storageImagesCount);
            result.storageLevels = value.storageLevelsCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.storageLevels, value.storageLevelsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The draws that one call reads from a buffer of indirect arguments, `count` records of four words without indices, the vertices, the instances, the first vertex and the first instance, or of five with them, the indices, the instances, the first index, the base added to each index and the first instance.
    struct IndirectDraws {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_INDIRECT_DRAWS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.IndirectDraws";

        HaylenHandle arguments{};
        std::uint64_t offset{};
        std::int32_t count{};
        std::uint64_t stride{};
        HaylenHandle countBuffer{};
        std::uint64_t countOffset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceIndirectDraws toC(const IndirectDraws& value) noexcept {
            HaylenGpuGraphicsDeviceIndirectDraws result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.arguments = value.arguments;
            result.offset = value.offset;
            result.count = value.count;
            result.stride = value.stride;
            result.countBuffer = value.countBuffer;
            result.countOffset = value.countOffset;
            return result;
        }
        [[nodiscard]] static IndirectDraws fromC(const HaylenGpuGraphicsDeviceIndirectDraws& value) noexcept {
            IndirectDraws result;
            result.arguments = value.arguments;
            result.offset = value.offset;
            result.count = value.count;
            result.stride = value.stride;
            result.countBuffer = value.countBuffer;
            result.countOffset = value.countOffset;
            result.next = value.header.next;
            return result;
        }
    };

    // The attachments of the passes that a bundle runs in.
    struct BundleOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_BUNDLE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.BundleOptions";

        std::span<const uint32_t> colors{};
        bool hasDepthStencil{};
        PixelFormat depthStencil{};
        std::int32_t sampleCount{};
        std::int32_t views{};
        bool swapchain{};
        std::string_view label{};
        bool colorOnly{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceBundleOptions toC(const BundleOptions& value) noexcept {
            HaylenGpuGraphicsDeviceBundleOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.hasDepthStencil = value.hasDepthStencil;
            result.depthStencil = static_cast<std::uint32_t>(value.depthStencil);
            result.sampleCount = value.sampleCount;
            result.views = value.views;
            result.swapchain = value.swapchain;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.colorOnly = value.colorOnly;
            return result;
        }
        [[nodiscard]] static BundleOptions fromC(const HaylenGpuGraphicsDeviceBundleOptions& value) noexcept {
            BundleOptions result;
            result.colors = value.colorsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.colors, value.colorsCount);
            result.hasDepthStencil = value.hasDepthStencil;
            result.depthStencil = static_cast<PixelFormat>(value.depthStencil);
            result.sampleCount = value.sampleCount;
            result.views = value.views;
            result.swapchain = value.swapchain;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.colorOnly = value.colorOnly;
            result.next = value.header.next;
            return result;
        }
    };

    // A set of occlusion queries to make.
    struct QuerySetOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_QUERY_SET_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.QuerySetOptions";

        std::int32_t count{};
        std::string_view label{};
        HaylenHandle kept{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceQuerySetOptions toC(const QuerySetOptions& value) noexcept {
            HaylenGpuGraphicsDeviceQuerySetOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.count = value.count;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.kept = value.kept;
            return result;
        }
        [[nodiscard]] static QuerySetOptions fromC(const HaylenGpuGraphicsDeviceQuerySetOptions& value) noexcept {
            QuerySetOptions result;
            result.count = value.count;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.kept = value.kept;
            result.next = value.header.next;
            return result;
        }
    };

    // New pixels for a region of a dynamic image.
    struct ImageWrite {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_WRITE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.ImageWrite";

        HaylenHandle image{};
        std::int32_t mipLevel{};
        std::int32_t layer{};
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t width{};
        std::int32_t height{};
        std::span<const std::byte> pixels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceImageWrite toC(const ImageWrite& value) noexcept {
            HaylenGpuGraphicsDeviceImageWrite result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            return result;
        }
        [[nodiscard]] static ImageWrite fromC(const HaylenGpuGraphicsDeviceImageWrite& value) noexcept {
            ImageWrite result;
            result.image = value.image;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.next = value.header.next;
            return result;
        }
    };

    // The time that the GPU took for a pass of a frame.
    struct PassTime {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_PASS_TIME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.PassTime";

        std::string_view label{};
        bool compute{};
        double seconds{};
        std::uint64_t frame{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDevicePassTime toC(const PassTime& value) noexcept {
            HaylenGpuGraphicsDevicePassTime result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.compute = value.compute;
            result.seconds = value.seconds;
            result.frame = value.frame;
            return result;
        }
        [[nodiscard]] static PassTime fromC(const HaylenGpuGraphicsDevicePassTime& value) noexcept {
            PassTime result;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.compute = value.compute;
            result.seconds = value.seconds;
            result.frame = value.frame;
            result.next = value.header.next;
            return result;
        }
    };

    // The time that the GPU took for a frame.
    struct FrameTime {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_FRAME_TIME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.FrameTime";

        bool measured{};
        double seconds{};
        std::uint64_t frame{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceFrameTime toC(const FrameTime& value) noexcept {
            HaylenGpuGraphicsDeviceFrameTime result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.measured = value.measured;
            result.seconds = value.seconds;
            result.frame = value.frame;
            return result;
        }
        [[nodiscard]] static FrameTime fromC(const HaylenGpuGraphicsDeviceFrameTime& value) noexcept {
            FrameTime result;
            result.measured = value.measured;
            result.seconds = value.seconds;
            result.frame = value.frame;
            result.next = value.header.next;
            return result;
        }
    };

    // How many objects of one kind exist.
    struct Pool {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_POOL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Pool";

        std::string_view name{};
        std::int32_t used{};
        std::int32_t size{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDevicePool toC(const Pool& value) noexcept {
            HaylenGpuGraphicsDevicePool result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.used = value.used;
            result.size = value.size;
            return result;
        }
        [[nodiscard]] static Pool fromC(const HaylenGpuGraphicsDevicePool& value) noexcept {
            Pool result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.used = value.used;
            result.size = value.size;
            result.next = value.header.next;
            return result;
        }
    };

    // How many pipelines a device made since it started.
    struct PipelineCounts {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_PIPELINE_COUNTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.PipelineCounts";

        std::uint64_t compiled{};
        std::uint64_t restored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDevicePipelineCounts toC(const PipelineCounts& value) noexcept {
            HaylenGpuGraphicsDevicePipelineCounts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.compiled = value.compiled;
            result.restored = value.restored;
            return result;
        }
        [[nodiscard]] static PipelineCounts fromC(const HaylenGpuGraphicsDevicePipelineCounts& value) noexcept {
            PipelineCounts result;
            result.compiled = value.compiled;
            result.restored = value.restored;
            result.next = value.header.next;
            return result;
        }
    };

    // The tool that captures the frames of the device.
    struct CaptureSupport {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_CAPTURE_SUPPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.CaptureSupport";

        CaptureTool tool{};
        std::string_view missing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceCaptureSupport toC(const CaptureSupport& value) noexcept {
            HaylenGpuGraphicsDeviceCaptureSupport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tool = static_cast<std::uint32_t>(value.tool);
            result.missing = haylen::core::ContractValues::toC(value.missing);
            return result;
        }
        [[nodiscard]] static CaptureSupport fromC(const HaylenGpuGraphicsDeviceCaptureSupport& value) noexcept {
            CaptureSupport result;
            result.tool = static_cast<CaptureTool>(value.tool);
            result.missing = haylen::core::ContractValues::fromC(value.missing);
            result.next = value.header.next;
            return result;
        }
    };

    // The range of the swapchains of the device.
    struct DynamicRange {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_DYNAMIC_RANGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.DynamicRange";

        bool extended{};
        std::string_view missing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceDynamicRange toC(const DynamicRange& value) noexcept {
            HaylenGpuGraphicsDeviceDynamicRange result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.extended = value.extended;
            result.missing = haylen::core::ContractValues::toC(value.missing);
            return result;
        }
        [[nodiscard]] static DynamicRange fromC(const HaylenGpuGraphicsDeviceDynamicRange& value) noexcept {
            DynamicRange result;
            result.extended = value.extended;
            result.missing = haylen::core::ContractValues::fromC(value.missing);
            result.next = value.header.next;
            return result;
        }
    };

    // The colors of the swapchains of the device.
    struct Gamut {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_DEVICE_GAMUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsDevice.Gamut";

        bool displayP3{};
        std::string_view missing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsDeviceGamut toC(const Gamut& value) noexcept {
            HaylenGpuGraphicsDeviceGamut result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.displayP3 = value.displayP3;
            result.missing = haylen::core::ContractValues::toC(value.missing);
            return result;
        }
        [[nodiscard]] static Gamut fromC(const HaylenGpuGraphicsDeviceGamut& value) noexcept {
            Gamut result;
            result.displayP3 = value.displayP3;
            result.missing = haylen::core::ContractValues::fromC(value.missing);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.GraphicsDevice";

    GraphicsDeviceClient() = default;
    explicit GraphicsDeviceClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGraphicsDeviceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getApi == nullptr) {
            return "the function \"getApi\"";
        }
        if (table->getLanguage == nullptr) {
            return "the function \"getLanguage\"";
        }
        if (table->getCapabilities == nullptr) {
            return "the function \"getCapabilities\"";
        }
        if (table->getFormatSupport == nullptr) {
            return "the function \"getFormatSupport\"";
        }
        if (table->getNativeHandles == nullptr) {
            return "the function \"getNativeHandles\"";
        }
        if (table->getNativeImage == nullptr) {
            return "the function \"getNativeImage\"";
        }
        if (table->getNativeBuffer == nullptr) {
            return "the function \"getNativeBuffer\"";
        }
        if (table->beginNativeScope == nullptr) {
            return "the function \"beginNativeScope\"";
        }
        if (table->endNativeScope == nullptr) {
            return "the function \"endNativeScope\"";
        }
        if (table->getAdapterName == nullptr) {
            return "the function \"getAdapterName\"";
        }
        if (table->getFrameTime == nullptr) {
            return "the function \"getFrameTime\"";
        }
        if (table->setPassTiming == nullptr) {
            return "the function \"setPassTiming\"";
        }
        if (table->readPassTimes == nullptr) {
            return "the function \"readPassTimes\"";
        }
        if (table->getInputAge == nullptr) {
            return "the function \"getInputAge\"";
        }
        if (table->readPools == nullptr) {
            return "the function \"readPools\"";
        }
        if (table->getSpareBytes == nullptr) {
            return "the function \"getSpareBytes\"";
        }
        if (table->isLost == nullptr) {
            return "the function \"isLost\"";
        }
        if (table->makeBuffer == nullptr) {
            return "the function \"makeBuffer\"";
        }
        if (table->makeImage == nullptr) {
            return "the function \"makeImage\"";
        }
        if (table->makeSampler == nullptr) {
            return "the function \"makeSampler\"";
        }
        if (table->makeProgram == nullptr) {
            return "the function \"makeProgram\"";
        }
        if (table->makePipeline == nullptr) {
            return "the function \"makePipeline\"";
        }
        if (table->makeComputePipeline == nullptr) {
            return "the function \"makeComputePipeline\"";
        }
        if (table->makeView == nullptr) {
            return "the function \"makeView\"";
        }
        if (table->importImage == nullptr) {
            return "the function \"importImage\"";
        }
        if (table->importFrame == nullptr) {
            return "the function \"importFrame\"";
        }
        if (table->prepareProgram == nullptr) {
            return "the function \"prepareProgram\"";
        }
        if (table->getPipelineState == nullptr) {
            return "the function \"getPipelineState\"";
        }
        if (table->getPipelineCounts == nullptr) {
            return "the function \"getPipelineCounts\"";
        }
        if (table->keepPipelines == nullptr) {
            return "the function \"keepPipelines\"";
        }
        if (table->makeQuerySet == nullptr) {
            return "the function \"makeQuerySet\"";
        }
        if (table->getOcclusion == nullptr) {
            return "the function \"getOcclusion\"";
        }
        if (table->continueHandles == nullptr) {
            return "the function \"continueHandles\"";
        }
        if (table->getLastSlot == nullptr) {
            return "the function \"getLastSlot\"";
        }
        if (table->destroyBuffer == nullptr) {
            return "the function \"destroyBuffer\"";
        }
        if (table->destroyImage == nullptr) {
            return "the function \"destroyImage\"";
        }
        if (table->destroySampler == nullptr) {
            return "the function \"destroySampler\"";
        }
        if (table->destroyProgram == nullptr) {
            return "the function \"destroyProgram\"";
        }
        if (table->destroyPipeline == nullptr) {
            return "the function \"destroyPipeline\"";
        }
        if (table->destroyBundle == nullptr) {
            return "the function \"destroyBundle\"";
        }
        if (table->destroyQuerySet == nullptr) {
            return "the function \"destroyQuerySet\"";
        }
        if (table->writeBuffer == nullptr) {
            return "the function \"writeBuffer\"";
        }
        if (table->copyBuffer == nullptr) {
            return "the function \"copyBuffer\"";
        }
        if (table->copyBlocks == nullptr) {
            return "the function \"copyBlocks\"";
        }
        if (table->writeImages == nullptr) {
            return "the function \"writeImages\"";
        }
        if (table->generateMipmaps == nullptr) {
            return "the function \"generateMipmaps\"";
        }
        if (table->beginPass == nullptr) {
            return "the function \"beginPass\"";
        }
        if (table->getPassTurns == nullptr) {
            return "the function \"getPassTurns\"";
        }
        if (table->applyViewport == nullptr) {
            return "the function \"applyViewport\"";
        }
        if (table->applyScissor == nullptr) {
            return "the function \"applyScissor\"";
        }
        if (table->applyPipeline == nullptr) {
            return "the function \"applyPipeline\"";
        }
        if (table->applyBindings == nullptr) {
            return "the function \"applyBindings\"";
        }
        if (table->applyUniforms == nullptr) {
            return "the function \"applyUniforms\"";
        }
        if (table->applyStencilReference == nullptr) {
            return "the function \"applyStencilReference\"";
        }
        if (table->applyBlendColor == nullptr) {
            return "the function \"applyBlendColor\"";
        }
        if (table->draw == nullptr) {
            return "the function \"draw\"";
        }
        if (table->drawIndirect == nullptr) {
            return "the function \"drawIndirect\"";
        }
        if (table->endPass == nullptr) {
            return "the function \"endPass\"";
        }
        if (table->beginOcclusionQuery == nullptr) {
            return "the function \"beginOcclusionQuery\"";
        }
        if (table->endOcclusionQuery == nullptr) {
            return "the function \"endOcclusionQuery\"";
        }
        if (table->beginBundle == nullptr) {
            return "the function \"beginBundle\"";
        }
        if (table->endBundle == nullptr) {
            return "the function \"endBundle\"";
        }
        if (table->runBundle == nullptr) {
            return "the function \"runBundle\"";
        }
        if (table->beginComputePass == nullptr) {
            return "the function \"beginComputePass\"";
        }
        if (table->applyComputePipeline == nullptr) {
            return "the function \"applyComputePipeline\"";
        }
        if (table->applyComputeBindings == nullptr) {
            return "the function \"applyComputeBindings\"";
        }
        if (table->dispatch == nullptr) {
            return "the function \"dispatch\"";
        }
        if (table->dispatchIndirect == nullptr) {
            return "the function \"dispatchIndirect\"";
        }
        if (table->endComputePass == nullptr) {
            return "the function \"endComputePass\"";
        }
        if (table->pushDebugGroup == nullptr) {
            return "the function \"pushDebugGroup\"";
        }
        if (table->popDebugGroup == nullptr) {
            return "the function \"popDebugGroup\"";
        }
        if (table->commit == nullptr) {
            return "the function \"commit\"";
        }
        if (table->presentWithWindow == nullptr) {
            return "the function \"presentWithWindow\"";
        }
        if (table->waitForDisplay == nullptr) {
            return "the function \"waitForDisplay\"";
        }
        if (table->canTakeFrame == nullptr) {
            return "the function \"canTakeFrame\"";
        }
        if (table->paceWindow == nullptr) {
            return "the function \"paceWindow\"";
        }
        if (table->trim == nullptr) {
            return "the function \"trim\"";
        }
        if (table->resizeSurface == nullptr) {
            return "the function \"resizeSurface\"";
        }
        if (table->setVsync == nullptr) {
            return "the function \"setVsync\"";
        }
        if (table->detachSurface == nullptr) {
            return "the function \"detachSurface\"";
        }
        if (table->attachSurface == nullptr) {
            return "the function \"attachSurface\"";
        }
        if (table->addSurface == nullptr) {
            return "the function \"addSurface\"";
        }
        if (table->removeSurface == nullptr) {
            return "the function \"removeSurface\"";
        }
        if (table->readImage == nullptr) {
            return "the function \"readImage\"";
        }
        if (table->readBuffer == nullptr) {
            return "the function \"readBuffer\"";
        }
        if (table->getCaptureSupport == nullptr) {
            return "the function \"getCaptureSupport\"";
        }
        if (table->getDynamicRange == nullptr) {
            return "the function \"getDynamicRange\"";
        }
        if (table->getGamut == nullptr) {
            return "the function \"getGamut\"";
        }
        if (table->beginCapture == nullptr) {
            return "the function \"beginCapture\"";
        }
        if (table->endCapture == nullptr) {
            return "the function \"endCapture\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] Api getApi() const noexcept {
        return static_cast<Api>(table->getApi(self));
    }

    [[nodiscard]] Language getLanguage() const noexcept {
        return static_cast<Language>(table->getLanguage(self));
    }

    [[nodiscard]] DeviceCapabilities getCapabilities() const noexcept {
        HaylenGpuDeviceCapabilities result{};
        table->getCapabilities(self, &result);
        return DeviceCapabilities::fromC(result);
    }

    [[nodiscard]] GraphicsDeviceClient::FormatSupport getFormatSupport(PixelFormat format) const noexcept {
        HaylenGpuGraphicsDeviceFormatSupport result{};
        table->getFormatSupport(self, static_cast<std::uint32_t>(format), &result);
        return GraphicsDeviceClient::FormatSupport::fromC(result);
    }

    [[nodiscard]] NativeHandles getNativeHandles() const noexcept {
        HaylenGpuNativeHandles result{};
        table->getNativeHandles(self, &result);
        return NativeHandles::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Image getNativeImage(HaylenHandle image) const {
        HaylenGpuNativeInteropImage result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNativeImage(self, image, &result, failure.getError());
        failure.check(code, kName, "getNativeImage");
        return NativeInteropClient::Image::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Buffer getNativeBuffer(HaylenHandle buffer) const {
        HaylenGpuNativeInteropBuffer result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNativeBuffer(self, buffer, &result, failure.getError());
        failure.check(code, kName, "getNativeBuffer");
        return NativeInteropClient::Buffer::fromC(result);
    }

    [[nodiscard]] NativeInteropClient::Scope beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) const {
        HaylenGpuNativeInteropScope result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginNativeScope(self, uses.data(), uses.size(), &result, failure.getError());
        failure.check(code, kName, "beginNativeScope");
        return NativeInteropClient::Scope::fromC(result);
    }

    void endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endNativeScope(self, left.data(), left.size(), failure.getError());
        failure.check(code, kName, "endNativeScope");
    }

    [[nodiscard]] std::string_view getAdapterName() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAdapterName(self, &result, failure.getError());
        failure.check(code, kName, "getAdapterName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] GraphicsDeviceClient::FrameTime getFrameTime() const noexcept {
        HaylenGpuGraphicsDeviceFrameTime result{};
        table->getFrameTime(self, &result);
        return GraphicsDeviceClient::FrameTime::fromC(result);
    }

    void setPassTiming(bool enabled) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPassTiming(self, enabled, failure.getError());
        failure.check(code, kName, "setPassTiming");
    }

    void readPassTimes(HaylenSink times) const noexcept {
        table->readPassTimes(self, times);
    }

    [[nodiscard]] double getInputAge() const noexcept {
        return table->getInputAge(self);
    }

    void readPools(HaylenSink pools) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPools(self, pools, failure.getError());
        failure.check(code, kName, "readPools");
    }

    [[nodiscard]] std::uint64_t getSpareBytes() const noexcept {
        return table->getSpareBytes(self);
    }

    [[nodiscard]] bool isLost() const noexcept {
        return table->isLost(self);
    }

    [[nodiscard]] HaylenHandle makeBuffer(const GraphicsDeviceClient::BufferOptions& options) const {
        const HaylenGpuGraphicsDeviceBufferOptions optionsValue = GraphicsDeviceClient::BufferOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeBuffer(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeBuffer");
        return result;
    }

    [[nodiscard]] HaylenHandle makeImage(const GraphicsDeviceClient::ImageOptions& options) const {
        const HaylenGpuGraphicsDeviceImageOptions optionsValue = GraphicsDeviceClient::ImageOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeImage(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeImage");
        return result;
    }

    [[nodiscard]] HaylenHandle makeSampler(const GraphicsDeviceClient::SamplerOptions& options) const {
        const HaylenGpuGraphicsDeviceSamplerOptions optionsValue = GraphicsDeviceClient::SamplerOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeSampler(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeSampler");
        return result;
    }

    [[nodiscard]] HaylenHandle makeProgram(const GraphicsDeviceClient::ProgramOptions& options) const {
        const HaylenGpuGraphicsDeviceProgramOptions optionsValue = GraphicsDeviceClient::ProgramOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeProgram(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeProgram");
        return result;
    }

    [[nodiscard]] HaylenHandle makePipeline(const GraphicsDeviceClient::PipelineOptions& options) const {
        const HaylenGpuGraphicsDevicePipelineOptions optionsValue = GraphicsDeviceClient::PipelineOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makePipeline(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makePipeline");
        return result;
    }

    [[nodiscard]] HaylenHandle makeComputePipeline(const GraphicsDeviceClient::ComputePipelineOptions& options) const {
        const HaylenGpuGraphicsDeviceComputePipelineOptions optionsValue = GraphicsDeviceClient::ComputePipelineOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeComputePipeline(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeComputePipeline");
        return result;
    }

    [[nodiscard]] HaylenHandle makeView(const GraphicsDeviceClient::ViewOptions& options) const {
        const HaylenGpuGraphicsDeviceViewOptions optionsValue = GraphicsDeviceClient::ViewOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeView(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeView");
        return result;
    }

    [[nodiscard]] HaylenHandle importImage(const GraphicsDeviceClient::ExternalImage& image) const {
        const HaylenGpuGraphicsDeviceExternalImage imageValue = GraphicsDeviceClient::ExternalImage::toC(image);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->importImage(self, &imageValue, &result, failure.getError());
        failure.check(code, kName, "importImage");
        return result;
    }

    [[nodiscard]] HaylenHandle importFrame(const GraphicsDeviceClient::ExternalFrame& frame) const {
        const HaylenGpuGraphicsDeviceExternalFrame frameValue = GraphicsDeviceClient::ExternalFrame::toC(frame);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->importFrame(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "importFrame");
        return result;
    }

    [[nodiscard]] GraphicsPreparationClient prepareProgram(const GraphicsDeviceClient::ProgramOptions& program, GraphicsQueueClient queue) const {
        const HaylenGpuGraphicsDeviceProgramOptions programValue = GraphicsDeviceClient::ProgramOptions::toC(program);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepareProgram(self, &programValue, queue.getObject(), &result, failure.getError());
        failure.check(code, kName, "prepareProgram");
        return GraphicsPreparationClient(result);
    }

    [[nodiscard]] PipelineState getPipelineState(HaylenHandle pipeline) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPipelineState(self, pipeline, &result, failure.getError());
        failure.check(code, kName, "getPipelineState");
        return static_cast<PipelineState>(result);
    }

    [[nodiscard]] GraphicsDeviceClient::PipelineCounts getPipelineCounts() const noexcept {
        HaylenGpuGraphicsDevicePipelineCounts result{};
        table->getPipelineCounts(self, &result);
        return GraphicsDeviceClient::PipelineCounts::fromC(result);
    }

    void keepPipelines(GraphicsQueueClient queue) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->keepPipelines(self, queue.getObject(), failure.getError());
        failure.check(code, kName, "keepPipelines");
    }

    [[nodiscard]] HaylenHandle makeQuerySet(const GraphicsDeviceClient::QuerySetOptions& options) const {
        const HaylenGpuGraphicsDeviceQuerySetOptions optionsValue = GraphicsDeviceClient::QuerySetOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeQuerySet(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeQuerySet");
        return result;
    }

    [[nodiscard]] GraphicsDeviceClient::Occlusion getOcclusion(HaylenHandle queries, std::int32_t index) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOcclusion(self, queries, index, &result, failure.getError());
        failure.check(code, kName, "getOcclusion");
        return static_cast<GraphicsDeviceClient::Occlusion>(result);
    }

    void continueHandles(std::uint32_t losses, std::uint64_t slots) const noexcept {
        table->continueHandles(self, losses, slots);
    }

    [[nodiscard]] std::uint64_t getLastSlot() const noexcept {
        return table->getLastSlot(self);
    }

    void destroyBuffer(HaylenHandle buffer) const noexcept {
        table->destroyBuffer(self, buffer);
    }

    void destroyImage(HaylenHandle image) const noexcept {
        table->destroyImage(self, image);
    }

    void destroySampler(HaylenHandle sampler) const noexcept {
        table->destroySampler(self, sampler);
    }

    void destroyProgram(HaylenHandle program) const noexcept {
        table->destroyProgram(self, program);
    }

    void destroyPipeline(HaylenHandle pipeline) const noexcept {
        table->destroyPipeline(self, pipeline);
    }

    void destroyBundle(HaylenHandle bundle) const noexcept {
        table->destroyBundle(self, bundle);
    }

    void destroyQuerySet(HaylenHandle queries) const noexcept {
        table->destroyQuerySet(self, queries);
    }

    void writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeBuffer(self, buffer, offset, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "writeBuffer");
    }

    void copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->copyBuffer(self, source, sourceOffset, destination, destinationOffset, size, failure.getError());
        failure.check(code, kName, "copyBuffer");
    }

    void copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->copyBlocks(self, source, offset, destination, mipLevel, layer, failure.getError());
        failure.check(code, kName, "copyBlocks");
    }

    void writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeImages(self, writes.data(), writes.size(), failure.getError());
        failure.check(code, kName, "writeImages");
    }

    void generateMipmaps(HaylenHandle image) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateMipmaps(self, image, failure.getError());
        failure.check(code, kName, "generateMipmaps");
    }

    void beginPass(const GraphicsDeviceClient::PassOptions& options) const {
        const HaylenGpuGraphicsDevicePassOptions optionsValue = GraphicsDeviceClient::PassOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginPass(self, &optionsValue, failure.getError());
        failure.check(code, kName, "beginPass");
    }

    [[nodiscard]] std::int32_t getPassTurns() const noexcept {
        return table->getPassTurns(self);
    }

    void applyViewport(haylen::math::Rect2D pixels) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyViewport(self, haylen::core::ContractValues::toC(pixels), failure.getError());
        failure.check(code, kName, "applyViewport");
    }

    void applyScissor(haylen::math::Rect2D pixels) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyScissor(self, haylen::core::ContractValues::toC(pixels), failure.getError());
        failure.check(code, kName, "applyScissor");
    }

    void applyPipeline(HaylenHandle pipeline) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyPipeline(self, pipeline, failure.getError());
        failure.check(code, kName, "applyPipeline");
    }

    void applyBindings(const GraphicsDeviceClient::Bindings& bindings) const {
        const HaylenGpuGraphicsDeviceBindings bindingsValue = GraphicsDeviceClient::Bindings::toC(bindings);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyBindings(self, &bindingsValue, failure.getError());
        failure.check(code, kName, "applyBindings");
    }

    void applyUniforms(std::int32_t slot, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyUniforms(self, slot, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "applyUniforms");
    }

    void applyStencilReference(std::uint32_t value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyStencilReference(self, value, failure.getError());
        failure.check(code, kName, "applyStencilReference");
    }

    void applyBlendColor(haylen::math::Color value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyBlendColor(self, haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "applyBlendColor");
    }

    void draw(std::int32_t first, std::int32_t count, std::int32_t instances) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, first, count, instances, failure.getError());
        failure.check(code, kName, "draw");
    }

    void drawIndirect(const GraphicsDeviceClient::IndirectDraws& draws) const {
        const HaylenGpuGraphicsDeviceIndirectDraws drawsValue = GraphicsDeviceClient::IndirectDraws::toC(draws);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawIndirect(self, &drawsValue, failure.getError());
        failure.check(code, kName, "drawIndirect");
    }

    void endPass() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endPass(self, failure.getError());
        failure.check(code, kName, "endPass");
    }

    void beginOcclusionQuery(std::int32_t index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginOcclusionQuery(self, index, failure.getError());
        failure.check(code, kName, "beginOcclusionQuery");
    }

    void endOcclusionQuery() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endOcclusionQuery(self, failure.getError());
        failure.check(code, kName, "endOcclusionQuery");
    }

    void beginBundle(const GraphicsDeviceClient::BundleOptions& options) const {
        const HaylenGpuGraphicsDeviceBundleOptions optionsValue = GraphicsDeviceClient::BundleOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginBundle(self, &optionsValue, failure.getError());
        failure.check(code, kName, "beginBundle");
    }

    [[nodiscard]] HaylenHandle endBundle() const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endBundle(self, &result, failure.getError());
        failure.check(code, kName, "endBundle");
        return result;
    }

    void runBundle(HaylenHandle bundle) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->runBundle(self, bundle, failure.getError());
        failure.check(code, kName, "runBundle");
    }

    void beginComputePass(std::string_view label) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginComputePass(self, haylen::core::ContractValues::toC(label), failure.getError());
        failure.check(code, kName, "beginComputePass");
    }

    void applyComputePipeline(HaylenHandle pipeline) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyComputePipeline(self, pipeline, failure.getError());
        failure.check(code, kName, "applyComputePipeline");
    }

    void applyComputeBindings(const GraphicsDeviceClient::Bindings& bindings) const {
        const HaylenGpuGraphicsDeviceBindings bindingsValue = GraphicsDeviceClient::Bindings::toC(bindings);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyComputeBindings(self, &bindingsValue, failure.getError());
        failure.check(code, kName, "applyComputeBindings");
    }

    void dispatch(std::int32_t x, std::int32_t y, std::int32_t z) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dispatch(self, x, y, z, failure.getError());
        failure.check(code, kName, "dispatch");
    }

    void dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dispatchIndirect(self, buffer, offset, failure.getError());
        failure.check(code, kName, "dispatchIndirect");
    }

    void endComputePass() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endComputePass(self, failure.getError());
        failure.check(code, kName, "endComputePass");
    }

    void pushDebugGroup(std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushDebugGroup(self, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "pushDebugGroup");
    }

    void popDebugGroup() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popDebugGroup(self, failure.getError());
        failure.check(code, kName, "popDebugGroup");
    }

    void commit() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->commit(self, failure.getError());
        failure.check(code, kName, "commit");
    }

    void presentWithWindow() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->presentWithWindow(self, failure.getError());
        failure.check(code, kName, "presentWithWindow");
    }

    void waitForDisplay() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->waitForDisplay(self, failure.getError());
        failure.check(code, kName, "waitForDisplay");
    }

    [[nodiscard]] bool canTakeFrame() const noexcept {
        return table->canTakeFrame(self);
    }

    [[nodiscard]] bool paceWindow(std::int32_t framesPerSecond, GraphicsPacerClient pacer) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paceWindow(self, framesPerSecond, pacer.getObject(), &result, failure.getError());
        failure.check(code, kName, "paceWindow");
        return result;
    }

    void trim() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->trim(self, failure.getError());
        failure.check(code, kName, "trim");
    }

    void resizeSurface(std::int32_t surface, const GraphicsDeviceClient::Size& size) const {
        const HaylenGpuGraphicsDeviceSize sizeValue = GraphicsDeviceClient::Size::toC(size);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resizeSurface(self, surface, &sizeValue, failure.getError());
        failure.check(code, kName, "resizeSurface");
    }

    void setVsync(bool value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVsync(self, value, failure.getError());
        failure.check(code, kName, "setVsync");
    }

    void detachSurface() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->detachSurface(self, failure.getError());
        failure.check(code, kName, "detachSurface");
    }

    void attachSurface(const GraphicsDeviceClient::Surface& surface) const {
        const HaylenGpuGraphicsDeviceSurface surfaceValue = GraphicsDeviceClient::Surface::toC(surface);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->attachSurface(self, &surfaceValue, failure.getError());
        failure.check(code, kName, "attachSurface");
    }

    [[nodiscard]] std::int32_t addSurface(const GraphicsDeviceClient::Surface& surface) const {
        const HaylenGpuGraphicsDeviceSurface surfaceValue = GraphicsDeviceClient::Surface::toC(surface);
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addSurface(self, &surfaceValue, &result, failure.getError());
        failure.check(code, kName, "addSurface");
        return result;
    }

    void removeSurface(std::int32_t surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeSurface(self, surface, failure.getError());
        failure.check(code, kName, "removeSurface");
    }

    [[nodiscard]] GraphicsReadbackClient readImage(HaylenHandle image, std::int32_t width, std::int32_t height, PixelLayout layout) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readImage(self, image, width, height, static_cast<std::uint32_t>(layout), &result, failure.getError());
        failure.check(code, kName, "readImage");
        failure.requireWhole<GraphicsReadbackClient>(result, kName, "readImage");
        return GraphicsReadbackClient(result);
    }

    [[nodiscard]] GraphicsReadbackClient readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readBuffer(self, buffer, offset, size, &result, failure.getError());
        failure.check(code, kName, "readBuffer");
        failure.requireWhole<GraphicsReadbackClient>(result, kName, "readBuffer");
        return GraphicsReadbackClient(result);
    }

    [[nodiscard]] GraphicsDeviceClient::CaptureSupport getCaptureSupport() const {
        HaylenGpuGraphicsDeviceCaptureSupport result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCaptureSupport(self, &result, failure.getError());
        failure.check(code, kName, "getCaptureSupport");
        return GraphicsDeviceClient::CaptureSupport::fromC(result);
    }

    [[nodiscard]] GraphicsDeviceClient::DynamicRange getDynamicRange() const {
        HaylenGpuGraphicsDeviceDynamicRange result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDynamicRange(self, &result, failure.getError());
        failure.check(code, kName, "getDynamicRange");
        return GraphicsDeviceClient::DynamicRange::fromC(result);
    }

    [[nodiscard]] GraphicsDeviceClient::Gamut getGamut() const {
        HaylenGpuGraphicsDeviceGamut result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGamut(self, &result, failure.getError());
        failure.check(code, kName, "getGamut");
        return GraphicsDeviceClient::Gamut::fromC(result);
    }

    void beginCapture(std::string_view path) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginCapture(self, haylen::core::ContractValues::toC(path), failure.getError());
        failure.check(code, kName, "beginCapture");
    }

    [[nodiscard]] std::string_view endCapture() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endCapture(self, &result, failure.getError());
        failure.check(code, kName, "endCapture");
        return haylen::core::ContractValues::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsDeviceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::GraphicsDeviceClient::Occlusion> : EnumTable<haylen::gpu::GraphicsDeviceClient::Occlusion> {
    static constexpr std::array<Entry, 3> kNames{{{"pending", Value::Pending}, {"hidden", Value::Hidden}, {"visible", Value::Visible}}};
};

} // namespace haylen::core
