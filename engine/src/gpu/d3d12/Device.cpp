#include "gpu/d3d12/Device.hpp"

#include <d3d12sdklayers.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

#include "core/WideText.hpp"
#include "gpu/FrameConversion.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/SparseTiles.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/d3d12/Staging.hpp"
#include "gpu/d3d12/StateDescriptions.hpp"
#include "gpu/d3d12/ViewInstancing.hpp"
#include "gpu/direct3d/Adapter.hpp"
#include "gpu/direct3d/CallFailure.hpp"
#include "gpu/direct3d/ExtendedRange.hpp"
#include "gpu/direct3d/Formats.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "gpu/direct3d/MipLevels.hpp"
#include "gpu/direct3d/ShaderCompiler.hpp"
#include "gpu/direct3d/ShaderRegisters.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu::d3d12 {

using direct3d::CallFailure;
using direct3d::Formats;
using direct3d::HResult;
using Microsoft::WRL::ComPtr;

std::unique_ptr<gpu::Device> Device::create(const std::optional<Surface>& target, const DeviceOptions& options) {
    ComPtr<IDXGIFactory6> dxgiFactory = direct3d::Adapter::createFactory(options.validation);
    DeviceRequestList requests(options.requests);
    std::string reasons;
    for (ComPtr<IDXGIAdapter1>& card : direct3d::Adapter::choose(*dxgiFactory.Get(), options, requests)) {
        const std::string name = direct3d::Adapter::getName(*card.Get());
        try {
            return std::make_unique<Device>(dxgiFactory, std::move(card), target, options, requests);
        } catch (const std::runtime_error& error) {
            reasons += std::format(" On \"{}\": {}", name, error.what());
        }
    }

    throw std::runtime_error(std::format("Direct3D 12 runs on no GPU of this machine.{}", reasons.empty() ? " Windows lists no GPU." : reasons));
}

// The debug layer and the breadcrumbs of removed devices apply to the devices made after them in the process. Only the Graphics Tools of Windows bring the debug layer, so a machine without them runs the device unvalidated and says so.
void Device::enableDebugLayers(bool validation) {
    if (!validation) {
        return;
    }

    ComPtr<ID3D12Debug> debug;
    const HRESULT result = D3D12GetDebugInterface(IID_PPV_ARGS(debug.GetAddressOf()));
    if (SUCCEEDED(result)) {
        debug->EnableDebugLayer();
    } else {
        core::Log::warning("Direct3D 12 runs without its debug layer, because {}. Add the optional feature \"Graphics Tools\" of Windows to validate it.", HResult::describe(result));
    }

    ComPtr<ID3D12DeviceRemovedExtendedDataSettings> settings;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(settings.GetAddressOf())))) {
        settings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
        settings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    }
}

Device::Device(ComPtr<IDXGIFactory6> dxgiFactory, ComPtr<IDXGIAdapter1> card, const std::optional<Surface>& target, const DeviceOptions& options, DeviceRequestList& requests) : factory(std::move(dxgiFactory)), adapter(std::move(card)), dred(options.validation), extendedRangeAsked(options.extendedRange), displayP3Asked(options.displayP3) {
    createDevice(options.validation, requests);
    extendedRange = extendedRangeAsked && direct3d::Swapchain::canShowExtendedRange(*factory.Get(), *queue.Get());
    captureFrames();
    readCapabilities();
    readShaderModel();
    compiler = std::make_unique<direct3d::ShaderCompiler>(options.validation, options.pipelineCache, Api::Direct3D12);
    library = std::make_unique<PipelineLibrary>(*device.Get(), *adapter.Get(), options.pipelineCache);

    textureViews = std::make_unique<DescriptorHeap>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1024);
    samplerViews = std::make_unique<DescriptorHeap>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 256);
    targetViews = std::make_unique<DescriptorHeap>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 256);
    depthViews = std::make_unique<DescriptorHeap>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 64);
    textureTables = std::make_unique<DescriptorRing>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kTextureHeapSize, D3D12_MAX_SHADER_VISIBLE_DESCRIPTOR_HEAP_SIZE_TIER_1, "haylen-texture-tables");
    samplerTables = std::make_unique<DescriptorRing>(*device.Get(), D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, D3D12_MAX_SHADER_VISIBLE_SAMPLER_HEAP_SIZE, D3D12_MAX_SHADER_VISIBLE_SAMPLER_HEAP_SIZE, "haylen-sampler-tables");
    uploadMemory = std::make_unique<UploadMemory>(*device.Get());
    uploads = std::make_unique<UploadMemory::Arena>(*uploadMemory, kUploadChunkSize, kFramesInFlight);
    bufferArena = std::make_unique<BufferArena>(*device.Get());
    rootSignatures = std::make_unique<RootSignatures>(*device.Get());
    D3D12_INDIRECT_ARGUMENT_DESC dispatchArgument{};
    dispatchArgument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;
    const D3D12_COMMAND_SIGNATURE_DESC dispatchCommand{.ByteStride = sizeof(D3D12_DISPATCH_ARGUMENTS), .NumArgumentDescs = 1, .pArgumentDescs = &dispatchArgument, .NodeMask = 0};
    HResult::check(device->CreateCommandSignature(&dispatchCommand, nullptr, IID_PPV_ARGS(dispatchSignature.GetAddressOf())), "create the command signature of indirect dispatches");
    mipmaps = std::make_unique<MipmapGenerator>(*device.Get(), *compiler);
    if (extendedRange) {
        swapchainColor = direct3d::ExtendedRange::kColor;
        extendedPass = std::make_unique<ExtendedRangePass>(*device.Get(), *compiler);
    }

    timer = std::make_unique<GpuTimer>(*device.Get(), *queue.Get(), kFramesInFlight);
    chains.push_back(std::make_unique<SurfaceChain>(SurfaceChain{.surface = target}));
    allocateChainViews(*chains.front());
    pipelineSampleCount = target ? chooseSamples(target->sampleCount) : 1;

    // A window that has a drawable takes its swapchain now, so a window that Direct3D 12 cannot draw into fails the device while the platform can still try another API.
    SurfaceChain& window = *chains.front();
    if (target && target->size.width > 0 && target->size.height > 0) {
        window.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *queue.Get(), *target, extendedRange);
        makeSwapchainTargets(window);
    }
}

Device::~Device() {
    compiles.close();
    if (queue != nullptr && idleFence != nullptr && fenceEvent.IsValid()) {
        waitIdle();
    }

    chains.clear();
}

void Device::createDevice(bool validation, DeviceRequestList& requests) {
    const D3D_FEATURE_LEVEL oldest = direct3d::Adapter::getOldestLevel(requests, D3D_FEATURE_LEVEL_11_0);
    enableDebugLayers(validation);
    HResult::check(D3D12CreateDevice(adapter.Get(), oldest, IID_PPV_ARGS(device.GetAddressOf())), "start Direct3D 12 at the feature level that it needs");
    adapterName = direct3d::Adapter::getName(*adapter.Get());
    adapterLuid = direct3d::Adapter::getLuid(*adapter.Get());

    static constexpr std::array<D3D_FEATURE_LEVEL, 5> kLevels{D3D_FEATURE_LEVEL_12_2, D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0, D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    D3D12_FEATURE_DATA_FEATURE_LEVELS levels{.NumFeatureLevels = static_cast<UINT>(kLevels.size()), .pFeatureLevelsRequested = kLevels.data(), .MaxSupportedFeatureLevel = oldest};
    HResult::check(device->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &levels, sizeof(levels)), "read the feature levels of the GPU");
    direct3d::Adapter::checkLevel(requests, levels.MaxSupportedFeatureLevel, "Direct3D 12");

    D3D12_FEATURE_DATA_ROOT_SIGNATURE signature{.HighestVersion = D3D_ROOT_SIGNATURE_VERSION_1_1};
    if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_ROOT_SIGNATURE, &signature, sizeof(signature))) || signature.HighestVersion < D3D_ROOT_SIGNATURE_VERSION_1_1) {
        throw std::runtime_error("The runtime of Direct3D 12 lacks the root signatures of version 1.1.");
    }

    const D3D12_COMMAND_QUEUE_DESC queueDesc{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT, .Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL, .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE, .NodeMask = 0};
    HResult::check(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(queue.GetAddressOf())), "create the command queue");
    queue->SetName(L"haylen-queue");
    HResult::check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf())), "create the fence of the frames");
    HResult::check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(idleFence.GetAddressOf())), "create the fence that waits for the GPU to finish");
    fenceEvent.Attach(CreateEventW(nullptr, FALSE, FALSE, nullptr));

    if (!fenceEvent.IsValid()) {
        throw std::runtime_error("The graphics device could not create the event that waits for the GPU.");
    }

    for (Frame& frame : frames) {
        HResult::check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(frame.commands.GetAddressOf())), "create the command memory of a frame");
        HResult::check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(frame.transfers.GetAddressOf())), "create the transfer memory of a frame");
    }

    // Both lists start closed, since each frame resets them when it first records into them.
    ComPtr<ID3D12GraphicsCommandList> list;
    HResult::check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[0].commands.Get(), nullptr, IID_PPV_ARGS(list.GetAddressOf())), "create the command list of the frames");
    HResult::check(list.As(&commands), "reach the render passes of Direct3D 12, which need Windows 10 version 1809 or later");
    commands->Close();
    commands->SetName(L"haylen-commands");
    static_cast<void>(commands.As(&shadingCommands));
    list.Reset();
    HResult::check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[0].transfers.Get(), nullptr, IID_PPV_ARGS(list.GetAddressOf())), "create the transfer list of the frames");
    HResult::check(list.As(&transfers), "reach the transfer list of Direct3D 12");
    transfers->Close();
    transfers->SetName(L"haylen-transfers");

    if (validation && SUCCEEDED(device.As(&infoQueue))) {
        messages = std::make_unique<direct3d::DebugMessages>();
    }
}

void Device::readCapabilities() {
    capabilities.maxImageSize = D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    capabilities.maxArrayLayers = D3D12_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION;
    capabilities.maxVolumeSize = D3D12_REQ_TEXTURE3D_U_V_OR_W_DIMENSION;
    capabilities.maxCubeSize = D3D12_REQ_TEXTURECUBE_DIMENSION;
    capabilities.independentBlend = true;
    capabilities.gpuTiming = true;
    capabilities.passTiming = true;
    capabilities.occlusionQueries = true;
    capabilities.maxAnisotropy = 16;
    capabilities.maxLodBias = 15.99F;
    capabilities.borderColors = true;

    // No resource grows past the C term of the limit of its size, whatever memory the GPU has.
    capabilities.maxBufferSize = std::size_t{D3D12_REQ_RESOURCE_SIZE_IN_MEGABYTES_EXPRESSION_C_TERM} * 1024 * 1024;

    // Feature level 10_1 brings cube arrays and the loads of the samples of multisampled images, and a view of a range of the mip levels and layers of an image is a shader resource view.
    capabilities.cubeArrays = true;
    capabilities.depthLayers = true;
    capabilities.imageViews = true;
    capabilities.multisampledTextures = true;

    // Feature level 11_0 brings raw buffers, which each stage reads through root shader resource views, as many as the device has storage slots, within the size of a resource that every GPU of that level takes, and the arguments of indirect draws, which one command runs many records of with a count that a buffer holds, and a constant buffer view reads at most 4096 constants of 16 bytes.
    capabilities.maxVertexStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxFragmentStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxStorageBufferSize = std::size_t{D3D12_REQ_RESOURCE_SIZE_IN_MEGABYTES_EXPRESSION_A_TERM} * 1024 * 1024;
    capabilities.indirectBuffers = true;
    capabilities.multiDrawIndirect = true;
    capabilities.indirectDrawCount = true;
    capabilities.indirectFirstInstance = true;
    capabilities.externalImages = true;
    capabilities.maxUniformBlockSize = static_cast<std::size_t>(D3D12_REQ_CONSTANT_BUFFER_ELEMENT_COUNT) * 16;

    // The device opens the shared textures of Direct3D 11 that other devices and processes make, such as those of a video decoder, with their shared fences.
    capabilities.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameKind::SharedHandle));
    capabilities.frameFormats = static_cast<std::uint8_t>((1U << static_cast<unsigned>(FrameFormat::Rgba8)) | (1U << static_cast<unsigned>(FrameFormat::Bgra8)));
    if (samplesPlanes(DXGI_FORMAT_NV12)) {
        capabilities.frameFormats |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::Nv12));
    }
    if (samplesPlanes(DXGI_FORMAT_P010)) {
        capabilities.frameFormats |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::P010));
    }

    // Feature level 11_0 brings compute shaders, which write raw buffers through root unordered access views and typed images through tables of them and load the typed images of one 32-bit float channel, in workgroups and dispatches as large as Direct3D 12 allows.
    capabilities.compute = true;
    capabilities.maxComputeStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxStorageImages = static_cast<int>(kMaxStorageImages);
    capabilities.readableStorageImages = true;
    capabilities.maxWorkgroupSize = {D3D12_CS_THREAD_GROUP_MAX_X, D3D12_CS_THREAD_GROUP_MAX_Y, D3D12_CS_THREAD_GROUP_MAX_Z};
    capabilities.maxWorkgroupInvocations = D3D12_CS_THREAD_GROUP_MAX_THREADS_PER_GROUP;
    capabilities.maxWorkgroupCount = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;

    // The reads of a tile without memory answer the same on every GPU from the second tier of tiled resources on, which also packs the small mip levels in every format.
    D3D12_FEATURE_DATA_D3D12_OPTIONS tiled{};
    capabilities.sparseImages = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &tiled, sizeof(tiled))) && tiled.TiledResourcesTier >= D3D12_TILED_RESOURCES_TIER_2;

    // A pass resolves its depth through `ResolveSubresourceRegion`, which the first tier of programmable sample positions brings and which takes the smallest or the largest of the samples of every depth format, since Direct3D 12 has no resolve of the first sample.
    D3D12_FEATURE_DATA_D3D12_OPTIONS2 options{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS2, &options, sizeof(options))) && options.ProgrammableSamplePositionsTier >= D3D12_PROGRAMMABLE_SAMPLE_POSITIONS_TIER_1) {
        const unsigned smallest = 1U << static_cast<unsigned>(DepthResolve::Min);
        const unsigned largest = 1U << static_cast<unsigned>(DepthResolve::Max);
        capabilities.depthResolves = static_cast<std::uint8_t>(smallest | largest);
    }

    // A pass reads its shading rates from an image on the second tier of variable rate shading, whose GPU tells the side of its tiles.
    D3D12_FEATURE_DATA_D3D12_OPTIONS6 shading{};
    const bool shadingKnown = shadingCommands != nullptr && SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6, &shading, sizeof(shading)));
    if (shadingKnown && shading.VariableShadingRateTier >= D3D12_VARIABLE_SHADING_RATE_TIER_2) {
        capabilities.shadingRateTile = static_cast<int>(shading.ShadingRateImageTileSize);
    }

    // Images sample through the view of their format, depth images draw through the view of their depth, the draws of `MipmapGenerator` generate the mip levels of a color format that the GPU draws into and filters, and a format takes a sample count where the GPU draws into it with that many samples and, for a color, resolves it.
    for (std::size_t index = 0; index < capabilities.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        const bool depth = ImageInfo::isDepth(format);
        // Direct3D has no ETC2, EAC or ASTC format, so those formats stay unsupported.
        if (Formats::getViewFormat(format) == DXGI_FORMAT_UNKNOWN) {
            continue;
        }

        D3D12_FEATURE_DATA_FORMAT_SUPPORT view{.Format = Formats::getViewFormat(format), .Support1 = D3D12_FORMAT_SUPPORT1_NONE, .Support2 = D3D12_FORMAT_SUPPORT2_NONE};
        D3D12_FEATURE_DATA_FORMAT_SUPPORT target{.Format = depth ? Formats::getDepthFormat(format) : Formats::getViewFormat(format), .Support1 = D3D12_FORMAT_SUPPORT1_NONE, .Support2 = D3D12_FORMAT_SUPPORT2_NONE};
        static_cast<void>(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &view, sizeof(view)));
        static_cast<void>(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &target, sizeof(target)));
        capabilities.formats[index].sample = (view.Support1 & (D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE | D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE_COMPARISON)) != 0;
        capabilities.formats[index].render = (target.Support1 & (depth ? D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL : D3D12_FORMAT_SUPPORT1_RENDER_TARGET)) != 0;
        capabilities.formats[index].blend = !depth && capabilities.formats[index].render && (target.Support1 & D3D12_FORMAT_SUPPORT1_BLENDABLE) != 0;
        capabilities.formats[index].filter = !depth && (view.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) != 0;
        capabilities.formats[index].compareFilter = depth && (view.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE_COMPARISON) != 0;
        capabilities.formats[index].storage = !depth && (view.Support1 & D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW) != 0;
        capabilities.formats[index].mipmaps = capabilities.formats[index].filter && capabilities.formats[index].render && (view.Support1 & D3D12_FORMAT_SUPPORT1_MIP) != 0;
        capabilities.formats[index].blockCopies = ImageInfo::isCompressed(format) && capabilities.formats[index].sample;
        capabilities.formats[index].sparse = capabilities.sparseImages && !depth && capabilities.formats[index].sample && (view.Support2 & D3D12_FORMAT_SUPPORT2_TILED) != 0;
        capabilities.formats[index].sampleCounts = capabilities.formats[index].render ? std::uint8_t{1} : std::uint8_t{0};

        const D3D12_FORMAT_SUPPORT1 multisampled = depth ? D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RENDERTARGET : D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RENDERTARGET | D3D12_FORMAT_SUPPORT1_MULTISAMPLE_RESOLVE;
        if (!capabilities.formats[index].render || (target.Support1 & multisampled) != multisampled) {
            continue;
        }

        for (const UINT count : {2U, 4U, 8U}) {
            D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS levels{.Format = target.Format, .SampleCount = count, .Flags = D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE, .NumQualityLevels = 0};
            if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &levels, sizeof(levels))) && levels.NumQualityLevels > 0) {
                capabilities.formats[index].sampleCounts |= static_cast<std::uint8_t>(count);
            }
        }

        if (!depth && (view.Support1 & D3D12_FORMAT_SUPPORT1_MULTISAMPLE_LOAD) != 0) {
            capabilities.formats[index].sampledCounts = static_cast<std::uint8_t>(capabilities.formats[index].sampleCounts & ~1U);
        }
    }
}

// A runtime that does not know shader model 6.1 refuses the question, and one that does answers with the newest model up to it that the driver runs. Only the stages of that model read the index of their view, so a driver without it draws no pass of two views.
void Device::readShaderModel() {
    D3D12_FEATURE_DATA_SHADER_MODEL model{.HighestShaderModel = D3D_SHADER_MODEL_6_1};
    if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &model, sizeof(model))) || model.HighestShaderModel < D3D_SHADER_MODEL_6_1) {
        return;
    }

    language = Language::Dxil;
    capabilities.multiview = ViewInstancing::isSupported(*device.Get());
}

gpu::Language Device::getLanguage() const noexcept {
    return language;
}

gpu::Api Device::getApi() const noexcept {
    return Api::Direct3D12;
}

const gpu::Device::Capabilities& Device::getCapabilities() const noexcept {
    return capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    return {.api = Api::Direct3D12, .device = reinterpret_cast<std::uintptr_t>(device.Get()), .queue = reinterpret_cast<std::uintptr_t>(queue.Get()), .adapter = adapterLuid};
}

std::string Device::getAdapterName() const {
    return adapterName;
}

// A view stands for the resource of the image it views, which rests in the state of that image.
Device::NativeImage Device::getNativeImage(Image image) const {
    const ImageRecord& viewing = images.get(image.id);
    const ImageRecord& record = viewing.description.isView() ? images.get(viewing.description.viewed.id) : viewing;
    return {.handle = reinterpret_cast<std::uintptr_t>(record.resource.Get()), .format = static_cast<std::uint32_t>(Formats::getResourceFormat(record.description.format)), .state = static_cast<std::uint32_t>(record.home)};
}

// A buffer that the device writes between passes holds the state that the list of the frame gave it, and every other buffer shares a resource that promotes from the common state on its own for what reads it.
Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    const BufferRecord& record = buffers.get(buffer.id);
    const D3D12_RESOURCE_STATES state = isWrittenBetweenPasses(record.description) ? getListState(record) : D3D12_RESOURCE_STATE_COMMON;
    return {.handle = reinterpret_cast<std::uintptr_t>(record.resource.Get()), .offset = record.range.offset, .state = static_cast<std::uint32_t>(state)};
}

// Between passes the scope records into the list of the passes after a barrier over every unordered access, with each image of its uses moved out of the state it rests in and each buffer that the device writes between passes out of its state in the list. Inside a pass it records into the render pass, whose targets stay bound. With validation, the debug layer checks that every resource is in the state that the scope says it leaves it in.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) try {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    openFrame();
    const auto list = reinterpret_cast<std::uintptr_t>(commands.Get());
    if (rules.isPassOpen()) {
        if (skipping) {
            return {};
        }

        NativeScope inside = pass.native;
        inside.commands = list;
        return inside;
    }

    moveNativeUses(uses, false);
    return {.commands = list};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {};
}

void Device::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    const bool insidePass = rules.isPassOpen();
    rules.endNativeScope(left);
    if (insidePass && skipping) {
        return;
    }

    if (!insidePass) {
        checkNativeStates(left);
        moveNativeUses(left, true);
    }

    restoreListState();
    if (insidePass) {
        setViewportAndScissor(pass.width, pass.height);
    }
}

// The uses name each resource once, and a view moves the whole resource of the image it views. The list keeps the state that each buffer held before the scope, which no call of the device changes while the scope is open, and the buffer returns to it.
void Device::moveNativeUses(std::span<const NativeUse> uses, bool leaving) {
    nativeBarriers.clear();
    D3D12_RESOURCE_BARRIER everyWrite{};
    everyWrite.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    nativeBarriers.push_back(everyWrite);

    for (const NativeUse& use : uses) {
        const auto asked = static_cast<D3D12_RESOURCE_STATES>(use.state);
        if (use.image.isValid()) {
            const ImageRules::Description& description = images.get(use.image.id).description;
            const ImageRecord& record = images.get(description.isView() ? description.viewed.id : use.image.id);
            if (asked != record.home) {
                nativeBarriers.push_back(leaving ? makeTransition(record.resource.Get(), asked, record.home) : makeTransition(record.resource.Get(), record.home, asked));
            }
            continue;
        }

        BufferRecord& record = buffers.get(use.buffer.id);
        if (!isWrittenBetweenPasses(record.description)) {
            continue;
        }

        const D3D12_RESOURCE_STATES held = getListState(record);
        setListState(record, held);
        if (asked != held) {
            nativeBarriers.push_back(leaving ? makeTransition(record.resource.Get(), asked, held) : makeTransition(record.resource.Get(), held, asked));
        }
    }

    commands->ResourceBarrier(static_cast<UINT>(nativeBarriers.size()), nativeBarriers.data());
}

// The debug layer knows the state that each resource is in at this point of the list only while validation is on, and a native scope that leaves an image or a buffer that the device moves in another state than it says breaks the contract, while the other buffers promote and decay on their own.
void Device::checkNativeStates(std::span<const NativeUse> uses) {
    if (infoQueue == nullptr) {
        return;
    }

    ComPtr<ID3D12DebugCommandList> debugList;
    if (FAILED(commands.As(&debugList))) {
        return;
    }

    for (const NativeUse& use : uses) {
        ID3D12Resource* resource = nullptr;
        if (use.image.isValid()) {
            const ImageRules::Description& description = images.get(use.image.id).description;
            resource = images.get(description.isView() ? description.viewed.id : use.image.id).resource.Get();
        } else if (const BufferRecord& record = buffers.get(use.buffer.id); isWrittenBetweenPasses(record.description)) {
            resource = record.resource.Get();
        } else {
            continue;
        }

        FrameRules::requireDeclaredState(debugList->AssertResourceState(resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, use.state) != FALSE);
    }
}

// Native code may set anything the list holds, so the list takes the heaps, the blend factor and the stencil reference of the device again, and the next draws and dispatches bind their state again.
void Device::restoreListState() {
    bound = {};
    setHeaps();
    blendColor = {};
    stencilReference = 0;
    commands->OMSetBlendFactor(blendColor.data());
    commands->OMSetStencilRef(stencilReference);
    if (pass.shadingRates != nullptr) {
        shadingCommands->RSSetShadingRateImage(pass.shadingRates);
        setCoarseShading(false);
    }
}

// The rate of each tile of the image takes the place of the rate of a draw that takes the image, and the other draws shade every pixel.
void Device::setCoarseShading(bool coarse) {
    const std::array<D3D12_SHADING_RATE_COMBINER, D3D12_RS_SET_SHADING_RATE_COMBINER_COUNT> combiners{D3D12_SHADING_RATE_COMBINER_PASSTHROUGH, coarse ? D3D12_SHADING_RATE_COMBINER_OVERRIDE : D3D12_SHADING_RATE_COMBINER_PASSTHROUGH};
    shadingCommands->RSSetShadingRate(D3D12_SHADING_RATE_1X1, combiners.data());
    pass.coarseShading = coarse;
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    return timer->getTime();
}

void Device::setPassTiming(bool enabled) {
    timer->setPassTiming(enabled);
}

std::span<const gpu::Device::PassTime> Device::getPassTimes() const noexcept {
    return timer->getPassTimes();
}

void Device::readPools(std::vector<Pool>& pools) const {
    const auto pool = [](std::string_view name, int used, int size) { return Pool{.name = name, .used = used, .size = size}; };
    pools.assign({pool("images", images.size(), images.capacity()), pool("buffers", buffers.size(), buffers.capacity()), pool("samplers", samplers.size(), samplers.capacity()), pool("programs", programs.size(), programs.capacity()), pool("pipelines", pipelines.size(), pipelines.capacity()), pool("renderTargetViews", targetViews->getUsed(), targetViews->getSize()), pool("querySets", querySets.size(), querySets.capacity()), pool("depthStencilViews", depthViews->getUsed(), depthViews->getSize())});
}

bool Device::isLost() const noexcept {
    return lost;
}

void Device::loseDevice(HRESULT reason) {
    if (lost) {
        return;
    }

    lost = true;
    const HRESULT removed = device->GetDeviceRemovedReason();
    core::Log::error("Direct3D 12 lost its device, because {}.", HResult::describe(FAILED(removed) ? removed : reason));
    describeRemoval();
}

// The breadcrumbs name the last operation that each command list finished on the GPU before it was removed, and the page fault names the address it read where no memory was.
void Device::describeRemoval() {
    ComPtr<ID3D12DeviceRemovedExtendedData> data;
    if (!dred || FAILED(device.As(&data))) {
        return;
    }

    D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT breadcrumbs{};
    if (SUCCEEDED(data->GetAutoBreadcrumbsOutput(&breadcrumbs))) {
        for (const D3D12_AUTO_BREADCRUMB_NODE* node = breadcrumbs.pHeadAutoBreadcrumbNode; node != nullptr; node = node->pNext) {
            const UINT finished = node->pLastBreadcrumbValue != nullptr ? *node->pLastBreadcrumbValue : 0;
            if (finished < node->BreadcrumbCount) {
                const std::string list = node->pCommandListDebugNameW != nullptr ? core::WideText::toUtf8(node->pCommandListDebugNameW) : std::string("unnamed");
                core::Log::error("The command list \"{}\" of Direct3D 12 finished {} of its {} operations, and stopped at the operation {}.", list, finished, node->BreadcrumbCount, static_cast<int>(node->pCommandHistory[finished]));
            }
        }
    }

    D3D12_DRED_PAGE_FAULT_OUTPUT fault{};
    if (SUCCEEDED(data->GetPageFaultAllocationOutput(&fault)) && fault.PageFaultVA != 0) {
        core::Log::error("The GPU read the address 0x{:X}, where Direct3D 12 held no memory.", fault.PageFaultVA);
    }
}

// A call that failed because the GPU went away ends as every call of a lost device does, whatever the result that Direct3D gave it, and any other failure goes on to the caller.
void Device::takeFailure(const CallFailure& failure) {
    const bool removed = HResult::isDeviceLoss(failure.getResult()) || FAILED(device->GetDeviceRemovedReason());
    if (!lost && !removed) {
        throw;
    }

    loseDevice(failure.getResult());
}

void Device::setName(ID3D12Object& object, std::string_view label) {
    if (!label.empty()) {
        object.SetName(core::WideText::toWide(label).c_str());
    }
}

D3D12_RESOURCE_BARRIER Device::makeTransition(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after, UINT subresource) noexcept {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {.pResource = resource, .Subresource = subresource, .StateBefore = before, .StateAfter = after};
    return barrier;
}

// A removed device passes every fence value at once, so no wait outlives it.
void Device::waitFor(std::uint64_t value) {
    if (fence->GetCompletedValue() >= value) {
        return;
    }

    if (SUCCEEDED(fence->SetEventOnCompletion(value, fenceEvent.Get()))) {
        WaitForSingleObject(fenceEvent.Get(), INFINITE);
    }
}

// The fence of the frames advances only with commits, which readbacks and released objects count on, so waiting for the queue to drain signals a fence of its own.
void Device::waitIdle() {
    ++idleValue;
    if (SUCCEEDED(queue->Signal(idleFence.Get(), idleValue)) && idleFence->GetCompletedValue() < idleValue && SUCCEEDED(idleFence->SetEventOnCompletion(idleValue, fenceEvent.Get()))) {
        WaitForSingleObject(fenceEvent.Get(), INFINITE);
    }

    release(fence->GetCompletedValue());
}

// An object that the device replaces while it lives, such as the state of a pipeline made again, takes a room of its own.
void Device::retire(ComPtr<IUnknown> object) {
    garbage.hold().keep();
    garbage.retire({.object = std::move(object)}, fenceValue + 1);
}

void Device::releaseGarbage(Garbage& entry) {
    if (entry.heap != nullptr) {
        entry.heap->free(entry.handle);
    }

    for (const D3D12_CPU_DESCRIPTOR_HANDLE view : entry.levelViews) {
        entry.heap->free(view);
    }

    for (const Attachment& attachment : entry.attachments) {
        entry.attachmentHeap->free(attachment.handle);
    }

    bufferArena->free(entry.range);
    entry.object.Reset();
    entry.frameFence.Reset();
    entry.frame.end();
}

void Device::release(std::uint64_t completedValue) {
    // clang-format off
    garbage.release(completedValue, [this](Garbage& entry) {
        releaseGarbage(entry);
    });
    // clang-format on

    textureTables->release(completedValue);
    samplerTables->release(completedValue);
}

// Between frames, once the GPU finished every frame, the objects released since then wait for a fence value that no GPU work reads yet, so they go at once, and the upload chunks that the frames in flight still fill go once those frames finished.
void Device::trim() {
    rules.requireNoPass();

    const std::uint64_t completed = fence->GetCompletedValue();
    const bool idle = !frameOpen && completed >= fenceValue;
    release(idle ? fenceValue + 1 : completed);
    for (std::size_t slot = 0; slot < kFramesInFlight; ++slot) {
        const bool filling = (frameOpen && slot == frameIndex) || frames[slot].fence > completed;
        if (filling) {
            trims[slot] = true;
            continue;
        }

        uploads->trim(slot);
    }

    bufferArena->trim();
}

std::size_t Device::getSpareBytes() const noexcept {
    return static_cast<std::size_t>(uploads->getSpareBytes() + bufferArena->getSpareBytes());
}

void Device::setHeaps() {
    const std::array<ID3D12DescriptorHeap*, 2> heaps{textureTables->get(), samplerTables->get()};
    commands->SetDescriptorHeaps(static_cast<UINT>(heaps.size()), heaps.data());
    bound.tablesSet = {};
    bound.tableCounts = {};
}

// The frame waits for the GPU to finish the frame that used the same slot, then reuses its command memory, and the list starts from a state that it sets in full.
void Device::openFrame() {
    if (frameOpen) {
        return;
    }

    Frame& frame = frames[frameIndex];
    waitFor(frame.fence);
    release(fence->GetCompletedValue());
    if (std::exchange(trims[frameIndex], false)) {
        uploads->trim(frameIndex);
    }

    uploads->begin(frameIndex);
    timer->collect(frameIndex);
    collectQueries();

    HResult::check(frame.commands->Reset(), "reuse the command memory of a frame");
    HResult::check(frame.transfers->Reset(), "reuse the transfer memory of a frame");
    HResult::check(commands->Reset(frame.commands.Get(), nullptr), "start the commands of a frame");
    frameOpen = true;
    transfersOpen = false;
    bound = {};
    setHeaps();
    commands->OMSetBlendFactor(blendColor.data());
    commands->OMSetStencilRef(stencilReference);
    timer->begin(*commands.Get(), frameIndex);
}

// The transfers open the frame, which takes back the upload memory of the frames the GPU finished, so every copy takes the list before it stages its data.
ID3D12GraphicsCommandList4& Device::getTransferList() {
    openFrame();

    if (!transfersOpen) {
        HResult::check(transfers->Reset(frames[frameIndex].transfers.Get(), nullptr), "start the transfers of a frame");
        transfersOpen = true;
        timer->beginTransfers(*transfers.Get(), frameIndex);
    }

    return *transfers.Get();
}

ComPtr<ID3D12Resource> Device::makeBufferResource(D3D12_HEAP_TYPE heap, UINT64 size, D3D12_RESOURCE_STATES state, D3D12_RESOURCE_FLAGS flags, std::string_view label) {
    const D3D12_HEAP_PROPERTIES properties = StateDescriptions::makeHeap(heap);
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    desc.Flags = flags;

    ComPtr<ID3D12Resource> resource;
    HResult::check(device->CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr, IID_PPV_ARGS(resource.GetAddressOf())), std::format("create a buffer of {} bytes", size));
    setName(*resource.Get(), label);
    return resource;
}

// The frame opens before the bytes go into upload memory, since opening it takes back the upload memory of the frames the GPU finished.
UploadMemory::Arena::Allocation Device::stageBytes(std::span<const std::byte> data) {
    openFrame();
    const UploadMemory::Arena::Allocation staged = uploads->allocate(data.size(), 16);
    std::memcpy(staged.data, data.data(), data.size());
    return staged;
}

bool Device::isWrittenBetweenPasses(const BufferRules::Description& description) noexcept {
    return description.update == BufferUpdate::Dynamic || description.usage.copyDestination;
}

// The states that the device reads a buffer in for its usages, which a buffer written between passes takes after each write, so the draws and copies after it read it as it is.
D3D12_RESOURCE_STATES Device::getReadState(const BufferUsage& usage) noexcept {
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    if (usage.vertex || usage.uniform) {
        state |= D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
    }

    if (usage.index) {
        state |= D3D12_RESOURCE_STATE_INDEX_BUFFER;
    }

    if (usage.copySource) {
        state |= D3D12_RESOURCE_STATE_COPY_SOURCE;
    }

    if (usage.storage) {
        state |= kShaderResource;
    }

    if (usage.indirect) {
        state |= D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
    }

    return state;
}

// Every list starts with the buffers in the common state, to which they return as the list before it ends.
D3D12_RESOURCE_STATES Device::getListState(const BufferRecord& record) const noexcept {
    return record.stateFrame == frameNumber ? record.state : D3D12_RESOURCE_STATE_COMMON;
}

void Device::setListState(BufferRecord& record, D3D12_RESOURCE_STATES state) const noexcept {
    record.state = state;
    record.stateFrame = frameNumber;
}

// The first copy of the list promotes the resource of the buffer from the common state, and a copy the other way moves it on, with every buffer that shares it.
void Device::moveInTransfers(ID3D12GraphicsCommandList4& list, BufferRecord& record, D3D12_RESOURCE_STATES state) const noexcept {
    const bool own = record.range.block == BufferArena::Range::kOwnResource;
    BufferArena::TransferState& transfer = own ? record.transfer : bufferArena->getTransferState(record.range);
    if (transfer.frame == frameNumber && transfer.state != state) {
        const D3D12_RESOURCE_BARRIER toCopy = makeTransition(record.resource.Get(), transfer.state, state);
        list.ResourceBarrier(1, &toCopy);
    }

    transfer = {.state = state, .frame = frameNumber};
}

// A buffer that copies or the list of the passes write, and storage, which stages read as shader resources, take resources of their own, whose states no other buffer shares. A dynamic storage buffer also takes the flag of unordered access, through which compute programs write it.
gpu::Device::Buffer Device::makeBuffer(const BufferDesc& desc) try {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, capabilities);
    const BufferUsage& usage = description.usage;
    const bool own = isWrittenBetweenPasses(description) || usage.storage;

    RetireQueue<Garbage>::Hold room = garbage.hold();
    BufferRecord record{.description = description, .readState = getReadState(usage)};
    if (own) {
        const bool writable = usage.storage && description.update == BufferUpdate::Dynamic;
        record.resource = makeBufferResource(D3D12_HEAP_TYPE_DEFAULT, description.size, D3D12_RESOURCE_STATE_COMMON, writable ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE, desc.label);
    } else {
        BufferArena::Allocation allocation = bufferArena->allocate(description.size);
        record.resource = std::move(allocation.resource);
        record.range = allocation.range;
        if (record.range.block == BufferArena::Range::kOwnResource) {
            setName(*record.resource.Get(), desc.label);
        }
    }

    record.address = record.resource->GetGPUVirtualAddress() + record.range.offset;

    if (!desc.data.empty()) {
        const UploadMemory::Arena::Allocation staged = stageBytes(desc.data);
        ID3D12GraphicsCommandList4& list = getTransferList();
        moveInTransfers(list, record, D3D12_RESOURCE_STATE_COPY_DEST);
        list.CopyBufferRegion(record.resource.Get(), record.range.offset, staged.memory->resource.Get(), staged.offset, description.size);
    }

    const Buffer made{buffers.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {buffers.reserve()};
}

// A view reads the mip levels and layers of its description from the first ones it names, which are the first of the image for an image itself, and a cube array reads whole cubes from its first face.
D3D12_CPU_DESCRIPTOR_HANDLE Device::makeTextureView(ID3D12Resource& resource, const ImageRules::Description& description) {
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = Formats::getViewFormat(description.format);
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    const auto firstMip = static_cast<UINT>(description.baseMipLevel);
    const auto mips = static_cast<UINT>(description.mipLevels);
    const auto firstLayer = static_cast<UINT>(description.baseLayer);
    const auto layers = static_cast<UINT>(description.layers);
    const bool multisampled = description.sampleCount > 1;

    switch (description.type) {
    case TextureType::Flat:
        view.ViewDimension = multisampled ? D3D12_SRV_DIMENSION_TEXTURE2DMS : D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Texture2D = {.MostDetailedMip = firstMip, .MipLevels = mips, .PlaneSlice = 0, .ResourceMinLODClamp = 0.0F};
        break;
    case TextureType::Array:
        view.ViewDimension = multisampled ? D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY : D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
        if (multisampled) {
            view.Texture2DMSArray = {.FirstArraySlice = firstLayer, .ArraySize = layers};
        } else {
            view.Texture2DArray = {.MostDetailedMip = firstMip, .MipLevels = mips, .FirstArraySlice = firstLayer, .ArraySize = layers, .PlaneSlice = 0, .ResourceMinLODClamp = 0.0F};
        }

        break;
    case TextureType::Cube:
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
        view.TextureCube = {.MostDetailedMip = firstMip, .MipLevels = mips, .ResourceMinLODClamp = 0.0F};
        break;
    case TextureType::CubeArray:
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBEARRAY;
        view.TextureCubeArray = {.MostDetailedMip = firstMip, .MipLevels = mips, .First2DArrayFace = firstLayer, .NumCubes = layers / 6, .ResourceMinLODClamp = 0.0F};
        break;
    case TextureType::Volume:
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
        view.Texture3D = {.MostDetailedMip = firstMip, .MipLevels = mips, .ResourceMinLODClamp = 0.0F};
        break;
    }

    const D3D12_CPU_DESCRIPTOR_HANDLE handle = textureViews->allocate();
    device->CreateShaderResourceView(&resource, &view, handle);
    return handle;
}

// Direct3D 12 counts the subresources of a texture by mip level within each layer and then by plane, and those of a volume by mip level alone, whose slices a copy or a view reaches.
UINT Device::getSubresource(const ImageRules::Description& description, int mipLevel, int layer, UINT plane) noexcept {
    const bool volume = description.type == TextureType::Volume;
    const auto slice = static_cast<UINT>(volume ? 0 : layer);
    const auto layers = static_cast<UINT>(volume ? 1 : description.layers);
    const auto levels = static_cast<UINT>(description.mipLevels);
    return static_cast<UINT>(mipLevel) + (slice * levels) + (plane * levels * layers);
}

// The image of a runtime is one layer of its texture of one mip level.
UINT Device::getSubresource(const ImageRecord& image, int mipLevel, int layer, UINT plane) noexcept {
    if (!image.description.external) {
        return getSubresource(image.description, mipLevel, layer, plane);
    }

    return image.externalLayer + (plane * image.externalLayers);
}

// An image of a runtime rests in the state of the passes that draw into it, so its passes move it nowhere.
void Device::addTransition(std::array<D3D12_RESOURCE_BARRIER, kMaxPassBarriers>& barriers, UINT& count, ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after, UINT subresource) noexcept {
    if (before != after) {
        barriers[count++] = makeTransition(resource, before, after, subresource);
    }
}

// The pixels go into upload memory at the footprints that Direct3D 12 lays out for each subresource, and the transfer list copies them into the image, which it moves out of its state and back. Each span holds every layer of its mip level, and subresources count layers apart by the mip levels of the image.
void Device::stagePixels(const ImageRecord& image, std::span<const std::span<const std::byte>> levels) {
    const D3D12_RESOURCE_DESC desc = image.resource->GetDesc();
    const ImageRules::Description& description = image.description;
    const bool volume = description.type == TextureType::Volume;
    const auto layers = static_cast<UINT>(volume ? 1 : description.layers);
    const auto count = static_cast<UINT>(levels.size());

    footprints.resize(static_cast<std::size_t>(count) * layers);
    UINT64 total = 0;
    for (UINT layer = 0; layer < layers; ++layer) {
        const UINT first = getSubresource(description, 0, static_cast<int>(layer));
        UINT64 bytes = 0;
        device->GetCopyableFootprints(&desc, first, count, total, footprints.data() + static_cast<std::size_t>(layer) * count, nullptr, nullptr, &bytes);
        total += (bytes + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT - 1) / D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT * D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
    }

    ID3D12GraphicsCommandList4& list = getTransferList();
    const UploadMemory::Arena::Allocation staged = uploads->allocate(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    const D3D12_RESOURCE_BARRIER toCopy = makeTransition(image.resource.Get(), image.home, D3D12_RESOURCE_STATE_COPY_DEST);
    list.ResourceBarrier(1, &toCopy);

    for (UINT layer = 0; layer < layers; ++layer) {
        for (UINT index = 0; index < count; ++index) {
            const direct3d::MipLevels::Level level = direct3d::MipLevels::describe(description.type, description.width, description.height, description.layers, description.format, static_cast<int>(index));
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = footprints[static_cast<std::size_t>(layer) * count + index];
            const std::byte* source = levels[index].data() + (volume ? 0 : layer * level.sliceBytes);
            const std::size_t slices = volume ? level.layers : 1;
            for (std::size_t slice = 0; slice < slices; ++slice) {
                for (std::size_t row = 0; row < level.rows; ++row) {
                    std::byte* target = staged.data + footprint.Offset + (slice * level.rows + row) * footprint.Footprint.RowPitch;
                    std::memcpy(target, source + slice * level.sliceBytes + row * level.rowBytes, level.rowBytes);
                }
            }

            footprint.Offset += staged.offset;
            const D3D12_TEXTURE_COPY_LOCATION destination{.pResource = image.resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex = getSubresource(description, static_cast<int>(index), static_cast<int>(layer))};
            const D3D12_TEXTURE_COPY_LOCATION from{.pResource = staged.memory->resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = footprint};
            list.CopyTextureRegion(&destination, 0, 0, 0, &from, nullptr);
        }
    }

    const D3D12_RESOURCE_BARRIER toHome = makeTransition(image.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, image.home);
    list.ResourceBarrier(1, &toHome);
}

// The bytes of shading rates are whole numbers, which Direct3D 12 reads from one format alone.
DXGI_FORMAT Device::getImageFormat(const ImageRules::Description& description) noexcept {
    return description.kind == ImageKind::ShadingRate ? DXGI_FORMAT_R8_UINT : Formats::getResourceFormat(description.format);
}

// A dynamic or storage image of more than one mip level of a format whose mip levels the device generates takes the render target flag, since `MipmapGenerator` draws its smaller levels, and a storage image takes the flag of unordered access, through whose views compute programs write it. Cubes and cube arrays are arrays of faces that views read as cubes, and depth images are typeless resources that depth stencil views write and shader resource views sample.
gpu::Device::Image Device::makeImage(const ImageDesc& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, capabilities);
    if (desc.kind == ImageKind::Sparse) {
        return makeSparseImage(desc, description);
    }

    const bool depth = ImageInfo::isDepth(desc.format);
    const bool storage = desc.kind == ImageKind::Storage;
    const bool shadingRates = desc.kind == ImageKind::ShadingRate;
    const bool generates = (desc.kind == ImageKind::Dynamic || storage) && desc.mipLevels > 1 && capabilities.getFormat(desc.format).mipmaps;

    RetireQueue<Garbage>::Hold room = garbage.hold();
    D3D12_RESOURCE_DESC resource{};
    resource.Dimension = desc.type == TextureType::Volume ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resource.Width = static_cast<UINT64>(desc.width);
    resource.Height = static_cast<UINT>(desc.height);
    resource.DepthOrArraySize = static_cast<UINT16>(desc.layers);
    resource.MipLevels = static_cast<UINT16>(desc.mipLevels);
    resource.Format = getImageFormat(description);
    resource.SampleDesc.Count = static_cast<UINT>(desc.sampleCount);
    resource.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resource.Flags = desc.kind == ImageKind::RenderTarget || generates ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : (depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_NONE);
    if (storage) {
        resource.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    }

    ImageRecord record{.description = description};
    record.home = depth ? D3D12_RESOURCE_STATE_DEPTH_READ | kShaderResource : (shadingRates ? D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE : kShaderResource);
    const D3D12_HEAP_PROPERTIES heap = StateDescriptions::makeHeap(D3D12_HEAP_TYPE_DEFAULT);
    HResult::check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &resource, record.home, nullptr, IID_PPV_ARGS(record.resource.GetAddressOf())), std::format("create the {}x{} image \"{}\"", desc.width, desc.height, desc.label));
    setName(*record.resource.Get(), desc.label);
    if (!shadingRates) {
        record.view = makeTextureView(*record.resource.Get(), description);
    }

    if (desc.kind == ImageKind::Texture) {
        stagePixels(record, desc.levels);
    }

    if (storage) {
        record.storageViews.resize(static_cast<std::size_t>(desc.mipLevels));
    }

    const Image made{images.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

// The image is the texture of a runtime, which keeps it in the state of a render target or of depth writes between the frames that draw into it, so the image rests in that state, and its one attachment writes the layer or the face of the texture that the runtime names.
gpu::Device::Image Device::importImage(const ExternalImage& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, capabilities);
    const bool depth = ImageInfo::isDepth(desc.format);
    const bool arrayed = desc.kind == ExternalImage::Kind::Cube || desc.layers > 1;
    const auto slice = static_cast<UINT>(desc.layer);

    RetireQueue<Garbage>::Hold room = garbage.hold();
    ImageRecord record{.description = description};
    record.resource = reinterpret_cast<ID3D12Resource*>(static_cast<std::uintptr_t>(desc.handle));
    record.home = depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_RENDER_TARGET;
    record.externalLayer = slice;
    record.externalLayers = static_cast<UINT>(desc.layers);

    Attachment attachment{};
    if (depth) {
        D3D12_DEPTH_STENCIL_VIEW_DESC view{};
        view.Format = Formats::getDepthFormat(desc.format);
        view.ViewDimension = arrayed ? D3D12_DSV_DIMENSION_TEXTURE2DARRAY : D3D12_DSV_DIMENSION_TEXTURE2D;
        if (arrayed) {
            view.Texture2DArray = {.MipSlice = 0, .FirstArraySlice = slice, .ArraySize = 1};
        }

        attachment.handle = depthViews->allocate();
        device->CreateDepthStencilView(record.resource.Get(), &view, attachment.handle);
    } else {
        D3D12_RENDER_TARGET_VIEW_DESC view{};
        view.Format = Formats::getViewFormat(desc.format);
        view.ViewDimension = arrayed ? D3D12_RTV_DIMENSION_TEXTURE2DARRAY : D3D12_RTV_DIMENSION_TEXTURE2D;
        if (arrayed) {
            view.Texture2DArray = {.MipSlice = 0, .FirstArraySlice = slice, .ArraySize = 1, .PlaneSlice = 0};
        }

        attachment.handle = targetViews->allocate();
        device->CreateRenderTargetView(record.resource.Get(), &view, attachment.handle);
    }

    record.attachments.push_back(attachment);
    const Image made{images.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

// A video frame in a shared texture of Direct3D 11 opens on the device by its NT handle, and the queue waits for the shared fence of the producer before the commands after it. The texture rests in the common state, from which the draws that sample it promote it to a state of shader resources that decays back once their list ran, as Direct3D 12 does for textures that other devices share. The release of the frame runs once the GPU finished the last frame that may read it.
gpu::Device::Image Device::importFrame(ExternalFrame&& desc) try {
    FrameHold hold(std::move(desc.release));
    const ImageRules::Description description = ImageRules::checkFrame(desc, capabilities);
    if (isLost()) {
        return {images.reserve()};
    }

    RetireQueue<Garbage>::Hold room = garbage.hold();
    ImageRecord record{.description = description, .home = D3D12_RESOURCE_STATE_COMMON, .frameHold = std::move(hold)};
    const auto sharedTexture = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(desc.handle));
    const HRESULT openedTexture = device->OpenSharedHandle(sharedTexture, IID_PPV_ARGS(record.resource.GetAddressOf()));
    HResult::checkShared(openedTexture, device->GetDeviceRemovedReason());

    const D3D12_RESOURCE_DESC shared = record.resource->GetDesc();
    const bool sized = shared.Width == static_cast<UINT64>(desc.width) && shared.Height == static_cast<UINT>(desc.height) && shared.DepthOrArraySize == 1 && shared.SampleDesc.Count == 1;
    const bool sampled = shared.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D && (shared.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE) == 0;
    if (!sized || !sampled || !Formats::isFrameFormat(shared.Format, desc.format)) {
        ImageRules::refuseFrame();
    }

    if (desc.fence != -1) {
        const auto sharedFence = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(desc.fence));
        const HRESULT openedFence = device->OpenSharedHandle(sharedFence, IID_PPV_ARGS(record.frameFence.GetAddressOf()));
        HResult::checkShared(openedFence, device->GetDeviceRemovedReason());

        HResult::check(queue->Wait(record.frameFence.Get(), desc.fenceValue), "wait for the fence of a video frame");
    }

    // Direct3D 12 reads the luma and the chroma of video through a view of each plane in the format of the plane.
    if (ExternalFrame::isVideo(desc.format)) {
        const std::array<DXGI_FORMAT, 2> planes = Formats::getPlaneFormats(desc.format);
        record.view = makePlaneView(*record.resource.Get(), planes[0], 0);
        record.chromaView = makePlaneView(*record.resource.Get(), planes[1], 1);
        record.levelViews.reserve(1);
    } else {
        record.view = makeTextureView(*record.resource.Get(), description);
    }

    const Image made{images.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

D3D12_CPU_DESCRIPTOR_HANDLE Device::makePlaneView(ID3D12Resource& resource, DXGI_FORMAT format, UINT plane) {
    D3D12_SHADER_RESOURCE_VIEW_DESC view{.Format = format, .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D, .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING};
    view.Texture2D = {.MostDetailedMip = 0, .MipLevels = 1, .PlaneSlice = plane, .ResourceMinLODClamp = 0.0F};
    const D3D12_CPU_DESCRIPTOR_HANDLE handle = textureViews->allocate();
    device->CreateShaderResourceView(&resource, &view, handle);
    return handle;
}

// A shared texture of video samples through a view of each plane where the GPU reads the format in a pixel shader.
bool Device::samplesPlanes(DXGI_FORMAT format) const {
    D3D12_FEATURE_DATA_FORMAT_SUPPORT support{.Format = format};
    if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support)))) {
        return false;
    }

    const auto needed = static_cast<UINT>(D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE);
    return (static_cast<UINT>(support.Support1) & needed) == needed;
}

// The view shares the resource of its image and rests in its state, and the image keeps the id of the view, so destroying the image destroys the view with it. The image takes room for the id before the view exists, so a view that the table holds always joins its image.
gpu::Device::Image Device::makeView(const ViewDesc& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    ImageRecord& image = images.get(desc.image.id);
    const ImageRules::Description description = ImageRules::checkView(image.description, desc, capabilities);
    RetireQueue<Garbage>::Hold room = garbage.hold();
    image.views.reserve(image.views.size() + 1);

    ImageRecord view{.resource = image.resource, .description = description, .home = image.home};
    view.view = makeTextureView(*image.resource.Get(), description);
    const std::uint64_t id = images.add(std::move(view), desc.kept.id);
    room.keep();
    image.views.push_back(id);
    return {id};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

gpu::Device::Sampler Device::makeSampler(const SamplerDesc& desc) try {
    if (isLost()) {
        return {samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, capabilities);
    const D3D12_SAMPLER_DESC sampler = StateDescriptions::makeSampler(desc);
    RetireQueue<Garbage>::Hold room = garbage.hold();
    SamplerRecord record{.handle = samplerViews->allocate(), .description = description};
    device->CreateSampler(&sampler, record.handle);
    const Sampler made{samplers.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {samplers.reserve()};
}

gpu::Device::Program Device::makeProgram(const ProgramDesc& desc) try {
    if (isLost()) {
        return {programs.reserve()};
    }

    const ProgramSlots::Description slots = direct3d::ShaderRegisters::check(desc, capabilities, language);
    ProgramRecord record{.layout = rootSignatures->make(desc), .frames = readFrames(desc), .slots = slots, .key = PipelineKey::ofProgram(desc)};
    if (desc.isCompute()) {
        record.computeCode = compiler->compile(desc.compute, desc.label);
        return {programs.add(std::move(record), desc.kept.id)};
    }

    record.vertexCode = compiler->compile(desc.vertex, desc.label);
    record.fragmentCode = compiler->compile(desc.fragment, desc.label);
    return {programs.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {programs.reserve()};
}

std::vector<Device::FrameSlot> Device::readFrames(const ProgramDesc& desc) {
    std::vector<FrameSlot> frames;
    for (const FrameBinding& frame : desc.frames) {
        const auto block = std::ranges::find(desc.blocks, frame.planes->conversion, &BlockBinding::slot);
        frames.push_back({.texture = frame.texture, .chroma = frame.planes->chroma, .conversion = static_cast<std::size_t>(frame.planes->conversion), .size = block->size});
    }

    return frames;
}

gpu::Device::Preparation Device::prepareProgram(const ProgramDesc& desc, core::SerialQueue&) {
    if (isLost()) {
        return {};
    }

    return compiler->prepare(desc);
}

int Device::chooseSamples(int asked) {
    return windowSamples.choose(asked, WindowSamples::getCounts(capabilities, PixelFormat::Bgra8, PixelFormat::Depth24Stencil8));
}

gpu::Device::Pipeline Device::makePipeline(const PipelineDesc& desc) try {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record{.layout = program.layout, .frames = program.frames, .description = PipelineRules::check(desc, program.slots, capabilities), .topology = StateDescriptions::toTopology(desc.primitive), .indexFormat = Formats::getIndexFormat(desc.indexType)};
    for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
        record.strides[index] = static_cast<UINT>(desc.buffers[index].stride);
    }

    const auto source = std::make_shared<PipelineSource>(desc, PipelineSource::Program{.key = program.key, .signature = program.layout.signature, .vertexCode = program.vertexCode, .fragmentCode = program.fragmentCode, .views = program.slots.views}, PipelineSource::Swapchain{.color = swapchainColor, .samples = pipelineSampleCount});
    if (desc.swapchain) {
        record.source = source;
    }

    RetireQueue<Garbage>::Hold room = garbage.hold();
    if (desc.compileQueue != nullptr) {
        record.progress = PipelineState::Compiling;
        const Pipeline compiling{pipelines.add(std::move(record), desc.kept.id)};
        room.keep();
        compiles.start(*desc.compileQueue, compiling.id, [this, source] { return source->make(*library); });
        return compiling;
    }

    record.state = source->make(*library);
    const Pipeline made{pipelines.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {pipelines.reserve()};
}

// No frame drew with a pipeline that was destroyed while it compiled, so its state goes at once. A pipeline that failed because the GPU went away loses the device.
void Device::landPipelines() {
    // clang-format off
    compiles.land([this](Compiles::Compiled& compiled) {
        PipelineRecord* record = pipelines.find(compiled.subject);
        if (record == nullptr) {
            return;
        }

        record->progress = compiled.state ? PipelineState::Ready : PipelineState::Failed;
        if (compiled.state) {
            record->state = std::move(*compiled.state);
            return;
        }

        const HRESULT removal = device->GetDeviceRemovedReason();
        if (FAILED(removal)) {
            loseDevice(removal);
        } else if (!compiled.error.empty()) {
            core::Log::error("{}", compiled.error);
        }
    });
    // clang-format on
}

// A lost device makes empty pipelines, which compile nothing.
gpu::Device::PipelineState Device::getPipelineState(Pipeline pipeline) const {
    if (isLost()) {
        return PipelineState::Ready;
    }

    return pipelines.get(pipeline.id).progress;
}

// The stages that `D3DCompile` makes count beside the pipelines of the driver, since a frame waits for either one.
gpu::Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    const PipelineCounts made = library->getCounts();
    const PipelineCounts stages = compiler->getCounts();
    return {.compiled = made.compiled + stages.compiled, .restored = made.restored + stages.restored};
}

void Device::keepPipelines(core::SerialQueue& writes) {
    if (isLost()) {
        return;
    }

    library->keep(writes);
    compiler->keep(writes);
}

gpu::Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) try {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record{.layout = program.layout, .description = PipelineRules::checkCompute(program.slots)};
    // clang-format off
    auto compile = [this, key = program.key, signature = program.layout.signature, code = program.computeCode, label = std::string(desc.label)] {
        const D3D12_SHADER_BYTECODE stage{.pShaderBytecode = code->GetBufferPointer(), .BytecodeLength = code->GetBufferSize()};
        const D3D12_COMPUTE_PIPELINE_STATE_DESC state{.pRootSignature = signature.Get(), .CS = stage, .NodeMask = 0, .CachedPSO = {}, .Flags = D3D12_PIPELINE_STATE_FLAG_NONE};
        ComPtr<ID3D12PipelineState> compiled = library->make(key, state, label);
        setName(*compiled.Get(), label);
        return compiled;
    };
    // clang-format on

    RetireQueue<Garbage>::Hold room = garbage.hold();
    if (desc.compileQueue != nullptr) {
        record.progress = PipelineState::Compiling;
        const Pipeline compiling{pipelines.add(std::move(record), desc.kept.id)};
        room.keep();
        compiles.start(*desc.compileQueue, compiling.id, std::move(compile));
        return compiling;
    }

    record.state = compile();
    const Pipeline made{pipelines.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {pipelines.reserve()};
}

void Device::rebuildSwapchainPipelines() {
    // clang-format off
    pipelines.forEach([this](PipelineRecord& record) {
        if (!record.source) {
            return;
        }

        record.source->setSampleCount(pipelineSampleCount);
        ComPtr<ID3D12PipelineState> made = record.source->make(*library);
        retire(std::move(record.state));
        record.state = std::move(made);
    });
    // clang-format on
    bound.state = nullptr;
}

// Direct3D tells the layout only of a resource, so the device makes one without memory, and an image that the driver refuses is one that the device does not make sparse.
gpu::Device::TileLayout Device::getTileLayout(const ImageDesc& desc) const {
    if (isLost() || desc.type != TextureType::Flat || !capabilities.getFormat(desc.format).sparse) {
        return {};
    }

    const D3D12_RESOURCE_DESC described = describeSparse(desc);
    ComPtr<ID3D12Resource> resource;
    if (FAILED(device->CreateReservedResource(&described, kShaderResource, nullptr, IID_PPV_ARGS(resource.GetAddressOf())))) {
        return {};
    }

    return readTileLayout(*resource.Get(), desc);
}

gpu::Device::TilePool Device::makeTilePool(const TilePoolDesc& desc) try {
    if (isLost()) {
        return {tilePools.reserve()};
    }

    SparseTiles::checkPool(desc, capabilities);
    const D3D12_HEAP_DESC described{.SizeInBytes = static_cast<UINT64>(desc.tiles) * kTileBytes, .Properties = StateDescriptions::makeHeap(D3D12_HEAP_TYPE_DEFAULT), .Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT, .Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES};
    auto record = std::make_shared<TilePoolRecord>(TilePoolRecord{.slots = TileSlots(desc.tiles)});
    HResult::check(device->CreateHeap(&described, IID_PPV_ARGS(record->heap.GetAddressOf())), std::format("create the {} tiles of \"{}\"", desc.tiles, desc.label));
    setName(*record->heap.Get(), desc.label);
    return {tilePools.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {tilePools.reserve()};
}

// The images of the pool and the frames in flight hold on to its heap.
void Device::destroy(TilePool pool) noexcept {
    tilePools.remove(pool.id).reset();
}

D3D12_RESOURCE_DESC Device::describeSparse(const ImageDesc& desc) noexcept {
    D3D12_RESOURCE_DESC described{};
    described.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    described.Width = static_cast<UINT64>(desc.width);
    described.Height = static_cast<UINT>(desc.height);
    described.DepthOrArraySize = 1;
    described.MipLevels = static_cast<UINT16>(desc.mipLevels);
    described.Format = Formats::getResourceFormat(desc.format);
    described.SampleDesc.Count = 1;
    described.Layout = D3D12_TEXTURE_LAYOUT_64KB_UNDEFINED_SWIZZLE;
    return described;
}

// The tiles are the standard ones of the format, while the driver packs the mip levels that it chooses.
gpu::Device::TileLayout Device::readTileLayout(ID3D12Resource& resource, const ImageDesc& desc) const {
    UINT tiles = 0;
    D3D12_PACKED_MIP_INFO packed{};
    D3D12_TILE_SHAPE shape{};
    UINT subresources = 0;
    device->GetResourceTiling(&resource, &tiles, &packed, &shape, &subresources, 0, nullptr);

    TileLayout layout = SparseTiles::getStandardLayout(desc);
    layout.tailLevel = packed.NumPackedMips > 0 ? packed.NumStandardMips : desc.mipLevels;
    layout.tailTiles = static_cast<int>(packed.NumTilesForPackedMips);
    return layout;
}

// A room of its own holds the heap of the pool, which the image keeps until the GPU finished with it.
gpu::Device::Image Device::makeSparseImage(const ImageDesc& desc, const ImageRules::Description& description) {
    ImageRecord record{.description = description, .home = kShaderResource, .pool = tilePools.get(desc.tilePool.id)};
    RetireQueue<Garbage>::Hold room = garbage.hold(2);
    const D3D12_RESOURCE_DESC described = describeSparse(desc);
    HResult::check(device->CreateReservedResource(&described, record.home, nullptr, IID_PPV_ARGS(record.resource.GetAddressOf())), std::format("create the {}x{} sparse image \"{}\"", desc.width, desc.height, desc.label));
    setName(*record.resource.Get(), desc.label);
    record.tiles.emplace(description, readTileLayout(*record.resource.Get(), desc));
    record.slots.resize(record.tiles->getTileCount());
    record.view = makeTextureView(*record.resource.Get(), description);
    const Image made{images.add(std::move(record), desc.kept.id)};
    room.keep();
    return made;
}

gpu::Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) try {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, capabilities);
    const UINT count = static_cast<UINT>(desc.count) * static_cast<UINT>(kFramesInFlight);
    QuerySetRecord record{.results = QueryResults(desc.count, kFramesInFlight)};
    const D3D12_QUERY_HEAP_DESC heap{.Type = D3D12_QUERY_HEAP_TYPE_OCCLUSION, .Count = count, .NodeMask = 0};
    HResult::check(device->CreateQueryHeap(&heap, IID_PPV_ARGS(record.heap.GetAddressOf())), "make a set of occlusion queries");
    record.readback = makeBufferResource(D3D12_HEAP_TYPE_READBACK, UINT64{count} * sizeof(std::uint64_t), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE, desc.label);
    void* data = nullptr;
    HResult::check(record.readback->Map(0, nullptr, &data), "map the answers of a set of occlusion queries");
    record.mapped = static_cast<const std::uint64_t*>(data);

    // The heap and the buffer each take a room of their own among the objects that wait for the GPU.
    garbage.hold(2).keep();
    return {querySets.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {querySets.reserve()};
}

std::optional<bool> Device::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return querySets.get(queries.id).results.getResult(index);
}

void Device::destroy(QuerySet queries) noexcept {
    if (std::optional<QuerySetRecord> record = querySets.remove(queries.id)) {
        garbage.retire({.object = std::move(record->heap)}, fenceValue + 1);
        garbage.retire({.object = std::move(record->readback)}, fenceValue + 1);
    }
}

// The queries that the frame ran resolve in ranges of neighbors, since Direct3D 12 resolves no query that a list never ran.
void Device::resolveQueries() {
    // clang-format off
    querySets.forEach([this](QuerySetRecord& record) {
        const std::span<const std::uint32_t> ran = record.results.getRun(frameIndex);
        std::size_t start = 0;
        for (std::size_t end = 1; end <= ran.size(); ++end) {
            if (end < ran.size() && ran[end] == ran[end - 1] + 1) {
                continue;
            }

            const UINT first = record.getQuery(frameIndex, ran[start]);
            commands->ResolveQueryData(record.heap.Get(), D3D12_QUERY_TYPE_BINARY_OCCLUSION, first, static_cast<UINT>(end - start), record.readback.Get(), UINT64{first} * sizeof(std::uint64_t));
            start = end;
        }
    });
    // clang-format on
}

// The GPU finished the last frame of the slot that opens, whose answers its queries resolved.
void Device::collectQueries() {
    querySets.forEach([this](QuerySetRecord& record) { record.results.collect(frameIndex, [this, &record](std::uint32_t index) { return std::optional<bool>(record.mapped[record.getQuery(frameIndex, index)] != 0); }); });
}

void Device::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    buffers.continueAfter(losses, slots);
    images.continueAfter(losses, slots);
    samplers.continueAfter(losses, slots);
    programs.continueAfter(losses, slots);
    pipelines.continueAfter(losses, slots);
    querySets.continueAfter(losses, slots);
    tilePools.continueAfter(losses, slots);
    bundles.continueAfter(losses, slots);
}

std::size_t Device::getLastSlot() const noexcept {
    return std::max({buffers.getLastSlot(), images.getLastSlot(), samplers.getLastSlot(), programs.getLastSlot(), pipelines.getLastSlot(), querySets.getLastSlot(), tilePools.getLastSlot(), bundles.getLastSlot()});
}

void Device::destroy(Buffer buffer) noexcept {
    if (std::optional<BufferRecord> record = buffers.remove(buffer.id)) {
        garbage.retire({.object = std::move(record->resource), .range = record->range}, fenceValue + 1);
    }
}

// An image destroys its views with it, at the same fence, and a view leaves its image, which forgets the id of the view.
void Device::destroy(Image image) noexcept {
    std::optional<ImageRecord> record = images.remove(image.id);
    if (!record) {
        return;
    }

    if (record->description.isView()) {
        ImageRecord* viewed = images.find(record->description.viewed.id);
        if (viewed != nullptr) {
            std::erase(viewed->views, image.id);
        }

        garbage.retire({.object = std::move(record->resource), .heap = textureViews.get(), .handle = record->view}, fenceValue + 1);
        return;
    }

    for (const std::uint64_t id : record->views) {
        std::optional<ImageRecord> view = images.remove(id);
        if (view) {
            garbage.retire({.object = std::move(view->resource), .heap = textureViews.get(), .handle = view->view}, fenceValue + 1);
        }
    }

    if (record->tiles) {
        record->tiles->visitHeld([&](std::size_t tile) { record->pool->slots.give(record->slots[tile]); });
        garbage.retire({.object = record->pool->heap}, fenceValue + 1);
    }

    // The view of the chroma of a frame, whose room the import reserved, and the unordered access views of a storage image go with the views of single mip levels, in the same heap.
    if (record->chromaView.ptr != 0) {
        record->levelViews.push_back(record->chromaView);
    }

    for (const D3D12_CPU_DESCRIPTOR_HANDLE view : record->storageViews) {
        if (view.ptr != 0) {
            record->levelViews.push_back(view);
        }
    }

    // An image of a runtime has no view that shaders read.
    DescriptorHeap* attachmentHeap = record->description.kind == ImageKind::DepthStencil ? depthViews.get() : targetViews.get();
    DescriptorHeap* viewHeap = record->description.external ? nullptr : textureViews.get();
    garbage.retire({.object = std::move(record->resource), .heap = viewHeap, .handle = record->view, .levelViews = std::move(record->levelViews), .attachmentHeap = attachmentHeap, .attachments = std::move(record->attachments), .frame = std::move(record->frameHold), .frameFence = std::move(record->frameFence)}, fenceValue + 1);
}

void Device::destroy(Sampler sampler) noexcept {
    if (std::optional<SamplerRecord> record = samplers.remove(sampler.id)) {
        garbage.retire({.heap = samplerViews.get(), .handle = record->handle}, fenceValue + 1);
    }
}

void Device::destroy(Program program) noexcept {
    programs.remove(program.id);
}

void Device::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    if (std::optional<PipelineRecord> record = pipelines.remove(pipeline.id)) {
        garbage.retire({.object = std::move(record->state)}, fenceValue + 1);
    }

    if (bound.pipeline == pipeline.id) {
        bound.pipeline = 0;
    }
}

void Device::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
}

// A stream buffer takes the bytes in the transfer list, before the passes of the frame that read them, and the other buffers take them in the list of the passes at the place of the write.
void Device::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRecord& record = buffers.get(buffer.id);
    BufferRules::checkWrite(record.description, offset, data.size());
    rules.writeBuffer(buffer, record.description.update);
    if (data.empty()) {
        return;
    }

    const UploadMemory::Arena::Allocation staged = stageBytes(data);
    if (record.description.update == BufferUpdate::Stream) {
        ID3D12GraphicsCommandList4& list = getTransferList();
        moveInTransfers(list, record, D3D12_RESOURCE_STATE_COPY_DEST);
        list.CopyBufferRegion(record.resource.Get(), record.range.offset + offset, staged.memory->resource.Get(), staged.offset, data.size());
        return;
    }

    copyIntoBuffer(record, offset, *staged.memory->resource.Get(), staged.offset, data.size());
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// A copy promotes its source from the state that the list gave it, as a draw does, and a source that a write of the list left in its read states reads as it is.
void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRecord& from = buffers.get(source.id);
    BufferRecord& to = buffers.get(destination.id);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    rules.copyBuffer(destination);
    openFrame();

    if (isWrittenBetweenPasses(from.description)) {
        setListState(from, getListState(from) | D3D12_RESOURCE_STATE_COPY_SOURCE);
    }

    copyIntoBuffer(to, destinationOffset, *from.resource.Get(), from.range.offset + sourceOffset, size);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The buffer is the footprint of a texture of the size of the level in whole blocks, and only the subresource of the mip level and layer leaves its state for the copy.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    BufferRecord& from = buffers.get(source.id);
    const ImageRecord& image = images.get(destination.id);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, capabilities);
    rules.copyBlocks();
    openFrame();

    if (isWrittenBetweenPasses(from.description)) {
        setListState(from, getListState(from) | D3D12_RESOURCE_STATE_COPY_SOURCE);
    }

    const PixelFormat format = image.description.format;
    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const ImageInfo::Block block = ImageInfo::getBlock(format);
    const std::size_t columns = ImageInfo::getRowBytes(format, level.width) / block.bytes;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    footprint.Offset = from.range.offset + offset;
    footprint.Footprint.Format = getImageFormat(image.description);
    footprint.Footprint.Width = static_cast<UINT>(columns) * static_cast<UINT>(block.width);
    footprint.Footprint.Height = static_cast<UINT>(ImageInfo::getRowCount(format, level.height) * block.height);
    footprint.Footprint.Depth = 1;
    footprint.Footprint.RowPitch = static_cast<UINT>(ImageInfo::getBlockRowPitch(format, level.width));

    const UINT subresource = getSubresource(image.description, mipLevel, layer);
    const D3D12_RESOURCE_BARRIER toCopy = makeTransition(image.resource.Get(), image.home, D3D12_RESOURCE_STATE_COPY_DEST, subresource);
    commands->ResourceBarrier(1, &toCopy);

    const D3D12_TEXTURE_COPY_LOCATION target{.pResource = image.resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex = subresource};
    const D3D12_TEXTURE_COPY_LOCATION blocks{.pResource = from.resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = footprint};
    commands->CopyTextureRegion(&target, 0, 0, 0, &blocks, nullptr);

    const D3D12_RESOURCE_BARRIER toHome = makeTransition(image.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, image.home, subresource);
    commands->ResourceBarrier(1, &toHome);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The buffer goes from the state that the list gave it to the copy and on to the read states of its usages, so the passes and copies before the copy read the old bytes, those after it the new ones, and two writes of one range land in their order.
void Device::copyIntoBuffer(BufferRecord& record, std::size_t offset, ID3D12Resource& source, UINT64 sourceOffset, std::size_t size) {
    const D3D12_RESOURCE_BARRIER toCopy = makeTransition(record.resource.Get(), getListState(record), D3D12_RESOURCE_STATE_COPY_DEST);
    commands->ResourceBarrier(1, &toCopy);
    commands->CopyBufferRegion(record.resource.Get(), record.range.offset + offset, &source, sourceOffset, size);
    const D3D12_RESOURCE_BARRIER toRead = makeTransition(record.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, record.readState);
    commands->ResourceBarrier(1, &toRead);
    setListState(record, record.readState);
}

// The queue changes the tiles after the lists that it holds and before the lists of the frame, which it takes at the end of the frame. The first uploads of the frame wait for the draws that read the memory of a tile before it changed hands. A binding that breaks the contract keeps the ones before it.
void Device::bindTiles(std::span<const TileBinding> bindings) try {
    if (isLost()) {
        return;
    }

    rules.bindTiles();
    if (bindings.empty()) {
        return;
    }

    D3D12_RESOURCE_BARRIER moved{};
    moved.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
    getTransferList().ResourceBarrier(1, &moved);
    for (const TileBinding& binding : bindings) {
        ImageRecord& record = images.get(binding.image.id);
        if (!record.tiles) {
            SparseTiles::refuse();
        }

        static_cast<void>(record.tiles->change(binding, record.pool->slots.getFreeCount()));
        bindTile(record, binding);
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The tiles of the tail are numbered along their first mip level, whatever its size.
void Device::bindTile(ImageRecord& record, const TileBinding& binding) {
    const TileLayout& layout = record.tiles->getLayout();
    const std::size_t first = record.tiles->getTile(binding.mipLevel, binding.x, binding.y);
    const bool tail = binding.mipLevel == layout.tailLevel;
    const D3D12_TILE_REGION_SIZE one{.NumTiles = 1, .UseBox = FALSE};
    const D3D12_TILE_RANGE_FLAGS flags = binding.bound ? D3D12_TILE_RANGE_FLAG_NONE : D3D12_TILE_RANGE_FLAG_NULL;
    const UINT count = 1;
    for (UINT index = 0; index < static_cast<UINT>(tail ? layout.tailTiles : 1); ++index) {
        UINT& slot = record.slots[first + index];
        if (binding.bound) {
            slot = record.pool->slots.take();
        }

        const D3D12_TILED_RESOURCE_COORDINATE place{.X = static_cast<UINT>(binding.x) + index, .Y = static_cast<UINT>(binding.y), .Z = 0, .Subresource = static_cast<UINT>(binding.mipLevel)};
        queue->UpdateTileMappings(record.resource.Get(), 1, &place, &one, binding.bound ? record.pool->heap.Get() : nullptr, 1, &flags, binding.bound ? &slot : nullptr, &count, D3D12_TILE_MAPPING_FLAG_NONE);
        if (!binding.bound) {
            record.pool->slots.give(slot);
        }
    }
}

void Device::writeImages(std::span<const ImageWrite> writes) try {
    if (isLost()) {
        return;
    }

    rules.writeImages();
    for (const ImageWrite& write : writes) {
        const ImageRecord& record = images.get(write.image.id);
        ImageRules::checkWrite(record.description, write);
        if (record.tiles) {
            record.tiles->checkWrite(write);
        }
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return images.get(image.id).description; });

    for (const ImageWrite& write : writes) {
        stageRegion(images.get(write.image.id), write);
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The pixels of a region go into upload memory at the footprint that Direct3D 12 lays out for a subresource of its size in whole blocks, and the transfer list copies them into the region of the subresource of the mip level and layer, or of the slice of a volume at its depth, which alone it moves out of its state and back.
void Device::stageRegion(const ImageRecord& image, const ImageWrite& write) {
    const ImageRules::Description& description = image.description;
    const Region& region = write.region;
    const ImageInfo::Block block = ImageInfo::getBlock(description.format);
    D3D12_RESOURCE_DESC desc = image.resource->GetDesc();
    desc.Width = static_cast<UINT64>((region.width + block.width - 1) / block.width * block.width);
    desc.Height = static_cast<UINT>((region.height + block.height - 1) / block.height * block.height);
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 total = 0;
    device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &total);

    const std::size_t rowBytes = ImageInfo::getRowBytes(description.format, region.width);
    const int rows = ImageInfo::getRowCount(description.format, region.height);
    ID3D12GraphicsCommandList4& list = getTransferList();
    const UploadMemory::Arena::Allocation staged = uploads->allocate(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    for (int row = 0; row < rows; ++row) {
        std::memcpy(staged.data + static_cast<std::size_t>(row) * footprint.Footprint.RowPitch, write.pixels.data() + static_cast<std::size_t>(row) * rowBytes, rowBytes);
    }

    const UINT subresource = getSubresource(description, write.mipLevel, write.layer);
    const D3D12_RESOURCE_BARRIER toCopy = makeTransition(image.resource.Get(), image.home, D3D12_RESOURCE_STATE_COPY_DEST, subresource);
    list.ResourceBarrier(1, &toCopy);

    footprint.Offset = staged.offset;
    const auto depth = static_cast<UINT>(description.type == TextureType::Volume ? write.layer : 0);
    const D3D12_TEXTURE_COPY_LOCATION destination{.pResource = image.resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex = subresource};
    const D3D12_TEXTURE_COPY_LOCATION from{.pResource = staged.memory->resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = footprint};
    list.CopyTextureRegion(&destination, static_cast<UINT>(region.x), static_cast<UINT>(region.y), depth, &from, nullptr);

    const D3D12_RESOURCE_BARRIER toHome = makeTransition(image.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, image.home, subresource);
    list.ResourceBarrier(1, &toHome);
}

// The views of single mip levels that the draws of the level below each one sample, as an array of every layer for flat images, arrays and cubes, and as a volume for a volume. The first generation makes them, and they go with the image in its entry of the garbage.
void Device::makeLevelViews(ImageRecord& image) {
    if (!image.levelViews.empty()) {
        return;
    }

    const ImageRules::Description& description = image.description;
    const bool volume = description.type == TextureType::Volume;
    image.levelViews.reserve(static_cast<std::size_t>(description.mipLevels - 1));
    for (int level = 0; level + 1 < description.mipLevels; ++level) {
        ImageRules::Description single = description;
        single.type = volume ? TextureType::Volume : TextureType::Array;
        single.baseMipLevel = level;
        single.mipLevels = 1;
        image.levelViews.push_back(makeTextureView(*image.resource.Get(), single));
    }
}

// Moves every layer of a mip level, or the one subresource of a level of a volume, in one batch of barriers.
void Device::moveLevel(const ImageRecord& image, int mipLevel, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    const ImageRules::Description& description = image.description;
    const int layers = description.type == TextureType::Volume ? 1 : description.layers;
    levelBarriers.clear();
    for (int layer = 0; layer < layers; ++layer) {
        levelBarriers.push_back(makeTransition(image.resource.Get(), before, after, getSubresource(description, mipLevel, layer)));
    }

    commands->ResourceBarrier(static_cast<UINT>(levelBarriers.size()), levelBarriers.data());
}

// A heap that runs out of room is replaced, and a new heap always has room for a table of one view.
D3D12_GPU_DESCRIPTOR_HANDLE Device::writeTextureTable(D3D12_CPU_DESCRIPTOR_HANDLE view) {
    const std::array<D3D12_CPU_DESCRIPTOR_HANDLE, 1> sources{view};
    std::optional<D3D12_GPU_DESCRIPTOR_HANDLE> written = textureTables->write(sources);
    while (!written) {
        retire(textureTables->grow());
        setHeaps();
        written = textureTables->write(sources);
    }

    return *written;
}

// Each smaller level moves alone into the state of a render target while the level above it rests in the state that shaders read, and returns once its draws end, so the next level reads what they wrote. The draws set their own pipeline, root signature and tables, which the next draws of the frame set again.
void Device::generateMipmaps(Image image) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    ImageRecord& record = images.get(image.id);
    const ImageRules::Description& description = record.description;
    ImageRules::checkMipmaps(description, capabilities);
    rules.generateMipmaps();
    openFrame();
    makeLevelViews(record);

    const bool volume = description.type == TextureType::Volume;
    mipmaps->begin(*commands.Get(), Formats::getViewFormat(description.format), volume);
    for (int level = 1; level < description.mipLevels; ++level) {
        const ImageInfo::Extent extent = description.getLevelExtent(level);
        const D3D12_GPU_DESCRIPTOR_HANDLE source = writeTextureTable(record.levelViews[static_cast<std::size_t>(level - 1)]);
        moveLevel(record, level, record.home, D3D12_RESOURCE_STATE_RENDER_TARGET);

        for (int layer = 0; layer < extent.depth; ++layer) {
            const float sampled = volume ? (static_cast<float>(layer) + 0.5F) / static_cast<float>(extent.depth) : static_cast<float>(layer);
            const MipmapGenerator::Target target{.view = getAttachment(record, level, layer), .source = source, .width = static_cast<UINT>(extent.width), .height = static_cast<UINT>(extent.height), .layer = sampled};
            mipmaps->draw(*commands.Get(), target);
        }

        moveLevel(record, level, D3D12_RESOURCE_STATE_RENDER_TARGET, record.home);
    }

    bound.pipeline = 0;
    bound.state = nullptr;
    bound.signature = nullptr;
    bound.topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    bound.tablesSet = {};
    bound.tableCounts = {};
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The drawn image moves into the state that shaders read and the buffer of the swapchain into the state of a render target for the pass, and both return to where they rest. The pass sets its own pipeline, root signature and table, which the next draws of the frame set again.
void Device::showExtendedRange(SurfaceChain& chain, ID3D12Resource& backBuffer) {
    chain.swapchain->followMonitor();
    const D3D12_GPU_DESCRIPTOR_HANDLE source = writeTextureTable(chain.extendedSource);
    const std::array<D3D12_RESOURCE_BARRIER, 2> toDraw{makeTransition(chain.extendedColor.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE), makeTransition(&backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET)};
    commands->ResourceBarrier(static_cast<UINT>(toDraw.size()), toDraw.data());

    const Surface::Size& size = chain.swapchain->getSize();
    const ExtendedRangePass::Target target{.view = chain.backBufferViews[chain.backBufferIndex], .source = source, .width = static_cast<UINT>(size.width), .height = static_cast<UINT>(size.height), .whiteScale = chain.swapchain->getWhiteScale()};
    extendedPass->draw(*commands.Get(), target);

    const std::array<D3D12_RESOURCE_BARRIER, 2> toRest{makeTransition(chain.extendedColor.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET), makeTransition(&backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT)};
    commands->ResourceBarrier(static_cast<UINT>(toRest.size()), toRest.data());

    bound.pipeline = 0;
    bound.state = nullptr;
    bound.signature = nullptr;
    bound.topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    bound.tablesSet = {};
    bound.tableCounts = {};
}

void Device::allocateChainViews(SurfaceChain& chain) {
    for (D3D12_CPU_DESCRIPTOR_HANDLE& view : chain.backBufferViews) {
        view = targetViews->allocate();
    }

    chain.multisampleView = targetViews->allocate();
    chain.extendedView = targetViews->allocate();
    chain.extendedSource = textureViews->allocate();
    chain.depthView = depthViews->allocate();
}

// A surface of a lost device stays without a swapchain until the platform adds it to the device that replaces the lost one.
void Device::openChain(SurfaceChain& chain) try {
    if (isLost()) {
        return;
    }

    allocateChainViews(chain);
    const Surface& target = *chain.surface;
    if (target.size.width > 0 && target.size.height > 0) {
        chain.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *queue.Get(), target, extendedRange);
        makeSwapchainTargets(chain);
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

Device::SurfaceChain* Device::findChain(int number) const noexcept {
    if (number < 0 || static_cast<std::size_t>(number) >= chains.size()) {
        return nullptr;
    }

    return chains[static_cast<std::size_t>(number)].get();
}

Device::SurfaceChain& Device::requireChain(int number) const {
    return SurfaceRules::require(findChain(number));
}

Device::SurfaceChain& Device::requireAddedChain(int number) const {
    return SurfaceRules::require(number == 0 ? nullptr : findChain(number));
}

bool Device::prepareSwapchain(SurfaceChain& chain) {
    if (!chain.surface || chain.surface->size.width <= 0 || chain.surface->size.height <= 0 || lost) {
        return false;
    }

    if (chain.swapchain == nullptr) {
        chain.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *queue.Get(), *chain.surface, extendedRange);
        makeSwapchainTargets(chain);
        return true;
    }

    // A new size applies from the first pass of a frame into the swapchain, so the passes of one frame draw into the same buffers.
    if (chain.presentPending || chain.swapchain->getSize() == chain.surface->size) {
        return true;
    }

    // The buffers resize only once the GPU let go of them and the device holds no reference to them.
    waitIdle();
    releaseSwapchainTargets(chain);
    HResult::check(chain.swapchain->resize(chain.surface->size), "resize the swapchain");
    makeSwapchainTargets(chain);
    return true;
}

void Device::makeSwapchainTargets(SurfaceChain& chain) {
    for (UINT index = 0; index < direct3d::Swapchain::kBufferCount; ++index) {
        HResult::check(chain.swapchain->get().GetBuffer(index, IID_PPV_ARGS(chain.backBuffers[index].GetAddressOf())), "reach a buffer of the swapchain");
        device->CreateRenderTargetView(chain.backBuffers[index].Get(), nullptr, chain.backBufferViews[index]);
        chain.backBuffers[index]->SetName(L"haylen-swapchain");
    }

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = static_cast<UINT64>(chain.swapchain->getSize().width);
    desc.Height = static_cast<UINT>(chain.swapchain->getSize().height);
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    const D3D12_HEAP_PROPERTIES heap = StateDescriptions::makeHeap(D3D12_HEAP_TYPE_DEFAULT);

    // A swapchain of extended range shows the image that its passes draw into, or that their samples resolve into, through the pass of extended range.
    if (extendedRange) {
        desc.Format = direct3d::ExtendedRange::kColor;
        desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        HResult::check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(chain.extendedColor.GetAddressOf())), "create the color of extended range of the swapchain");
        device->CreateRenderTargetView(chain.extendedColor.Get(), nullptr, chain.extendedView);
        device->CreateShaderResourceView(chain.extendedColor.Get(), nullptr, chain.extendedSource);
        chain.extendedColor->SetName(L"haylen-swapchain-extended");
    }

    // Flip model swapchains hold one sample, so a multisampled window draws into a texture of its own that resolves into the swapchain when the frame is presented.
    desc.SampleDesc.Count = static_cast<UINT>(pipelineSampleCount);
    if (desc.SampleDesc.Count > 1) {
        desc.Format = swapchainColor;
        desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        HResult::check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(chain.multisampleColor.GetAddressOf())), "create the multisampled color of the swapchain");
        device->CreateRenderTargetView(chain.multisampleColor.Get(), nullptr, chain.multisampleView);
        chain.multisampleColor->SetName(L"haylen-swapchain-color");
    }

    desc.Format = Formats::getDepthFormat(Formats::kSwapchainDepthFormat);
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
    HResult::check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_DEPTH_WRITE, nullptr, IID_PPV_ARGS(chain.depth.GetAddressOf())), "create the depth and stencil of the swapchain");
    device->CreateDepthStencilView(chain.depth.Get(), nullptr, chain.depthView);
    chain.depth->SetName(L"haylen-swapchain-depth");
}

void Device::releaseSwapchainTargets(SurfaceChain& chain) {
    for (ComPtr<ID3D12Resource>& buffer : chain.backBuffers) {
        buffer.Reset();
    }

    chain.multisampleColor.Reset();
    chain.extendedColor.Reset();
    chain.depth.Reset();
}

void Device::setViewportAndScissor(int width, int height) {
    const D3D12_VIEWPORT viewport{.TopLeftX = 0.0F, .TopLeftY = 0.0F, .Width = static_cast<float>(width), .Height = static_cast<float>(height), .MinDepth = 0.0F, .MaxDepth = 1.0F};
    const D3D12_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};
    commands->RSSetViewports(1, &viewport);
    commands->RSSetScissorRects(1, &scissor);
}

// The rules check the pass before the device records anything, and a pass whose recording fails closes again, so it leaves no pass open. The surfaces beyond the window draw with the samples of the window.
void Device::beginPass(const PassDesc& desc) try {
    landPipelines();
    if (isLost()) {
        return;
    }

    const std::optional<int> samples = findChain(desc.surface) != nullptr ? std::optional<int>(pipelineSampleCount) : std::nullopt;
    const PassRules::Extent extent = rules.beginPass(desc, capabilities, samples, [this](Image image) { return findImage(image); });
    try {
        recordPass(desc, extent);
    } catch (...) {
        rules.abandonPass();
        throw;
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

const ImageRules::Description* Device::findImage(Image image) const noexcept {
    const ImageRecord* record = images.find(image.id);
    return record == nullptr ? nullptr : &record->description;
}

// The label of a pass names the commands inside its render pass.
void Device::recordPass(const PassDesc& desc, const PassRules::Extent& extent) {
    openFrame();
    pass.depthResolution = {};
    pass.endBarrierCount = 0;

    // The ranges of the tables promise that what their descriptors point to stays as it is while a table is set, and a pass may draw into an image that a table of an earlier pass still points to, so each pass sets its tables again.
    bound.tablesSet = {};

    // The list keeps the blend factor and the stencil reference of the pass before it.
    blendColor = {};
    stencilReference = 0;
    commands->OMSetBlendFactor(blendColor.data());
    commands->OMSetStencilRef(stencilReference);

    if (desc.colors.empty() && !desc.depthStencil) {
        beginSwapchainPass(desc);
    } else {
        beginOffscreenPass(desc, extent);
    }

    pass.labeled = !desc.label.empty();
    if (pass.labeled) {
        beginMarker(desc.label);
    }
}

void Device::beginSwapchainPass(const PassDesc& desc) {
    SurfaceChain& chain = requireChain(desc.surface);
    skipping = !prepareSwapchain(chain);
    if (skipping) {
        return;
    }

    // The first pass of the frame into the swapchain takes the buffer that DXGI hands out next, and the frame presents it.
    if (!chain.presentPending) {
        chain.presentPending = true;
        chain.backBufferIndex = chain.swapchain->get().GetCurrentBackBufferIndex();
        if (chain.multisampleColor == nullptr && chain.extendedColor == nullptr) {
            const D3D12_RESOURCE_BARRIER barrier = makeTransition(chain.backBuffers[chain.backBufferIndex].Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
            commands->ResourceBarrier(1, &barrier);
        }
    }

    const D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE begin = desc.load == Load::Clear ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR : (desc.load == Load::Keep ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD);
    D3D12_RENDER_PASS_RENDER_TARGET_DESC color{};
    const D3D12_CPU_DESCRIPTOR_HANDLE drawn = chain.extendedColor != nullptr ? chain.extendedView : chain.backBufferViews[chain.backBufferIndex];
    color.cpuDescriptor = chain.multisampleColor != nullptr ? chain.multisampleView : drawn;
    color.BeginningAccess.Type = begin;
    color.BeginningAccess.Clear.ClearValue = {.Format = swapchainColor, .Color = {desc.clear.r, desc.clear.g, desc.clear.b, desc.clear.a}};
    color.EndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE;

    D3D12_RENDER_PASS_DEPTH_STENCIL_DESC depth{};
    depth.cpuDescriptor = chain.depthView;
    depth.DepthBeginningAccess.Type = begin;
    depth.StencilBeginningAccess.Type = begin;
    const DXGI_FORMAT depthFormat = Formats::getDepthFormat(Formats::kSwapchainDepthFormat);
    depth.DepthBeginningAccess.Clear.ClearValue = {.Format = depthFormat, .DepthStencil = {.Depth = desc.clearDepth, .Stencil = desc.clearStencil}};
    depth.StencilBeginningAccess.Clear.ClearValue = depth.DepthBeginningAccess.Clear.ClearValue;
    depth.DepthEndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE;
    depth.StencilEndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE;

    timer->beginPass(*commands.Get(), frameIndex, desc.label, false);
    commands->BeginRenderPass(1, &color, &depth, D3D12_RENDER_PASS_FLAG_NONE);
    pass.width = chain.swapchain->getSize().width;
    pass.height = chain.swapchain->getSize().height;
    pass.native = {.target = color.cpuDescriptor.ptr, .colorFormat = static_cast<std::uint32_t>(swapchainColor), .depthFormat = static_cast<std::uint32_t>(depthFormat), .samples = pipelineSampleCount};
    setViewportAndScissor(pass.width, pass.height);
}

// A pass of two views draws into two layers of each attachment, which one view of the image spans. The subresources that the pass draws and resolves into leave the state that shaders read for the pass, the two planes of a depth stencil image with a stencil each, and the barriers that bring them back wait for its end, so its draws sample the other mip levels and layers of the same images. A multisampled color resolves as its render pass ends, which tile GPUs do without writing the samples back to memory, and a multisampled depth that resolves keeps its samples past the render pass for `resolveDepth`, whatever its store says.
void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    std::array<D3D12_RESOURCE_BARRIER, kMaxPassBarriers> barriers{};
    UINT barrierCount = 0;
    std::array<D3D12_RENDER_PASS_RENDER_TARGET_DESC, kMaxColorTargets> colors{};

    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorAttachment& attachment = desc.colors[index];
        ImageRecord& image = images.get(attachment.image.id);
        const ImageRules::Description& target = image.description;
        const UINT subresource = getSubresource(image, attachment.mipLevel, attachment.layer);
        for (int view = 0; view < desc.views; ++view) {
            const UINT drawn = getSubresource(image, attachment.mipLevel, attachment.layer + view);
            addTransition(barriers, barrierCount, image.resource.Get(), image.home, D3D12_RESOURCE_STATE_RENDER_TARGET, drawn);
            addTransition(pass.endBarriers, pass.endBarrierCount, image.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, image.home, drawn);
        }

        D3D12_RENDER_PASS_RENDER_TARGET_DESC& color = colors[index];
        color.cpuDescriptor = getAttachment(image, attachment.mipLevel, attachment.layer, desc.views);
        color.BeginningAccess.Type = attachment.load == Load::Clear ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR : (attachment.load == Load::Keep ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD);
        color.BeginningAccess.Clear.ClearValue = {.Format = Formats::getViewFormat(target.format), .Color = {attachment.clear.r, attachment.clear.g, attachment.clear.b, attachment.clear.a}};
        color.EndingAccess.Type = attachment.store == Store::Store ? D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_DISCARD;

        if (!attachment.resolve.isValid()) {
            continue;
        }

        const ImageRecord& resolve = images.get(attachment.resolve.id);
        const UINT resolved = getSubresource(resolve, attachment.resolveMipLevel, attachment.resolveLayer);
        addTransition(barriers, barrierCount, resolve.resource.Get(), resolve.home, D3D12_RESOURCE_STATE_RESOLVE_DEST, resolved);
        addTransition(pass.endBarriers, pass.endBarrierCount, resolve.resource.Get(), D3D12_RESOURCE_STATE_RESOLVE_DEST, resolve.home, resolved);
        // An empty source rectangle resolves the whole subresource, the only resolve that GPUs without programmable sample positions take.
        pass.resolves[index] = {.SrcSubresource = subresource, .DstSubresource = resolved, .DstX = 0, .DstY = 0, .SrcRect = {.left = 0, .top = 0, .right = 0, .bottom = 0}};
        color.EndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_RESOLVE;
        color.EndingAccess.Resolve = {.pSrcResource = image.resource.Get(), .pDstResource = resolve.resource.Get(), .SubresourceCount = 1, .pSubresourceParameters = &pass.resolves[index], .Format = Formats::getViewFormat(target.format), .ResolveMode = D3D12_RESOLVE_MODE_AVERAGE, .PreserveResolveSource = attachment.store == Store::Store ? TRUE : FALSE};
    }

    D3D12_RENDER_PASS_DEPTH_STENCIL_DESC depth{};
    if (desc.depthStencil) {
        const DepthStencilAttachment& attachment = *desc.depthStencil;
        ImageRecord& image = images.get(attachment.image.id);
        const ImageRules::Description& target = image.description;
        const bool stencil = ImageInfo::hasStencil(target.format);
        const bool resolves = attachment.resolve.isValid();
        const D3D12_RESOURCE_STATES ended = resolves ? D3D12_RESOURCE_STATE_RESOLVE_SOURCE : D3D12_RESOURCE_STATE_DEPTH_WRITE;
        for (int view = 0; view < desc.views; ++view) {
            for (UINT plane = 0; plane < (stencil ? 2U : 1U); ++plane) {
                const UINT drawn = getSubresource(image, attachment.mipLevel, attachment.layer + view, plane);
                addTransition(barriers, barrierCount, image.resource.Get(), image.home, D3D12_RESOURCE_STATE_DEPTH_WRITE, drawn);
                addTransition(pass.endBarriers, pass.endBarrierCount, image.resource.Get(), ended, image.home, drawn);
            }
        }

        const auto access = [](Load load) { return load == Load::Clear ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR : (load == Load::Keep ? D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD); };
        const auto ending = [](Store store) { return store == Store::Store ? D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE : D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_DISCARD; };
        const D3D12_CLEAR_VALUE clear{.Format = Formats::getDepthFormat(target.format), .DepthStencil = {.Depth = attachment.clearDepth, .Stencil = attachment.clearStencil}};
        depth.cpuDescriptor = getAttachment(image, attachment.mipLevel, attachment.layer, desc.views);
        depth.DepthBeginningAccess.Type = access(attachment.depthLoad);
        depth.DepthBeginningAccess.Clear.ClearValue = clear;
        depth.DepthEndingAccess.Type = resolves ? D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE : ending(attachment.depthStore);
        depth.StencilBeginningAccess.Type = stencil ? access(attachment.stencilLoad) : D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_NO_ACCESS;
        depth.StencilBeginningAccess.Clear.ClearValue = clear;
        depth.StencilEndingAccess.Type = stencil ? ending(attachment.stencilStore) : D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_NO_ACCESS;

        // The rules let only a depth format without stencil resolve, by the smallest or the largest of its samples, so the depth plane alone resolves, through the format that samples the typeless images.
        if (resolves) {
            const ImageRecord& resolve = images.get(attachment.resolve.id);
            const UINT resolved = getSubresource(resolve, attachment.resolveMipLevel, attachment.resolveLayer);
            addTransition(pass.endBarriers, pass.endBarrierCount, resolve.resource.Get(), D3D12_RESOURCE_STATE_RESOLVE_DEST, resolve.home, resolved);
            const UINT samples = getSubresource(target, attachment.mipLevel, attachment.layer);
            const D3D12_RESOLVE_MODE mode = attachment.resolveMode == DepthResolve::Max ? D3D12_RESOLVE_MODE_MAX : D3D12_RESOLVE_MODE_MIN;
            pass.depthResolution = {.samples = image.resource.Get(), .samplesSubresource = samples, .image = resolve.resource.Get(), .subresource = resolved, .home = resolve.home, .format = Formats::getViewFormat(target.format), .mode = mode};
        }
    }

    if (barrierCount > 0) {
        commands->ResourceBarrier(barrierCount, barriers.data());
    }

    if (desc.shadingRates.isValid()) {
        pass.shadingRates = images.get(desc.shadingRates.id).resource.Get();
        shadingCommands->RSSetShadingRateImage(pass.shadingRates);
    }

    timer->beginPass(*commands.Get(), frameIndex, desc.label, false);
    commands->BeginRenderPass(static_cast<UINT>(desc.colors.size()), colors.data(), desc.depthStencil ? &depth : nullptr, D3D12_RENDER_PASS_FLAG_NONE);
    pass.width = extent.width;
    pass.height = extent.height;
    pass.native = {};
    if (!desc.colors.empty()) {
        const ImageRules::Description& first = images.get(desc.colors.front().image.id).description;
        pass.native.target = colors.front().cpuDescriptor.ptr;
        pass.native.colorFormat = static_cast<std::uint32_t>(Formats::getViewFormat(first.format));
        pass.native.samples = first.sampleCount;
    }

    if (desc.depthStencil) {
        const ImageRules::Description& depthImage = images.get(desc.depthStencil->image.id).description;
        pass.native.depthFormat = static_cast<std::uint32_t>(Formats::getDepthFormat(depthImage.format));
        pass.native.samples = depthImage.sampleCount;
    }

    setViewportAndScissor(extent.width, extent.height);
}

// Direct3D 12 resolves a depth through `ResolveSubresourceRegion`, which runs outside render passes, so the depth resolves once the render pass ended, from the samples that it kept, and the end barriers of the pass return both images to their states.
void Device::resolveDepth() {
    const DepthResolution& resolution = pass.depthResolution;
    const D3D12_RESOURCE_BARRIER source = makeTransition(resolution.samples, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, resolution.samplesSubresource);
    const D3D12_RESOURCE_BARRIER destination = makeTransition(resolution.image, resolution.home, D3D12_RESOURCE_STATE_RESOLVE_DEST, resolution.subresource);
    const std::array<D3D12_RESOURCE_BARRIER, 2> toResolve{source, destination};
    commands->ResourceBarrier(static_cast<UINT>(toResolve.size()), toResolve.data());
    commands->ResolveSubresourceRegion(resolution.image, resolution.subresource, 0, 0, resolution.samples, resolution.samplesSubresource, nullptr, resolution.format, resolution.mode);
}

D3D12_CPU_DESCRIPTOR_HANDLE Device::getAttachment(ImageRecord& image, int mipLevel, int layer, int layers) {
    for (const Attachment& attachment : image.attachments) {
        if (attachment.mipLevel == mipLevel && attachment.layer == layer && attachment.layers == layers) {
            return attachment.handle;
        }
    }

    const auto mip = static_cast<UINT>(mipLevel);
    const auto slice = static_cast<UINT>(layer);
    const auto slices = static_cast<UINT>(layers);
    const ImageRules::Description& description = image.description;
    const bool multisampled = description.sampleCount > 1;

    // A depth stencil view of an array, a cube or a cube array writes one of its layers or faces at a mip level, or one for each view of the pass.
    if (description.kind == ImageKind::DepthStencil) {
        D3D12_DEPTH_STENCIL_VIEW_DESC view{};
        view.Format = Formats::getDepthFormat(description.format);
        if (description.type == TextureType::Flat) {
            view.ViewDimension = multisampled ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D;
            view.Texture2D.MipSlice = mip;
        } else {
            view.ViewDimension = multisampled ? D3D12_DSV_DIMENSION_TEXTURE2DMSARRAY : D3D12_DSV_DIMENSION_TEXTURE2DARRAY;
            if (multisampled) {
                view.Texture2DMSArray = {.FirstArraySlice = slice, .ArraySize = 1};
            } else {
                view.Texture2DArray = {.MipSlice = mip, .FirstArraySlice = slice, .ArraySize = slices};
            }
        }

        const D3D12_CPU_DESCRIPTOR_HANDLE handle = depthViews->allocate();
        device->CreateDepthStencilView(image.resource.Get(), &view, handle);
        return image.attachments.emplace_back(Attachment{.mipLevel = mipLevel, .layer = layer, .layers = layers, .handle = handle}).handle;
    }

    D3D12_RENDER_TARGET_VIEW_DESC view{};
    view.Format = Formats::getViewFormat(description.format);
    switch (description.type) {
    case TextureType::Flat:
        view.ViewDimension = multisampled ? D3D12_RTV_DIMENSION_TEXTURE2DMS : D3D12_RTV_DIMENSION_TEXTURE2D;
        view.Texture2D.MipSlice = mip;
        break;
    case TextureType::Array:
    case TextureType::Cube:
    case TextureType::CubeArray:
        view.ViewDimension = multisampled ? D3D12_RTV_DIMENSION_TEXTURE2DMSARRAY : D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
        if (multisampled) {
            view.Texture2DMSArray = {.FirstArraySlice = slice, .ArraySize = 1};
        } else {
            view.Texture2DArray = {.MipSlice = mip, .FirstArraySlice = slice, .ArraySize = slices, .PlaneSlice = 0};
        }

        break;
    case TextureType::Volume:
        view.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE3D;
        view.Texture3D = {.MipSlice = mip, .FirstWSlice = slice, .WSize = 1};
        break;
    }

    const D3D12_CPU_DESCRIPTOR_HANDLE handle = targetViews->allocate();
    device->CreateRenderTargetView(image.resource.Get(), &view, handle);
    return image.attachments.emplace_back(Attachment{.mipLevel = mipLevel, .layer = layer, .layers = layers, .handle = handle}).handle;
}

void Device::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (skipping) {
        return;
    }

    const D3D12_VIEWPORT viewport{.TopLeftX = pixels.x, .TopLeftY = pixels.y, .Width = pixels.width, .Height = pixels.height, .MinDepth = 0.0F, .MaxDepth = 1.0F};
    commands->RSSetViewports(1, &viewport);
}

void Device::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (skipping) {
        return;
    }

    const D3D12_RECT scissor{.left = std::lround(pixels.x), .top = std::lround(pixels.y), .right = std::lround(pixels.x + pixels.width), .bottom = std::lround(pixels.y + pixels.height)};
    commands->RSSetScissorRects(1, &scissor);
}

// A new root signature drops every root argument, so the tables are set again for the next draw.
void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    rules.requirePass();
    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyPipeline(pipeline, record.description);
    if (bundles.record(pipeline)) {
        return;
    }

    if (skipping) {
        return;
    }

    if (pass.shadingRates != nullptr && pass.coarseShading != record.description.coarseShading) {
        setCoarseShading(record.description.coarseShading);
    }

    if (bound.pipeline == pipeline.id) {
        return;
    }

    bound.pipeline = pipeline.id;
    bound.indexed = record.indexFormat != DXGI_FORMAT_UNKNOWN;

    if (bound.state != record.state.Get()) {
        bound.state = record.state.Get();
        commands->SetPipelineState(bound.state);
    }

    if (bound.signature != record.layout.signature.Get()) {
        bound.signature = record.layout.signature.Get();
        commands->SetGraphicsRootSignature(bound.signature);
        bound.tablesSet = {};
        bound.tableCounts = {};
    }

    if (bound.topology != record.topology) {
        bound.topology = record.topology;
        commands->IASetPrimitiveTopology(bound.topology);
    }
}

void Device::applyBindings(const Bindings& bindings) try {
    if (isLost()) {
        return;
    }

    rules.applyBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    if (bundles.record(bindings)) {
        return;
    }

    if (skipping) {
        return;
    }

    const PipelineRecord& pipeline = pipelines.get(bound.pipeline);
    const auto bufferCount = static_cast<UINT>(pipeline.description.bufferCount);
    bound.promotionCount = 0;

    std::array<D3D12_VERTEX_BUFFER_VIEW, kMaxVertexBuffers> views{};
    for (std::size_t index = 0; index < bufferCount; ++index) {
        const BufferRecord& buffer = buffers.get(bindings.vertexBuffers[index].id);
        const auto offset = static_cast<std::size_t>(bindings.vertexOffsets[index]);
        views[index] = {.BufferLocation = buffer.address + offset, .SizeInBytes = static_cast<UINT>(buffer.description.size - offset), .StrideInBytes = pipeline.strides[index]};
        notePromotion(buffer, bindings.vertexBuffers[index].id, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    }

    if (bufferCount != bound.vertexBufferCount || std::memcmp(views.data(), bound.vertexBuffers.data(), sizeof(D3D12_VERTEX_BUFFER_VIEW) * bufferCount) != 0) {
        commands->IASetVertexBuffers(0, bufferCount, views.data());
        bound.vertexBuffers = views;
        bound.vertexBufferCount = bufferCount;
    }

    if (pipeline.indexFormat != DXGI_FORMAT_UNKNOWN) {
        const BufferRecord& buffer = buffers.get(bindings.indexBuffer.id);
        const auto offset = static_cast<std::size_t>(bindings.indexOffset);
        const D3D12_INDEX_BUFFER_VIEW view{.BufferLocation = buffer.address + offset, .SizeInBytes = static_cast<UINT>(buffer.description.size - offset), .Format = pipeline.indexFormat};
        notePromotion(buffer, bindings.indexBuffer.id, D3D12_RESOURCE_STATE_INDEX_BUFFER);
        if (std::memcmp(&view, &bound.indexBuffer, sizeof(view)) != 0) {
            commands->IASetIndexBuffer(&view);
            bound.indexBuffer = view;
        }
    }

    bindUniformBuffers(pipeline, bindings);
    bindStorageBuffers(pipeline, bindings);

    applyConversions(pipeline, bindings.textures);
    // A heap that runs out of room is replaced, which drops every table that the list set in its heaps, so the tables go into the new heaps again, and a new heap always has room for the tables of one draw.
    for (DescriptorRing* full = applyTables(pipeline.layout, pipeline.frames, bindings.textures, bindings.samplers, {}); full != nullptr; full = applyTables(pipeline.layout, pipeline.frames, bindings.textures, bindings.samplers, {})) {
        retire(full->grow());
        setHeaps();
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

const BufferRules::Description* Device::findBuffer(Buffer buffer) const noexcept {
    const BufferRecord* record = buffers.find(buffer.id);
    return record == nullptr ? nullptr : &record->description;
}

const SamplerRules::Description* Device::findSampler(Sampler sampler) const noexcept {
    const SamplerRecord* record = samplers.find(sampler.id);
    return record == nullptr ? nullptr : &record->description;
}

// A block reads the range of the uniform buffer that the bindings name at its slot, which `applyUniforms` never fed since the pipeline, through a root constant buffer view at the address of the range.
void Device::bindUniformBuffers(const PipelineRecord& pipeline, const Bindings& bindings) {
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const int parameter = pipeline.layout.blockParameters[slot];
        const BufferRange& range = bindings.uniformBuffers[slot];
        if (parameter < 0 || !range.buffer.isValid()) {
            continue;
        }

        const BufferRecord& buffer = buffers.get(range.buffer.id);
        commands->SetGraphicsRootConstantBufferView(static_cast<UINT>(parameter), buffer.address + range.offset);
        notePromotion(buffer, range.buffer.id, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    }
}

// A storage buffer reads its raw buffer whole through a root shader resource view at its address.
void Device::bindStorageBuffers(const PipelineRecord& pipeline, const Bindings& bindings) {
    for (std::size_t slot = 0; slot < kMaxStorageBuffers; ++slot) {
        const int parameter = pipeline.layout.storageParameters[slot];
        if (parameter < 0) {
            continue;
        }

        const Buffer buffer = bindings.storageBuffers[slot];
        const BufferRecord& record = buffers.get(buffer.id);
        commands->SetGraphicsRootShaderResourceView(static_cast<UINT>(parameter), record.address);
        notePromotion(record, buffer.id, kShaderResource);
    }
}

// Only the buffers that the list of the passes writes need the states that the draws promote them to, which the next write starts from.
void Device::notePromotion(const BufferRecord& record, std::uint64_t id, D3D12_RESOURCE_STATES state) noexcept {
    if (!isWrittenBetweenPasses(record.description)) {
        return;
    }

    bound.promotions[bound.promotionCount++] = {.buffer = id, .state = state};
    bound.promoted = false;
}

// A draw promotes the buffers that it reads from the common state, and a buffer that a write of the list left in its read states keeps them, so the state of each buffer joins what the draw reads. A buffer destroyed since the bindings needs no state, since nothing writes it again.
void Device::promoteBound() noexcept {
    if (bound.promoted) {
        return;
    }

    bound.promoted = true;
    for (UINT index = 0; index < bound.promotionCount; ++index) {
        const Promotion& promotion = bound.promotions[index];
        BufferRecord* record = buffers.find(promotion.buffer);
        if (record != nullptr) {
            setListState(*record, getListState(*record) | promotion.state);
        }
    }
}

// The tables of the textures and the samplers of each stage of the program, and of the mip levels of storage images that a compute program writes.
DescriptorRing* Device::applyTables(const RootSignatures::Layout& layout, std::span<const FrameSlot> videoFrames, std::span<const Image> textures, std::span<const Sampler> boundSamplers, std::span<const StorageImage> storageImages) {
    std::array<D3D12_CPU_DESCRIPTOR_HANDLE, DescriptorRing::kMaxTable> handles{};
    for (std::size_t stage = 0; stage < RootSignatures::kStages; ++stage) {
        const RootSignatures::Table& texturesOfStage = layout.textures[stage];
        for (std::size_t index = 0; index < texturesOfStage.slots.size(); ++index) {
            handles[index] = getTextureView(textures, videoFrames, static_cast<std::size_t>(texturesOfStage.slots[index]));
        }

        if (texturesOfStage.parameter >= 0 && !applyTable(stage, texturesOfStage.parameter, std::span(handles).first(texturesOfStage.slots.size()))) {
            return textureTables.get();
        }

        const RootSignatures::Table& samplersOfStage = layout.samplers[stage];
        for (std::size_t index = 0; index < samplersOfStage.slots.size(); ++index) {
            handles[index] = samplers.get(boundSamplers[static_cast<std::size_t>(samplersOfStage.slots[index])].id).handle;
        }

        if (samplersOfStage.parameter >= 0 && !applyTable(RootSignatures::kStages + stage, samplersOfStage.parameter, std::span(handles).first(samplersOfStage.slots.size()))) {
            return samplerTables.get();
        }
    }

    const RootSignatures::Table& storage = layout.storageImages;
    for (std::size_t index = 0; index < storage.slots.size(); ++index) {
        const StorageImage& level = storageImages[static_cast<std::size_t>(storage.slots[index])];
        handles[index] = getStorageView(images.get(level.image.id), level.mipLevel);
    }

    if (storage.parameter >= 0 && !applyTable(kStorageImageTable, storage.parameter, std::span(handles).first(storage.slots.size()))) {
        return textureTables.get();
    }

    return nullptr;
}

// The slot of the chroma of a stream frame reads the chroma of a frame of video, or the one plane of any other image, at the slot of the frame.
D3D12_CPU_DESCRIPTOR_HANDLE Device::getTextureView(std::span<const Image> textures, std::span<const FrameSlot> videoFrames, std::size_t slot) const {
    const auto frame = std::ranges::find(videoFrames, static_cast<int>(slot), &FrameSlot::chroma);
    if (frame == videoFrames.end()) {
        return images.get(textures[slot].id).view;
    }

    const ImageRecord& image = images.get(textures[static_cast<std::size_t>(frame->texture)].id);
    return image.chromaView.ptr != 0 ? image.chromaView : image.view;
}

// The conversion block of each stream frame reads the conversion of the image at the slot of the frame, which samples it in colors.
void Device::applyConversions(const PipelineRecord& pipeline, std::span<const Image> textures) {
    for (const FrameSlot& frame : pipeline.frames) {
        const ImageRecord& image = images.get(textures[static_cast<std::size_t>(frame.texture)].id);
        const FrameConversion::Block conversion = FrameConversion::make(image.description);
        writeBlock(pipeline, frame.conversion, std::span<const std::byte>(conversion.data(), frame.size));
    }
}

bool Device::applyTable(std::size_t table, int parameter, std::span<const D3D12_CPU_DESCRIPTOR_HANDLE> handles) {
    const bool same = bound.tablesSet[table] && bound.tableCounts[table] == handles.size() && std::ranges::equal(handles, std::span(bound.tables[table]).first(handles.size()), {}, &D3D12_CPU_DESCRIPTOR_HANDLE::ptr, &D3D12_CPU_DESCRIPTOR_HANDLE::ptr);
    if (same) {
        return true;
    }

    const bool samplerTable = table >= RootSignatures::kStages && table < kStorageImageTable;
    DescriptorRing& ring = samplerTable ? *samplerTables : *textureTables;
    const std::optional<D3D12_GPU_DESCRIPTOR_HANDLE> written = ring.write(handles);
    if (!written) {
        return false;
    }

    if (isComputeTable(table)) {
        commands->SetComputeRootDescriptorTable(static_cast<UINT>(parameter), *written);
    } else {
        commands->SetGraphicsRootDescriptorTable(static_cast<UINT>(parameter), *written);
    }

    std::ranges::copy(handles, bound.tables[table].begin());
    bound.tableCounts[table] = static_cast<UINT>(handles.size());
    bound.tablesSet[table] = true;
    return true;
}

bool Device::isComputeTable(std::size_t table) noexcept {
    return table == kStorageImageTable || table % RootSignatures::kStages == RootSignatures::kComputeStage;
}

// A view writes every layer of a mip level of a flat image, an array or a volume.
D3D12_CPU_DESCRIPTOR_HANDLE Device::getStorageView(ImageRecord& image, int mipLevel) {
    D3D12_CPU_DESCRIPTOR_HANDLE& view = image.storageViews.at(static_cast<std::size_t>(mipLevel));
    if (view.ptr != 0) {
        return view;
    }

    const ImageRules::Description& description = image.description;
    const auto mip = static_cast<UINT>(mipLevel);
    D3D12_UNORDERED_ACCESS_VIEW_DESC made{};
    made.Format = Formats::getViewFormat(description.format);
    switch (description.type) {
    case TextureType::Flat:
        made.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        made.Texture2D = {.MipSlice = mip, .PlaneSlice = 0};
        break;
    case TextureType::Array:
    case TextureType::Cube:
    case TextureType::CubeArray:
        made.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2DARRAY;
        made.Texture2DArray = {.MipSlice = mip, .FirstArraySlice = 0, .ArraySize = static_cast<UINT>(description.layers), .PlaneSlice = 0};
        break;
    case TextureType::Volume:
        made.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
        made.Texture3D = {.MipSlice = mip, .FirstWSlice = 0, .WSize = std::numeric_limits<UINT>::max()};
        break;
    }

    view = textureViews->allocate();
    device->CreateUnorderedAccessView(image.resource.Get(), nullptr, &made, view);
    return view;
}

void Device::applyUniforms(int slot, std::span<const std::byte> data) try {
    if (isLost()) {
        return;
    }

    rules.applyUniforms(slot, data.size());
    if (skipping) {
        return;
    }

    writeBlock(pipelines.get(bound.pipeline), static_cast<std::size_t>(slot), data);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

void Device::writeBlock(const PipelineRecord& pipeline, std::size_t index, std::span<const std::byte> data) {
    const UploadMemory::Arena::Allocation staged = uploads->allocate(data.size(), kUniformAlignment);
    std::memcpy(staged.data, data.data(), data.size());
    commands->SetGraphicsRootConstantBufferView(static_cast<UINT>(pipeline.layout.blockParameters[index]), staged.memory->address + staged.offset);
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    stencilReference = value;
    if (frameOpen) {
        commands->OMSetStencilRef(stencilReference);
    }
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    blendColor = {value.r, value.g, value.b, value.a};
    if (frameOpen) {
        commands->OMSetBlendFactor(blendColor.data());
    }
}

void Device::draw(int first, int count, int instances) {
    if (isLost()) {
        return;
    }

    rules.draw(first, count, instances);
    if (bundles.record(RecordedBundles::Draw{.first = first, .count = count, .instances = instances})) {
        return;
    }

    if (skipping || count == 0 || instances == 0) {
        return;
    }

    promoteBound();

    if (bound.indexed) {
        commands->DrawIndexedInstanced(static_cast<UINT>(count), static_cast<UINT>(instances), static_cast<UINT>(first), 0, 0);
        return;
    }

    commands->DrawInstanced(static_cast<UINT>(count), static_cast<UINT>(instances), static_cast<UINT>(first), 0);
}

// One command runs every record through the command signature of its kind and stride, and reads its count from the count buffer when the draw names one.
void Device::drawIndirect(const IndirectDraws& indirect) try {
    if (isLost()) {
        return;
    }

    BufferRecord& arguments = buffers.get(indirect.arguments.id);
    BufferRecord* count = indirect.countBuffer.isValid() ? &buffers.get(indirect.countBuffer.id) : nullptr;
    rules.drawIndirect(indirect, arguments.description, count != nullptr ? &count->description : nullptr, capabilities);
    if (bundles.record(indirect)) {
        return;
    }

    if (skipping || indirect.count == 0) {
        return;
    }

    promoteBound();
    promoteArguments(arguments);
    const auto stride = static_cast<UINT>(BufferRules::getDrawStride(indirect, bound.indexed));
    ID3D12CommandSignature* signature = getDrawSignature(bound.indexed, stride);
    const UINT64 offset = arguments.range.offset + indirect.offset;
    if (count == nullptr) {
        commands->ExecuteIndirect(signature, static_cast<UINT>(indirect.count), arguments.resource.Get(), offset, nullptr, 0);
        return;
    }

    promoteArguments(*count);
    commands->ExecuteIndirect(signature, static_cast<UINT>(indirect.count), arguments.resource.Get(), offset, count->resource.Get(), count->range.offset + indirect.countOffset);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// A buffer that the list writes keeps the state of the arguments that an indirect draw promotes it to, as the draws promote the buffers of their bindings.
void Device::promoteArguments(BufferRecord& record) noexcept {
    if (isWrittenBetweenPasses(record.description)) {
        setListState(record, getListState(record) | D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    }
}

// The indirect draws of one kind and stride share a command signature, which the first of them makes.
ID3D12CommandSignature* Device::getDrawSignature(bool indexed, UINT stride) {
    for (const DrawSignature& known : drawSignatures) {
        if (known.indexed == indexed && known.stride == stride) {
            return known.signature.Get();
        }
    }

    D3D12_INDIRECT_ARGUMENT_DESC argument{};
    argument.Type = indexed ? D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED : D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
    const D3D12_COMMAND_SIGNATURE_DESC desc{.ByteStride = stride, .NumArgumentDescs = 1, .pArgumentDescs = &argument, .NodeMask = 0};
    Microsoft::WRL::ComPtr<ID3D12CommandSignature> signature;
    HResult::check(device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(signature.GetAddressOf())), "create the command signature of indirect draws");
    return drawSignatures.emplace_back(DrawSignature{.indexed = indexed, .stride = stride, .signature = std::move(signature)}).signature.Get();
}

void Device::endPass() {
    if (isLost()) {
        return;
    }

    rules.endPass();
    if (pass.labeled) {
        endMarker();
    }

    if (!skipping) {
        commands->EndRenderPass();

        // The rates of a pass never reach the passes after it.
        if (pass.shadingRates != nullptr) {
            setCoarseShading(false);
            shadingCommands->RSSetShadingRateImage(nullptr);
            pass.shadingRates = nullptr;
        }

        if (pass.depthResolution.samples != nullptr) {
            resolveDepth();
        }

        if (pass.endBarrierCount > 0) {
            commands->ResourceBarrier(pass.endBarrierCount, pass.endBarriers.data());
        }

        timer->endPass(*commands.Get(), frameIndex);
    }

    skipping = false;
}

void Device::beginOcclusionQuery(int index) {
    if (isLost()) {
        return;
    }

    // clang-format off
    const FrameRules::OcclusionQuery query = rules.beginOcclusionQuery(index, [this](QuerySet queries) {
        QuerySetRecord* record = querySets.find(queries.id);
        return record == nullptr ? nullptr : &record->results;
    });
    // clang-format on
    QuerySetRecord& record = querySets.get(query.queries.id);
    openQuery = {.heap = record.heap.Get(), .index = record.getQuery(frameIndex, static_cast<std::uint32_t>(index))};
    commands->BeginQuery(openQuery.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION, openQuery.index);
    record.results.run(frameIndex, index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(rules.endOcclusionQuery());
    commands->EndQuery(openQuery.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION, openQuery.index);
}

void Device::beginBundle(const BundleDesc& desc) {
    if (isLost()) {
        return;
    }

    rules.beginBundle(desc, capabilities);
    bundles.begin(desc.label);
}

gpu::Device::Bundle Device::endBundle() {
    if (isLost()) {
        return {};
    }

    const PipelineRules::Targets targets = rules.endBundle();
    return bundles.end(targets);
}

void Device::runBundle(Bundle bundle) {
    if (isLost()) {
        return;
    }

    const RecordedBundles::Bundle& recorded = bundles.get(bundle);
    rules.runBundle(recorded.targets, [this, &recorded] { RecordedBundles::replay(*this, recorded); });
}

// Each compute pass sets its tables again, as each pass does, and opens with no level of a storage image out of its rest and no buffer that a dispatch wrote.
void Device::beginComputePass(std::string_view label) try {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, capabilities);
    openFrame();
    pass = {};
    skipping = false;
    computeWrites.clear();
    unorderedWrites.clear();
    bound.tablesSet = {};
    bound.tableCounts = {};
    timer->beginPass(*commands.Get(), frameIndex, label, true);
    if (!label.empty()) {
        beginMarker(label);
        pass.labeled = true;
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The compute root signature and its arguments are apart from those of the draws, so a new one drops only the tables of compute.
void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyComputePipeline(pipeline, record.description);
    bound.pipeline = pipeline.id;
    if (bound.state != record.state.Get()) {
        bound.state = record.state.Get();
        commands->SetPipelineState(bound.state);
    }

    if (bound.computeSignature == record.layout.signature.Get()) {
        return;
    }

    bound.computeSignature = record.layout.signature.Get();
    commands->SetComputeRootSignature(bound.computeSignature);
    for (std::size_t table = 0; table < kTables; ++table) {
        if (isComputeTable(table)) {
            bound.tablesSet[table] = false;
            bound.tableCounts[table] = 0;
        }
    }
}

void Device::applyComputeBindings(const ComputeBindings& bindings) try {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    const PipelineRecord& pipeline = pipelines.get(bound.pipeline);
    pass.unorderedAccessCount = 0;
    bindComputeBuffers(pipeline, bindings);
    moveStorageLevels(pipeline, bindings);

    for (DescriptorRing* full = applyTables(pipeline.layout, {}, bindings.textures, bindings.samplers, bindings.storageImages); full != nullptr; full = applyTables(pipeline.layout, {}, bindings.textures, bindings.samplers, bindings.storageImages)) {
        retire(full->grow());
        setHeaps();
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// Each uniform block reads its range of a uniform buffer through a root constant buffer view, each storage buffer that the program reads its raw buffer through a root shader resource view and each one that it writes through a root unordered access view.
void Device::bindComputeBuffers(const PipelineRecord& pipeline, const ComputeBindings& bindings) {
    const RootSignatures::Layout& layout = pipeline.layout;
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const int parameter = layout.blockParameters[slot];
        if (parameter < 0) {
            continue;
        }

        const BufferRange& range = bindings.uniformBuffers[slot];
        BufferRecord& buffer = buffers.get(range.buffer.id);
        readInCompute(buffer, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
        commands->SetComputeRootConstantBufferView(static_cast<UINT>(parameter), buffer.address + range.offset);
    }

    for (std::size_t slot = 0; slot < kMaxStorageBuffers; ++slot) {
        const int parameter = layout.storageParameters[slot];
        if (parameter < 0) {
            continue;
        }

        const Buffer buffer = bindings.storageBuffers[slot];
        BufferRecord& record = buffers.get(buffer.id);
        if (layout.writable[slot]) {
            writeInCompute(record, buffer.id);
            addUnorderedAccess(record.resource.Get());
            commands->SetComputeRootUnorderedAccessView(static_cast<UINT>(parameter), record.address);
            continue;
        }

        readInCompute(record, kShaderResource);
        commands->SetComputeRootShaderResourceView(static_cast<UINT>(parameter), record.address);
    }
}

// A buffer that the list of the passes writes moves into what the dispatches read at once, through an explicit transition, since bindings that no dispatch follows promote nothing: a buffer that a dispatch of the pass wrote returns to its read states, and another one adds the state to those it holds. The other buffers promote from the common state, as for a draw.
void Device::readInCompute(BufferRecord& record, D3D12_RESOURCE_STATES state) {
    if (!isWrittenBetweenPasses(record.description)) {
        return;
    }

    const D3D12_RESOURCE_STATES current = getListState(record);
    const D3D12_RESOURCE_STATES wanted = current == D3D12_RESOURCE_STATE_UNORDERED_ACCESS ? record.readState : current | state;
    if (wanted == current) {
        return;
    }

    const D3D12_RESOURCE_BARRIER barrier = makeTransition(record.resource.Get(), current, wanted);
    commands->ResourceBarrier(1, &barrier);
    setListState(record, wanted);
    std::erase(unorderedWrites, record.resource.Get());
}

// A buffer that a dispatch writes, which is always dynamic, moves into the state of unordered access until the pass ends or a dispatch reads it.
void Device::writeInCompute(BufferRecord& record, std::uint64_t id) {
    const D3D12_RESOURCE_STATES current = getListState(record);
    if (current == D3D12_RESOURCE_STATE_UNORDERED_ACCESS) {
        return;
    }

    const D3D12_RESOURCE_BARRIER barrier = makeTransition(record.resource.Get(), current, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    commands->ResourceBarrier(1, &barrier);
    setListState(record, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    computeWrites.push_back(id);
}

// The levels that the earlier bindings of the pass wrote and these ones do not return to their rest, and the levels that these ones write move into the state of unordered access, so a dispatch samples a level that an earlier dispatch of the pass wrote.
void Device::moveStorageLevels(const PipelineRecord& pipeline, const ComputeBindings& bindings) {
    std::array<StorageImage, kMaxStorageImages> written{};
    UINT writtenCount = 0;
    for (const int slot : pipeline.layout.storageImages.slots) {
        written[writtenCount++] = bindings.storageImages[static_cast<std::size_t>(slot)];
    }

    const auto writtenLevels = std::span(written).first(writtenCount);
    const auto movedLevels = std::span(pass.storageLevels).first(pass.storageLevelCount);
    for (const StorageImage& level : movedLevels) {
        if (std::ranges::find(writtenLevels, level) == writtenLevels.end()) {
            returnStorageLevel(level);
        }
    }

    for (const StorageImage& level : writtenLevels) {
        const ImageRecord& image = images.get(level.image.id);
        addUnorderedAccess(image.resource.Get());
        if (std::ranges::find(movedLevels, level) == movedLevels.end()) {
            moveLevel(image, level.mipLevel, image.home, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }
    }

    pass.storageLevels = written;
    pass.storageLevelCount = writtenCount;
}

// An image destroyed since its level moved goes with its resource, so nothing moves it back.
void Device::returnStorageLevel(const StorageImage& level) {
    const ImageRecord* image = images.find(level.image.id);
    if (image != nullptr) {
        moveLevel(*image, level.mipLevel, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, image->home);
    }
}

void Device::addUnorderedAccess(ID3D12Resource* resource) noexcept {
    const auto added = std::span(pass.unorderedAccesses).first(pass.unorderedAccessCount);
    if (std::ranges::find(added, resource) == added.end()) {
        pass.unorderedAccesses[pass.unorderedAccessCount++] = resource;
    }
}

// A dispatch waits, through a barrier of unordered access on each resource, for the earlier dispatches of the pass that wrote what it writes, so dispatches that write different resources run side by side. What it reads that an earlier dispatch wrote left the state of unordered access through a transition, which already waits for the write.
void Device::orderDispatches() {
    std::array<D3D12_RESOURCE_BARRIER, kMaxStorageBuffers + kMaxStorageImages> barriers{};
    UINT barrierCount = 0;
    for (ID3D12Resource* resource : std::span(pass.unorderedAccesses).first(pass.unorderedAccessCount)) {
        if (std::ranges::find(unorderedWrites, resource) == unorderedWrites.end()) {
            unorderedWrites.push_back(resource);
            continue;
        }

        D3D12_RESOURCE_BARRIER& barrier = barriers[barrierCount++];
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        barrier.UAV.pResource = resource;
    }

    if (barrierCount > 0) {
        commands->ResourceBarrier(barrierCount, barriers.data());
    }
}

void Device::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    rules.dispatch(x, y, z, capabilities);
    if (x == 0 || y == 0 || z == 0) {
        return;
    }

    orderDispatches();
    commands->Dispatch(static_cast<UINT>(x), static_cast<UINT>(y), static_cast<UINT>(z));
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    BufferRecord& record = buffers.get(buffer.id);
    rules.dispatchIndirect(buffer, record.description, offset);
    readInCompute(record, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    orderDispatches();
    commands->ExecuteIndirect(dispatchSignature.Get(), 1, record.resource.Get(), record.range.offset + offset, nullptr, 0);
}

// The levels of storage images return to their rest and the buffers that the dispatches wrote to their read states, so the passes and copies after the pass read what the dispatches wrote.
void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    for (const StorageImage& level : std::span(pass.storageLevels).first(pass.storageLevelCount)) {
        returnStorageLevel(level);
    }

    pass.storageLevelCount = 0;
    for (const std::uint64_t id : computeWrites) {
        BufferRecord* record = buffers.find(id);
        if (record != nullptr && getListState(*record) == D3D12_RESOURCE_STATE_UNORDERED_ACCESS) {
            const D3D12_RESOURCE_BARRIER barrier = makeTransition(record->resource.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, record->readState);
            commands->ResourceBarrier(1, &barrier);
            setListState(*record, record->readState);
        }
    }

    computeWrites.clear();
    timer->endPass(*commands.Get(), frameIndex);
    if (pass.labeled) {
        endMarker();
    }
}

void Device::pushDebugGroup(std::string_view name) try {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    beginMarker(name);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    endMarker();
}

// The markers carry their names as plain text, the encoding that PIX and the other GPU debuggers read.
void Device::beginMarker(std::string_view name) {
    static constexpr UINT kAnsiText = 1;
    openFrame();
    markerText.assign(name);
    commands->BeginEvent(kAnsiText, markerText.c_str(), static_cast<UINT>(markerText.size() + 1));
}

void Device::endMarker() {
    if (frameOpen) {
        commands->EndEvent();
    }
}

// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() try {
    landPipelines();
    if (isLost()) {
        rules.abandonFrame();
        return;
    }

    rules.commit();

    openFrame();

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->presentPending) {
            continue;
        }

        // The samples resolve into the image of extended range, which rests as a render target, or into the buffer of the swapchain, which rests ready to present.
        ID3D12Resource* backBuffer = chain->backBuffers[chain->backBufferIndex].Get();
        const bool extended = chain->extendedColor != nullptr;
        if (chain->multisampleColor != nullptr) {
            ID3D12Resource* resolved = extended ? chain->extendedColor.Get() : backBuffer;
            const D3D12_RESOURCE_STATES resting = extended ? D3D12_RESOURCE_STATE_RENDER_TARGET : D3D12_RESOURCE_STATE_PRESENT;
            const std::array<D3D12_RESOURCE_BARRIER, 2> toResolve{makeTransition(chain->multisampleColor.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE), makeTransition(resolved, resting, D3D12_RESOURCE_STATE_RESOLVE_DEST)};
            commands->ResourceBarrier(static_cast<UINT>(toResolve.size()), toResolve.data());
            commands->ResolveSubresource(resolved, 0, chain->multisampleColor.Get(), 0, swapchainColor);
            const std::array<D3D12_RESOURCE_BARRIER, 2> toRest{makeTransition(chain->multisampleColor.Get(), D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET), makeTransition(resolved, D3D12_RESOURCE_STATE_RESOLVE_DEST, resting)};
            commands->ResourceBarrier(static_cast<UINT>(toRest.size()), toRest.data());
        } else if (!extended) {
            const D3D12_RESOURCE_BARRIER barrier = makeTransition(backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
            commands->ResourceBarrier(1, &barrier);
        }

        if (extended) {
            showExtendedRange(*chain, *backBuffer);
        }
    }

    resolveQueries();
    timer->end(*commands.Get(), frameIndex);

    // The transfer list runs before the passes, which read what it copied.
    if (transfersOpen) {
        submit(*transfers.Get());
    }

    submit(*commands.Get());

    // Every surface presents and the frame ends before a present that failed for another reason than a loss of the device throws.
    HRESULT failedPresent = S_OK;
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->presentPending) {
            continue;
        }

        chain->presentPending = false;
        const HRESULT result = chain->swapchain->present();
        chain->presented = SUCCEEDED(result);
        if (HResult::isDeviceLoss(result)) {
            loseDevice(result);
        } else if (FAILED(result) && SUCCEEDED(failedPresent)) {
            failedPresent = result;
        }
    }

    // A value that the queue never signals would hold every later wait, so the frames count only the values the queue took.
    const HRESULT signaled = queue->Signal(fence.Get(), fenceValue + 1);
    if (FAILED(signaled)) {
        loseDevice(signaled);
    } else {
        ++fenceValue;
    }

    frames[frameIndex].fence = fenceValue;
    textureTables->endFrame(fenceValue);
    samplerTables->endFrame(fenceValue);
    frameIndex = (frameIndex + 1) % kFramesInFlight;
    ++frameNumber;
    frameOpen = false;
    transfersOpen = false;

    const HRESULT removed = device->GetDeviceRemovedReason();
    if (FAILED(removed)) {
        loseDevice(removed);
    }

    drainMessages();
    HResult::check(failedPresent, "present the swapchain of a window");
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// Windows moves the child windows of native views through its window manager, which takes no part in the presents of DXGI, so the frame presents as always.
void Device::presentWithWindow() {}

// The age of the input is the one of the window, whose frames the input of the app reaches.
std::optional<double> Device::getInputAge() const noexcept {
    const std::unique_ptr<SurfaceChain>& window = chains.front();
    if (window == nullptr || !window->swapchain) {
        return std::nullopt;
    }

    return window->swapchain->getInputAge();
}

bool Device::paceWindow(int, std::function<void()>) {
    rules.requireNoPass();
    return false;
}

// Every surface that presented waits on its frame latency waitable object, so the platform reads the input of the next frame only once the displays took the frames before it, and the swapchains note that moment for the age of the input.
void Device::waitForDisplay() {
    rules.requireNoPass();

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !std::exchange(chain->presented, false) || lost) {
            continue;
        }

        chain->swapchain->waitForFrame();
    }

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr && chain->swapchain) {
            chain->swapchain->readStatistics();
            chain->swapchain->markInput();
        }
    }
}

// The device waits for its frames in flight on its fence as it opens a frame.
bool Device::canTakeFrame() const noexcept {
    return true;
}

// A list that fails to close holds commands that the GPU cannot run, so the device stops as lost instead of submitting it.
void Device::submit(ID3D12GraphicsCommandList& list) {
    const HRESULT closed = list.Close();
    if (FAILED(closed)) {
        loseDevice(closed);
        return;
    }

    ID3D12CommandList* submitted = &list;
    queue->ExecuteCommandLists(1, &submitted);
}

void Device::drainMessages() {
    if (messages != nullptr) {
        messages->drain<ID3D12InfoQueue, D3D12_MESSAGE>(*infoQueue.Get(), "Direct3D 12");
    }
}

void Device::resizeSurface(const Surface::Size& size) {
    rules.requireNoPass();
    SurfaceChain& window = *chains.front();
    if (window.surface) {
        window.surface->size = size;
    }
}

void Device::setVsync(bool value) {
    rules.requireNoPass();
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->surface) {
            continue;
        }

        chain->surface->vsync = value;
        if (chain->swapchain != nullptr) {
            chain->swapchain->setVsync(value);
        }
    }
}

void Device::detachSurface() {
    rules.releaseSurface(0);
    SurfaceChain& window = *chains.front();
    waitIdle();
    releaseSwapchainTargets(window);
    window.swapchain.reset();
    window.surface.reset();
}

// A window that comes back with another sample count makes the pipelines of the swapchain and the attachments of every surface beyond it again, which the GPU let go of as the window went.
void Device::attachSurface(const Surface& target) try {
    rules.requireNoPass();
    detachSurface();
    chains.front()->surface = target;

    const int samples = chooseSamples(target.sampleCount);
    if (samples == pipelineSampleCount) {
        return;
    }

    pipelineSampleCount = samples;
    rebuildSwapchainPipelines();

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr && chain->swapchain != nullptr) {
            releaseSwapchainTargets(*chain);
            makeSwapchainTargets(*chain);
        }
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

std::unique_ptr<gpu::Device::Readback> Device::readImage(Image image, int width, int height, ReadbackLayout layout) try {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRecord& record = images.get(image.id);
    rules.readImage(image, record.description);
    const ImageRules::Description& description = record.description;
    ImageRules::checkReadback(description, width, height);
    const auto rowBytes = static_cast<UINT>(ImageInfo::getRowBytes(description.format, width));
    const UINT pitch = (rowBytes + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) / D3D12_TEXTURE_DATA_PITCH_ALIGNMENT * D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
    ComPtr<ID3D12Resource> buffer = makeBufferResource(D3D12_HEAP_TYPE_READBACK, static_cast<UINT64>(pitch) * static_cast<UINT64>(height), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE, "haylen-readback");

    ID3D12GraphicsCommandList4& list = getTransferList();
    const D3D12_RESOURCE_BARRIER toCopy = makeTransition(record.resource.Get(), record.home, D3D12_RESOURCE_STATE_COPY_SOURCE, 0);
    list.ResourceBarrier(1, &toCopy);
    const D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{.Offset = 0, .Footprint = {.Format = Formats::getViewFormat(description.format), .Width = static_cast<UINT>(width), .Height = static_cast<UINT>(height), .Depth = 1, .RowPitch = pitch}};
    const D3D12_TEXTURE_COPY_LOCATION destination{.pResource = buffer.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = footprint};
    const D3D12_TEXTURE_COPY_LOCATION source{.pResource = record.resource.Get(), .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex = 0};
    const D3D12_BOX box{.left = 0, .top = 0, .front = 0, .right = static_cast<UINT>(width), .bottom = static_cast<UINT>(height), .back = 1};
    list.CopyTextureRegion(&destination, 0, 0, 0, &source, &box);
    const D3D12_RESOURCE_BARRIER toHome = makeTransition(record.resource.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, record.home, 0);
    list.ResourceBarrier(1, &toHome);

    // The copy runs with the frame that the next commit submits, which signals the next fence value, and the device keeps the buffer until that frame finished, so a readback that goes before it reads leaves the copy its buffer.
    retire(buffer);
    auto copy = std::make_unique<Staging>(std::move(buffer), fence, fenceValue + 1, static_cast<std::size_t>(pitch) * static_cast<std::size_t>(height), pitch);
    return std::make_unique<MappedReadback>(std::move(copy), MappedReadback::Pixels{.format = description.format, .layout = layout, .width = width, .height = height});
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return MappedReadback::lostImage();
}

// The copy runs in the transfer list of the frame that the next commit submits, before its passes, so it reads what the committed frames left in the buffer, and the device keeps the copy until that frame finished, as it does for the copy of an image.
std::unique_ptr<gpu::Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) try {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    BufferRecord& record = buffers.get(buffer.id);
    rules.readBuffer(buffer, record.description);
    BufferRules::checkRead(record.description, offset, size);
    ComPtr<ID3D12Resource> copy = makeBufferResource(D3D12_HEAP_TYPE_READBACK, size, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE, "haylen-readback");
    ID3D12GraphicsCommandList4& list = getTransferList();
    moveInTransfers(list, record, D3D12_RESOURCE_STATE_COPY_SOURCE);
    list.CopyBufferRegion(copy.Get(), 0, record.resource.Get(), record.range.offset + offset, size);
    retire(copy);
    auto staging = std::make_unique<Staging>(std::move(copy), fence, fenceValue + 1, size, size);
    return std::make_unique<MappedReadback>(std::move(staging), size);
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return MappedReadback::lostBuffer();
}

// A surface beyond the window draws through the pipelines of the swapchain, so its attachments take their sample count, and it makes its swapchain now, so a surface that Direct3D 12 cannot draw into fails at once and gives back the views it took.
int Device::addSurface(const Surface& added) {
    rules.requireNoPass();
    auto chain = std::make_unique<SurfaceChain>(SurfaceChain{.surface = added});
    try {
        openChain(*chain);
    } catch (...) {
        releaseChainViews(*chain);
        throw;
    }

    const auto free = std::find(chains.begin() + 1, chains.end(), nullptr);
    if (free != chains.end()) {
        *free = std::move(chain);
        return static_cast<int>(free - chains.begin());
    }

    chains.push_back(std::move(chain));
    return static_cast<int>(chains.size()) - 1;
}

void Device::resizeSurface(int number, const Surface::Size& size) {
    rules.requireNoPass();
    SurfaceChain& chain = requireAddedChain(number);
    chain.surface->size = size;
}

// The frames in flight may still draw into the buffers of the swapchain, so the device waits for them before it lets go of the swapchain and its views.
void Device::removeSurface(int number) {
    rules.releaseSurface(number);
    SurfaceChain& chain = requireAddedChain(number);

    waitIdle();
    releaseSwapchainTargets(chain);
    chain.swapchain.reset();
    releaseChainViews(chain);
    chains[static_cast<std::size_t>(number)].reset();
}

void Device::releaseChainViews(const SurfaceChain& chain) {
    for (const D3D12_CPU_DESCRIPTOR_HANDLE view : chain.backBufferViews) {
        targetViews->free(view);
    }

    targetViews->free(chain.multisampleView);
    targetViews->free(chain.extendedView);
    textureViews->free(chain.extendedSource);
    depthViews->free(chain.depthView);
}

// PIX captures the frames when it launched the app, and RenderDoc otherwise, which names the device by its `ID3D12Device`.
void Device::captureFrames() {
    std::unique_ptr<FrameCapture::Tool> tool = Capturer::find();
    if (!tool) {
        tool = renderdoc::Capturer::find(device.Get());
    }

    capture = FrameCapture(std::move(tool), kMissingCaptureTool);
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return capture.getSupport();
}

gpu::Device::DynamicRange Device::getDynamicRange() const {
    if (extendedRange || !extendedRangeAsked) {
        return {.extended = extendedRange};
    }

    return {.missing = "The driver of the GPU shows no swapchain of half floats in linear light, which Windows needs for extended range, so the windows of the Direct3D 12 device show standard range."};
}

// Windows shows colors beyond sRGB only from swapchains of linear light, whose colors of sRGB below 0 and above 1 hold the colors of Display P3, so a window of standard range shows sRGB.
gpu::Device::Gamut Device::getGamut() const {
    if (!displayP3Asked) {
        return {};
    }

    if (extendedRange) {
        return {.displayP3 = true};
    }

    return {.missing = "Windows shows the colors of Display P3 only through a swapchain of extended range, so a window of standard range of the Direct3D 12 device shows the colors of sRGB. Set \"window.dynamicRange\" to \"extended\" in \"haylen.json\" for them."};
}

void Device::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path Device::endCapture() {
    return capture.end(rules);
}

} // namespace haylen::gpu::d3d12
