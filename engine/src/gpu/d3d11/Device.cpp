#include "gpu/d3d11/Device.hpp"

#include <d3d11sdklayers.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <utility>

#include "gpu/FrameConversion.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/GpuWait.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/d3d11/Staging.hpp"
#include "gpu/d3d11/StateObjects.hpp"
#include "gpu/direct3d/Adapter.hpp"
#include "gpu/direct3d/CallFailure.hpp"
#include "gpu/direct3d/ExtendedRange.hpp"
#include "gpu/direct3d/Formats.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "gpu/direct3d/MipLevels.hpp"
#include "gpu/direct3d/ShaderCompiler.hpp"
#include "gpu/direct3d/ShaderRegisters.hpp"
#include "gpu/direct3d/Swapchain.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu::d3d11 {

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

    throw std::runtime_error(std::format("Direct3D 11 runs on no GPU of this machine.{}", reasons.empty() ? " Windows lists no GPU." : reasons));
}

Device::Device(ComPtr<IDXGIFactory6> dxgiFactory, ComPtr<IDXGIAdapter1> card, const std::optional<Surface>& target, const DeviceOptions& options, DeviceRequestList& requests) : factory(std::move(dxgiFactory)), adapter(std::move(card)), extendedRangeAsked(options.extendedRange), displayP3Asked(options.displayP3) {
    createDevice(options.validation, requests);
    extendedRange = extendedRangeAsked && direct3d::Swapchain::canShowExtendedRange(*factory.Get(), *device.Get());
    capture = FrameCapture(renderdoc::Capturer::find(device.Get()), renderdoc::Capturer::kMissing);
    readCapabilities();
    capabilities.windowDepth = options.windowDepth;
    compiler = std::make_unique<direct3d::ShaderCompiler>(options.validation, options.pipelineCache, Api::Direct3D11);
    uniforms = std::make_unique<UploadRing>(*device.Get(), kUniformRingSize, D3D11_BIND_CONSTANT_BUFFER, kUniformAlignment, "haylen-uniform-ring");

    // The ring of uploads only feeds copies, and it binds as a vertex buffer because Direct3D 11 maps dynamic buffers without waiting only when they bind as vertex, index or constant buffers.
    uploads = std::make_unique<UploadRing>(*device.Get(), kUploadRingSize, D3D11_BIND_VERTEX_BUFFER, 16, "haylen-upload-ring");
    timer = std::make_unique<GpuTimer>(*device.Get());
    if (extendedRange) {
        makeExtendedRangePass();
    }

    // A window that has a drawable takes its swapchain now, so a window that Direct3D 11 cannot draw into fails the device while the platform can still try another API.
    chains.push_back(std::make_unique<SurfaceChain>(SurfaceChain{.surface = target}));
    swapchainSampleCount = target ? chooseSamples(target->sampleCount) : 1;
    SurfaceChain& window = *chains.front();
    if (target && target->size.width > 0 && target->size.height > 0) {
        window.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *device.Get(), *target, extendedRange);
        makeSwapchainTargets(window);
    }
}

Device::~Device() {
    if (context != nullptr) {
        context->ClearState();
        context->Flush();
        waitForFrames();
    }

    endedFrames.clear();
    chains.clear();
}

// Validation asks for the debug layer, which only the Graphics Tools of Windows bring, so a machine without them runs the device unvalidated and says so. The device asks for the feature levels from the newest down to the oldest that it takes.
void Device::createDevice(bool validation, DeviceRequestList& requests) {
    const D3D_FEATURE_LEVEL oldest = direct3d::Adapter::getOldestLevel(requests, D3D_FEATURE_LEVEL_11_0);
    static constexpr std::array<D3D_FEATURE_LEVEL, 2> kLevels{D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    const auto levelCount = static_cast<UINT>(std::ranges::count_if(kLevels, [oldest](D3D_FEATURE_LEVEL level) { return level >= oldest; }));
    if (levelCount == 0) {
        throw std::runtime_error("Direct3D 11 runs at no feature level that the required requests of the device take.");
    }

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    ComPtr<ID3D11Device> made;
    ComPtr<ID3D11DeviceContext> immediate;

    HRESULT result = E_FAIL;
    if (validation) {
        result = D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags | D3D11_CREATE_DEVICE_DEBUG, kLevels.data(), levelCount, D3D11_SDK_VERSION, made.GetAddressOf(), nullptr, immediate.GetAddressOf());
        if (FAILED(result)) {
            core::Log::warning("Direct3D 11 runs without its debug layer, because {}. Add the optional feature \"Graphics Tools\" of Windows to validate it.", HResult::describe(result));
        }
    }

    if (FAILED(result)) {
        result = D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, kLevels.data(), levelCount, D3D11_SDK_VERSION, made.GetAddressOf(), nullptr, immediate.GetAddressOf());
    }

    HResult::check(result, "start Direct3D 11 at the feature level that it needs");
    if (FAILED(made.As(&device)) || FAILED(immediate.As(&context))) {
        throw std::runtime_error("Windows lacks the runtime of Direct3D 11.4, which Windows 10 version 1703 and later have.");
    }

    direct3d::Adapter::checkLevel(requests, device->GetFeatureLevel(), "Direct3D 11");

    D3D11_FEATURE_DATA_D3D11_OPTIONS options{};
    device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS, &options, sizeof(options));
    if (options.ConstantBufferOffsetting == FALSE || options.MapNoOverwriteOnDynamicConstantBuffer == FALSE || options.DiscardAPIsSeenByDriver == FALSE) {
        throw std::runtime_error("The driver of the GPU lacks the constant buffer offsets of Direct3D 11.1 and the maps of constant buffers that do not wait.");
    }

    // The CPU sleeps on the event of the fence while the GPU finishes a frame, and only drivers of the display driver model WDDM 2.0 and later make fences.
    if (FAILED(device->CreateFence(0, D3D11_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.GetAddressOf())))) {
        throw std::runtime_error("The driver of the GPU lacks the fences of Direct3D 11.4, which drivers of the display driver model WDDM 2.0 and later have.");
    }

    fenceEvent.Attach(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    if (!fenceEvent.IsValid()) {
        throw std::runtime_error("The graphics device could not create the event that waits for the GPU.");
    }

    static_cast<void>(context.As(&annotation));

    if (validation && SUCCEEDED(device.As(&infoQueue))) {
        messages = std::make_unique<direct3d::DebugMessages>();
    }

    adapterName = direct3d::Adapter::getName(*adapter.Get());
    adapterLuid = direct3d::Adapter::getLuid(*adapter.Get());
}

void Device::readCapabilities() {
    capabilities.maxTextureSize = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    capabilities.maxArrayLayers = D3D11_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION;
    capabilities.maxVolumeSize = D3D11_REQ_TEXTURE3D_U_V_OR_W_DIMENSION;
    capabilities.maxCubeSize = D3D11_REQ_TEXTURECUBE_DIMENSION;
    capabilities.independentBlend = true;
    capabilities.gpuTiming = true;
    capabilities.passTiming = true;
    capabilities.occlusionQueries = true;
    capabilities.maxAnisotropy = 16;
    capabilities.maxLodBias = 15.99F;
    capabilities.borderColors = true;

    // No resource grows past the C term of the limit of its size, whatever memory the GPU has.
    capabilities.maxBufferSize = std::size_t{D3D11_REQ_RESOURCE_SIZE_IN_MEGABYTES_EXPRESSION_C_TERM} * 1024 * 1024;

    // Feature level 10_1 brings cube arrays and the loads of the samples of multisampled images, and a view of a range of the mip levels and layers of an image is a shader resource view.
    capabilities.cubeArrays = true;
    capabilities.depthLayers = true;
    capabilities.imageViews = true;
    capabilities.multisampledTextures = true;

    // Feature level 11_0 brings raw buffers, which each stage reads through as many shader resource registers as the device has storage slots, within the size of a resource that every GPU of that level takes, and the arguments of indirect draws, and a constant buffer binds at most 4096 constants of 16 bytes to one block.
    capabilities.maxVertexStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxFragmentStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxStorageBufferSize = std::size_t{D3D11_REQ_RESOURCE_SIZE_IN_MEGABYTES_EXPRESSION_A_TERM} * 1024 * 1024;
    capabilities.indirectBuffers = true;
    capabilities.indirectFirstInstance = true;
    capabilities.externalImages = true;
    capabilities.maxUniformBlockSize = kMaxBlockSize;

    // The device opens the shared textures of Direct3D 11 that other devices and processes make, such as those of a video decoder, with their shared fences.
    capabilities.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameKind::SharedHandle));
    capabilities.frameFormats = static_cast<std::uint8_t>((1U << static_cast<unsigned>(FrameFormat::Rgba8)) | (1U << static_cast<unsigned>(FrameFormat::Bgra8)));
    if (samplesPlanes(DXGI_FORMAT_NV12)) {
        capabilities.frameFormats |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::Nv12));
    }
    if (samplesPlanes(DXGI_FORMAT_P010)) {
        capabilities.frameFormats |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::P010));
    }

    // Feature level 11_0 brings compute shaders, which write raw buffers and typed images through the unordered access views of its 8 registers and load the typed images of one 32-bit float channel, in workgroups and dispatches as large as Direct3D 11 allows.
    capabilities.compute = true;
    capabilities.maxComputeStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxStorageImages = static_cast<int>(kMaxStorageImages);
    capabilities.readableStorageImages = true;
    capabilities.maxWorkgroupSize = {D3D11_CS_THREAD_GROUP_MAX_X, D3D11_CS_THREAD_GROUP_MAX_Y, D3D11_CS_THREAD_GROUP_MAX_Z};
    capabilities.maxWorkgroupInvocations = D3D11_CS_THREAD_GROUP_MAX_THREADS_PER_GROUP;
    capabilities.maxWorkgroupCount = D3D11_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;

    // Images sample through the view of their format, depth images draw through the view of their depth, the driver generates the mip levels of the color formats that it marks for it, and a format takes a sample count where the GPU draws into it with that many samples and, for a color, resolves it.
    for (std::size_t index = 0; index < capabilities.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        const bool depth = ImageInfo::isDepth(format);
        // Direct3D has no ETC2, EAC or ASTC format, so those formats stay unsupported.
        if (Formats::getViewFormat(format) == DXGI_FORMAT_UNKNOWN) {
            continue;
        }

        UINT view = 0;
        UINT target = 0;
        static_cast<void>(device->CheckFormatSupport(Formats::getViewFormat(format), &view));
        static_cast<void>(device->CheckFormatSupport(depth ? Formats::getDepthFormat(format) : Formats::getViewFormat(format), &target));
        capabilities.formats[index].sample = (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_SHADER_SAMPLE | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE_COMPARISON)) != 0;
        capabilities.formats[index].render = (target & static_cast<UINT>(depth ? D3D11_FORMAT_SUPPORT_DEPTH_STENCIL : D3D11_FORMAT_SUPPORT_RENDER_TARGET)) != 0;
        capabilities.formats[index].blend = !depth && capabilities.formats[index].render && (target & static_cast<UINT>(D3D11_FORMAT_SUPPORT_BLENDABLE)) != 0;
        capabilities.formats[index].filter = !depth && (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) != 0;
        capabilities.formats[index].compareFilter = depth && (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_SHADER_SAMPLE_COMPARISON)) != 0;
        capabilities.formats[index].storage = !depth && (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_TYPED_UNORDERED_ACCESS_VIEW)) != 0;
        capabilities.formats[index].mipmaps = !depth && (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_MIP_AUTOGEN)) != 0;
        capabilities.formats[index].blockCopies = capabilities.formats[index].sample && BlockCopier::takes(format);
        capabilities.formats[index].sampleCounts = capabilities.formats[index].render ? std::uint8_t{1} : std::uint8_t{0};

        const UINT multisampled = static_cast<UINT>(depth ? D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET : D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET | D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE);
        if (!capabilities.formats[index].render || (target & multisampled) != multisampled) {
            continue;
        }

        for (const UINT count : {2U, 4U, 8U}) {
            UINT levels = 0;
            if (SUCCEEDED(device->CheckMultisampleQualityLevels(depth ? Formats::getDepthFormat(format) : Formats::getViewFormat(format), count, &levels)) && levels > 0) {
                capabilities.formats[index].sampleCounts |= static_cast<std::uint8_t>(count);
            }
        }

        if (!depth && (view & static_cast<UINT>(D3D11_FORMAT_SUPPORT_MULTISAMPLE_LOAD)) != 0) {
            capabilities.formats[index].sampledCounts = static_cast<std::uint8_t>(capabilities.formats[index].sampleCounts & ~1U);
        }
    }
}

gpu::Language Device::getLanguage() const noexcept {
    return Language::Hlsl5;
}

gpu::Api Device::getApi() const noexcept {
    return Api::Direct3D11;
}

const gpu::Device::Capabilities& Device::getCapabilities() const noexcept {
    return capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    return {.api = Api::Direct3D11, .device = reinterpret_cast<std::uintptr_t>(device.Get()), .adapter = adapterLuid};
}

std::string Device::getAdapterName() const {
    return adapterName;
}

Device::NativeImage Device::getNativeImage(Image image) const {
    const ImageRecord& record = images.get(image.id);
    return {.handle = reinterpret_cast<std::uintptr_t>(record.resource.Get()), .format = static_cast<std::uint32_t>(Formats::getResourceFormat(record.description.format))};
}

Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    return {.handle = reinterpret_cast<std::uintptr_t>(buffers.get(buffer.id).buffer.Get())};
}

// The context orders every command and tracks how every resource is used, so the scope moves nothing and records through the context of the device. Native code may set any state of the context, so the scope ends by clearing it, and a pass then gets back its targets, its viewport and its scissor, while the next draws bind their state again.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) try {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    openFrame();
    if (!rules.isPassOpen()) {
        return {.commands = reinterpret_cast<std::uintptr_t>(context.Get())};
    }

    if (skipping) {
        return {};
    }

    NativeScope inside = describeNativePass();
    inside.commands = reinterpret_cast<std::uintptr_t>(context.Get());
    return inside;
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

    context->ClearState();
    bound = {};
    blendColor = {};
    stencilReference = 0;
    if (!insidePass) {
        return;
    }

    context->OMSetRenderTargets(pass.colorCount, pass.colors.data(), pass.depthStencil);
    setViewportAndScissor(pass.width, pass.height);
}

// The views of the pass name the formats it draws in, which a swapchain of extended range draws in too.
Device::NativeScope Device::describeNativePass() const {
    NativeScope inside{.samples = pass.samples};
    if (pass.colorCount > 0) {
        D3D11_RENDER_TARGET_VIEW_DESC color{};
        pass.colors[0]->GetDesc(&color);
        inside.colorFormat = static_cast<std::uint32_t>(color.Format);
    }

    if (pass.depthStencil != nullptr) {
        D3D11_DEPTH_STENCIL_VIEW_DESC depth{};
        pass.depthStencil->GetDesc(&depth);
        inside.depthFormat = static_cast<std::uint32_t>(depth.Format);
    }

    return inside;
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
    pools.assign({pool("images", images.size(), images.capacity()), pool("buffers", buffers.size(), buffers.capacity()), pool("samplers", samplers.size(), samplers.capacity()), pool("programs", programs.size(), programs.capacity()), pool("pipelines", pipelines.size(), pipelines.capacity()), pool("querySets", querySets.size(), querySets.capacity())});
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
    core::Log::error("Direct3D 11 lost its device, because {}.", HResult::describe(FAILED(removed) ? removed : reason));
}

// A call that failed because the GPU went away ends as every call of a lost device does, whatever the result that Direct3D gave it, and any other failure goes on to the caller.
void Device::takeFailure(const CallFailure& failure) {
    const bool removed = HResult::isDeviceLoss(failure.getResult()) || FAILED(device->GetDeviceRemovedReason());
    if (!lost && !removed) {
        throw;
    }

    loseDevice(failure.getResult());
}

void Device::setName(ID3D11DeviceChild& object, std::string_view label) noexcept {
    if (!label.empty()) {
        object.SetPrivateData(WKPDID_D3DDebugObjectName, static_cast<UINT>(label.size()), label.data());
    }
}

// A uniform buffer holds whole windows of 16 constants, so the window that a block binds at any offset that the buffer takes stays inside it. Direct3D 11 makes no indirect buffer smaller than the arguments of a dispatch, such as one that holds only the count of draws.
UINT Device::getByteWidth(const BufferRules::Description& description) noexcept {
    std::size_t size = description.size;
    if (description.usage.indirect) {
        size = std::max(size, kMinIndirectBufferSize);
    }

    if (description.usage.uniform) {
        size = (size + kUniformBufferAlignment - 1) / kUniformBufferAlignment * kUniformBufferAlignment;
    }

    return static_cast<UINT>(size);
}

// The CPU maps a stream buffer, which hands the GPU a fresh copy every frame, and an immutable buffer keeps its data, while the other buffers, the sources and the destinations of copies, storage and the buffers that only hold the arguments of indirect draws, which Direct3D 11 neither maps nor makes immutable without a bind flag, keep their bytes in GPU memory and take new ones through copies. A driver may copy a part of an immutable buffer from its first byte instead of from the start of the part, so no source of copies is immutable. A dynamic storage buffer also binds as the unordered access view that compute shaders write.
gpu::Device::Buffer Device::makeBuffer(const BufferDesc& desc) try {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, capabilities);
    const BufferUsage& usage = description.usage;
    const bool mapped = description.update == BufferUpdate::Stream && !usage.storage;
    const bool writable = usage.storage && description.update == BufferUpdate::Dynamic;

    // Stages read a storage buffer through a raw view, which takes any buffer without a stride.
    D3D11_BUFFER_DESC made{};
    made.ByteWidth = getByteWidth(description);
    made.BindFlags |= usage.vertex ? static_cast<UINT>(D3D11_BIND_VERTEX_BUFFER) : 0U;
    made.BindFlags |= usage.index ? static_cast<UINT>(D3D11_BIND_INDEX_BUFFER) : 0U;
    made.BindFlags |= usage.uniform ? static_cast<UINT>(D3D11_BIND_CONSTANT_BUFFER) : 0U;
    made.BindFlags |= usage.storage ? static_cast<UINT>(D3D11_BIND_SHADER_RESOURCE) : 0U;
    made.BindFlags |= writable ? static_cast<UINT>(D3D11_BIND_UNORDERED_ACCESS) : 0U;

    const bool immutable = description.update == BufferUpdate::Immutable && !usage.copySource && !usage.copyDestination && !usage.storage && made.BindFlags != 0U;
    made.Usage = immutable ? D3D11_USAGE_IMMUTABLE : (mapped ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT);
    made.CPUAccessFlags = mapped ? static_cast<UINT>(D3D11_CPU_ACCESS_WRITE) : 0U;
    made.MiscFlags |= usage.storage ? static_cast<UINT>(D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS) : 0U;
    made.MiscFlags |= usage.indirect ? static_cast<UINT>(D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS) : 0U;

    // The data fills the whole width of the buffer, which a uniform buffer rounds up past the data.
    std::span<const std::byte> initial = desc.data;
    std::vector<std::byte> padded;
    if (!initial.empty() && initial.size() < made.ByteWidth) {
        padded.resize(made.ByteWidth);
        std::ranges::copy(initial, padded.begin());
        initial = padded;
    }

    const D3D11_SUBRESOURCE_DATA data{.pSysMem = initial.data(), .SysMemPitch = 0, .SysMemSlicePitch = 0};
    BufferRecord record{.description = description, .mapped = mapped};
    HResult::check(device->CreateBuffer(&made, initial.empty() ? nullptr : &data, record.buffer.GetAddressOf()), std::format("create a buffer of {} bytes", description.size));
    setName(*record.buffer.Get(), desc.label);
    if (usage.storage) {
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_R32_TYPELESS;
        view.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        view.BufferEx = {.FirstElement = 0, .NumElements = static_cast<UINT>(description.size / 4), .Flags = D3D11_BUFFEREX_SRV_FLAG_RAW};
        HResult::check(device->CreateShaderResourceView(record.buffer.Get(), &view, record.storageView.GetAddressOf()), std::format("create the view of the storage buffer \"{}\"", desc.label));
    }

    if (writable) {
        D3D11_UNORDERED_ACCESS_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_R32_TYPELESS;
        view.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        view.Buffer = {.FirstElement = 0, .NumElements = static_cast<UINT>(description.size / 4), .Flags = D3D11_BUFFER_UAV_FLAG_RAW};
        HResult::check(device->CreateUnorderedAccessView(record.buffer.Get(), &view, record.writableView.GetAddressOf()), std::format("create the writable view of the storage buffer \"{}\"", desc.label));
    }

    return {buffers.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {buffers.reserve()};
}

// Direct3D orders the subresources of a texture by layer and then by mip level, and those of a volume by mip level alone.
std::vector<D3D11_SUBRESOURCE_DATA> Device::describeLevels(const ImageDesc& desc) {
    const bool volume = desc.type == TextureType::Volume;
    std::vector<D3D11_SUBRESOURCE_DATA> data(volume ? desc.levels.size() : desc.levels.size() * static_cast<std::size_t>(desc.layers));
    for (std::size_t index = 0; index < desc.levels.size(); ++index) {
        const direct3d::MipLevels::Level level = direct3d::MipLevels::describe(desc.type, desc.width, desc.height, desc.layers, desc.format, static_cast<int>(index));
        if (volume) {
            data[index] = {.pSysMem = desc.levels[index].data(), .SysMemPitch = static_cast<UINT>(level.rowBytes), .SysMemSlicePitch = static_cast<UINT>(level.sliceBytes)};
            continue;
        }

        for (std::size_t layer = 0; layer < level.layers; ++layer) {
            data[index + layer * desc.levels.size()] = {.pSysMem = desc.levels[index].data() + layer * level.sliceBytes, .SysMemPitch = static_cast<UINT>(level.rowBytes), .SysMemSlicePitch = static_cast<UINT>(level.sliceBytes)};
        }
    }

    return data;
}

// A view reads the mip levels and layers of its description from the first ones it names, which are the first of the image for an image itself, and a cube array reads whole cubes from its first face.
ComPtr<ID3D11ShaderResourceView> Device::makeTextureView(ID3D11Resource& resource, const ImageRules::Description& description, std::string_view label) {
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = Formats::getViewFormat(description.format);
    const auto firstMip = static_cast<UINT>(description.baseMipLevel);
    const auto mips = static_cast<UINT>(description.mipLevels);
    const auto firstLayer = static_cast<UINT>(description.baseLayer);
    const auto layers = static_cast<UINT>(description.layers);
    const bool multisampled = description.sampleCount > 1;

    switch (description.type) {
    case TextureType::Flat:
        view.ViewDimension = multisampled ? D3D11_SRV_DIMENSION_TEXTURE2DMS : D3D11_SRV_DIMENSION_TEXTURE2D;
        view.Texture2D = {.MostDetailedMip = firstMip, .MipLevels = mips};
        break;
    case TextureType::Array:
        view.ViewDimension = multisampled ? D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY : D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        if (multisampled) {
            view.Texture2DMSArray = {.FirstArraySlice = firstLayer, .ArraySize = layers};
        } else {
            view.Texture2DArray = {.MostDetailedMip = firstMip, .MipLevels = mips, .FirstArraySlice = firstLayer, .ArraySize = layers};
        }

        break;
    case TextureType::Cube:
        view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        view.TextureCube = {.MostDetailedMip = firstMip, .MipLevels = mips};
        break;
    case TextureType::CubeArray:
        view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY;
        view.TextureCubeArray = {.MostDetailedMip = firstMip, .MipLevels = mips, .First2DArrayFace = firstLayer, .NumCubes = layers / 6};
        break;
    case TextureType::Volume:
        view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
        view.Texture3D = {.MostDetailedMip = firstMip, .MipLevels = mips};
        break;
    }

    ComPtr<ID3D11ShaderResourceView> made;
    HResult::check(device->CreateShaderResourceView(&resource, &view, made.GetAddressOf()), std::format("create the view of the image \"{}\"", label));
    setName(*made.Get(), label);
    return made;
}

// Direct3D 11 counts the subresources of a texture by layer and then by mip level, and those of a volume by mip level alone, whose slices a box reaches.
UINT Device::getSubresource(const ImageRules::Description& description, int mipLevel, int layer) noexcept {
    const int slice = description.type == TextureType::Volume ? 0 : layer;
    return static_cast<UINT>(mipLevel) + (static_cast<UINT>(slice) * static_cast<UINT>(description.mipLevels));
}

// A dynamic image, a render target or a storage image of more than one mip level, of a format whose mip levels the driver generates, takes the binds that `GenerateMips` draws through. Cubes and cube arrays are arrays of faces that views read as cubes, depth images are typeless resources that depth stencil views write and shader resource views sample, and a storage image binds as the unordered access views that compute shaders write.
gpu::Device::Image Device::makeImage(const ImageDesc& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, capabilities);
    const bool generates = (desc.kind == ImageKind::Dynamic || desc.kind == ImageKind::RenderTarget || desc.kind == ImageKind::Storage) && desc.mipLevels > 1 && capabilities.getFormat(desc.format).mipmaps;

    UINT bind = D3D11_BIND_SHADER_RESOURCE;
    bind |= desc.kind == ImageKind::RenderTarget || generates ? static_cast<UINT>(D3D11_BIND_RENDER_TARGET) : 0U;
    bind |= desc.kind == ImageKind::DepthStencil ? static_cast<UINT>(D3D11_BIND_DEPTH_STENCIL) : 0U;
    bind |= desc.kind == ImageKind::Storage ? static_cast<UINT>(D3D11_BIND_UNORDERED_ACCESS) : 0U;
    UINT misc = generates ? static_cast<UINT>(D3D11_RESOURCE_MISC_GENERATE_MIPS) : 0U;
    misc |= desc.type == TextureType::Cube || desc.type == TextureType::CubeArray ? static_cast<UINT>(D3D11_RESOURCE_MISC_TEXTURECUBE) : 0U;
    const D3D11_USAGE usage = desc.kind == ImageKind::Texture ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DEFAULT;
    const std::vector<D3D11_SUBRESOURCE_DATA> data = desc.kind == ImageKind::Texture ? describeLevels(desc) : std::vector<D3D11_SUBRESOURCE_DATA>{};
    const D3D11_SUBRESOURCE_DATA* initial = data.empty() ? nullptr : data.data();

    if (desc.kind == ImageKind::Dynamic && ImageInfo::isCompressed(desc.format) && blockCopier == nullptr) {
        blockCopier = std::make_unique<BlockCopier>(*device.Get(), *compiler);
    }

    ImageRecord record{.description = description};
    if (desc.type == TextureType::Volume) {
        D3D11_TEXTURE3D_DESC made{};
        made.Width = static_cast<UINT>(desc.width);
        made.Height = static_cast<UINT>(desc.height);
        made.Depth = static_cast<UINT>(desc.layers);
        made.MipLevels = static_cast<UINT>(desc.mipLevels);
        made.Format = Formats::getResourceFormat(desc.format);
        made.Usage = usage;
        made.BindFlags = bind;
        made.MiscFlags = misc;
        ComPtr<ID3D11Texture3D> texture;
        HResult::check(device->CreateTexture3D(&made, initial, texture.GetAddressOf()), std::format("create the {}x{}x{} volume \"{}\"", desc.width, desc.height, desc.layers, desc.label));
        record.resource = texture;
    } else {
        D3D11_TEXTURE2D_DESC made{};
        made.Width = static_cast<UINT>(desc.width);
        made.Height = static_cast<UINT>(desc.height);
        made.MipLevels = static_cast<UINT>(desc.mipLevels);
        made.ArraySize = static_cast<UINT>(desc.layers);
        made.Format = Formats::getResourceFormat(desc.format);
        made.SampleDesc.Count = static_cast<UINT>(desc.sampleCount);
        made.Usage = usage;
        made.BindFlags = bind;
        made.MiscFlags = misc;
        ComPtr<ID3D11Texture2D> texture;
        HResult::check(device->CreateTexture2D(&made, initial, texture.GetAddressOf()), std::format("create the {}x{} image \"{}\"", desc.width, desc.height, desc.label));
        record.resource = texture;
    }

    ComPtr<ID3D11DeviceChild> child;
    record.resource.As(&child);
    setName(*child.Get(), desc.label);
    record.view = makeTextureView(*record.resource.Get(), description, desc.label);
    if (desc.kind == ImageKind::Storage) {
        record.storageViews.resize(static_cast<std::size_t>(desc.mipLevels));
    }

    return {images.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

// The unordered access view of a mip level of a storage image covers every layer of an array and every slice of a volume at that level.
ID3D11UnorderedAccessView* Device::getStorageView(ImageRecord& image, int mipLevel) {
    Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView>& view = image.storageViews.at(static_cast<std::size_t>(mipLevel));
    if (view != nullptr) {
        return view.Get();
    }

    const auto level = static_cast<UINT>(mipLevel);
    D3D11_UNORDERED_ACCESS_VIEW_DESC made{};
    made.Format = Formats::getViewFormat(image.description.format);
    switch (image.description.type) {
    case TextureType::Array:
        made.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2DARRAY;
        made.Texture2DArray = {.MipSlice = level, .FirstArraySlice = 0, .ArraySize = static_cast<UINT>(image.description.layers)};
        break;
    case TextureType::Volume:
        made.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE3D;
        made.Texture3D = {.MipSlice = level, .FirstWSlice = 0, .WSize = std::numeric_limits<UINT>::max()};
        break;
    default:
        made.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        made.Texture2D = {.MipSlice = level};
        break;
    }

    HResult::check(device->CreateUnorderedAccessView(image.resource.Get(), &made, view.GetAddressOf()), "create the unordered access view of a storage image");
    return view.Get();
}

// The image keeps a reference to the texture of the runtime, and its one attachment writes the layer or the face of the texture that the runtime names.
gpu::Device::Image Device::importImage(const ExternalImage& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, capabilities);
    const bool arrayed = desc.kind == ExternalImage::Kind::Cube || desc.layers > 1;
    const auto slice = static_cast<UINT>(desc.layer);
    ImageRecord record{.description = description};
    record.resource = reinterpret_cast<ID3D11Texture2D*>(static_cast<std::uintptr_t>(desc.handle));

    Attachment attachment{};
    if (ImageInfo::isDepth(desc.format)) {
        D3D11_DEPTH_STENCIL_VIEW_DESC view{};
        view.Format = Formats::getDepthFormat(desc.format);
        view.ViewDimension = arrayed ? D3D11_DSV_DIMENSION_TEXTURE2DARRAY : D3D11_DSV_DIMENSION_TEXTURE2D;
        if (arrayed) {
            view.Texture2DArray = {.MipSlice = 0, .FirstArraySlice = slice, .ArraySize = 1};
        }

        HResult::check(device->CreateDepthStencilView(record.resource.Get(), &view, attachment.depth.GetAddressOf()), "create the depth stencil view of an image of a runtime");
        setName(*attachment.depth.Get(), desc.label);
    } else {
        D3D11_RENDER_TARGET_VIEW_DESC view{};
        view.Format = Formats::getViewFormat(desc.format);
        view.ViewDimension = arrayed ? D3D11_RTV_DIMENSION_TEXTURE2DARRAY : D3D11_RTV_DIMENSION_TEXTURE2D;
        if (arrayed) {
            view.Texture2DArray = {.MipSlice = 0, .FirstArraySlice = slice, .ArraySize = 1};
        }

        HResult::check(device->CreateRenderTargetView(record.resource.Get(), &view, attachment.color.GetAddressOf()), "create the render target view of an image of a runtime");
        setName(*attachment.color.Get(), desc.label);
    }

    record.attachments.push_back(std::move(attachment));
    return {images.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

// A video frame in a shared texture of Direct3D 11 opens on the device by its NT handle, and the context waits for the shared fence of the producer before the commands after it. The release of the frame runs once the GPU finished the last frame that may read it.
gpu::Device::Image Device::importFrame(ExternalFrame&& desc) try {
    FrameHold hold(std::move(desc.release));
    const ImageRules::Description description = ImageRules::checkFrame(desc, capabilities);
    if (isLost()) {
        return {images.reserve()};
    }

    ComPtr<ID3D11Texture2D> texture;
    const auto sharedTexture = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(desc.handle));
    const HRESULT openedTexture = device->OpenSharedResource1(sharedTexture, IID_PPV_ARGS(texture.GetAddressOf()));
    HResult::checkShared(openedTexture, device->GetDeviceRemovedReason());

    D3D11_TEXTURE2D_DESC shared{};
    texture->GetDesc(&shared);
    const bool sized = shared.Width == static_cast<UINT>(desc.width) && shared.Height == static_cast<UINT>(desc.height) && shared.ArraySize == 1 && shared.SampleDesc.Count == 1;
    if (!sized || (shared.BindFlags & static_cast<UINT>(D3D11_BIND_SHADER_RESOURCE)) == 0 || !Formats::isFrameFormat(shared.Format, desc.format)) {
        ImageRules::refuseFrame();
    }

    ImageRecord record{.resource = texture, .description = description, .frameHold = std::move(hold)};
    if (desc.fence != -1) {
        const auto sharedFence = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(desc.fence));
        const HRESULT openedFence = device->OpenSharedFence(sharedFence, IID_PPV_ARGS(record.frameFence.GetAddressOf()));
        HResult::checkShared(openedFence, device->GetDeviceRemovedReason());

        HResult::check(context->Wait(record.frameFence.Get(), desc.fenceValue), "wait for the fence of a video frame");
    }

    // Direct3D reads the luma and the chroma of video through views in the format of each plane.
    if (ExternalFrame::isVideo(desc.format)) {
        const std::array<DXGI_FORMAT, 2> planes = Formats::getPlaneFormats(desc.format);
        record.view = makePlaneView(*texture.Get(), planes[0], desc.label);
        record.chromaView = makePlaneView(*texture.Get(), planes[1], desc.label);
    } else {
        record.view = makeTextureView(*texture.Get(), description, desc.label);
    }

    endedFrames.reserve(endedFrames.size() + heldFrames + 1);
    const Image made{images.add(std::move(record), desc.kept.id)};
    ++heldFrames;
    return made;
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {images.reserve()};
}

// The view shares the resource of its image, which keeps the id of the view, so destroying the image destroys the view with it. The image takes room for the id before the view exists, so a view that the table holds always joins its image.
gpu::Device::Image Device::makeView(const ViewDesc& desc) try {
    if (isLost()) {
        return {images.reserve()};
    }

    ImageRecord& image = images.get(desc.image.id);
    const ImageRules::Description description = ImageRules::checkView(image.description, desc, capabilities);
    image.views.reserve(image.views.size() + 1);

    ImageRecord view{.resource = image.resource, .description = description};
    view.view = makeTextureView(*image.resource.Get(), description, desc.label);
    const std::uint64_t id = images.add(std::move(view), desc.kept.id);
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
    ComPtr<ID3D11SamplerState> sampler = StateObjects::makeSampler(*device.Get(), desc);
    setName(*sampler.Get(), desc.label);
    return {samplers.add({.state = std::move(sampler), .description = description}, desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {samplers.reserve()};
}

std::size_t Device::toStageIndex(Stage stage) noexcept {
    switch (stage) {
    case Stage::Vertex:
        return 0;
    case Stage::Fragment:
        return 1;
    case Stage::Compute:
        return 2;
    }

    return 0;
}

// The context keeps the views it binds by their registers, as many as the slots of the device.
std::vector<Device::Register> Device::readRegisters(std::span<const TextureBinding> textures) {
    std::vector<Register> registers;
    for (const TextureBinding& texture : textures) {
        registers.push_back({.slot = texture.slot, .stage = toStageIndex(texture.stage), .number = static_cast<UINT>(texture.binding)});
    }

    return registers;
}

// The storage buffers that a stage reads bind as shader resources, and the ones that a compute stage writes as unordered access views.
std::vector<Device::Register> Device::readRegisters(std::span<const StorageBinding> storageBuffers, bool writable) {
    std::vector<Register> registers;
    for (const StorageBinding& storage : storageBuffers) {
        if (storage.writable == writable) {
            registers.push_back({.slot = storage.slot, .stage = toStageIndex(storage.stage), .number = static_cast<UINT>(storage.binding)});
        }
    }

    return registers;
}

std::vector<Device::Register> Device::readRegisters(std::span<const StorageImageBinding> storageImagesOfProgram) {
    std::vector<Register> registers;
    for (const StorageImageBinding& image : storageImagesOfProgram) {
        registers.push_back({.slot = image.slot, .stage = toStageIndex(Stage::Compute), .number = static_cast<UINT>(image.binding)});
    }

    return registers;
}

std::vector<Device::Register> Device::readRegisters(std::span<const SamplerBinding> samplersOfProgram) {
    std::vector<Register> registers;
    for (const SamplerBinding& sampler : samplersOfProgram) {
        registers.push_back({.slot = sampler.slot, .stage = toStageIndex(sampler.stage), .number = static_cast<UINT>(sampler.binding)});
    }

    return registers;
}

// The chroma of each stream frame binds with its frame, so it stays out of the textures of the bindings.
std::vector<Device::FrameRegister> Device::readFrames(const ProgramDesc& desc) {
    std::vector<FrameRegister> registers;
    for (const FrameBinding& frame : desc.frames) {
        const auto chroma = std::ranges::find(desc.textures, frame.planes->chroma, &TextureBinding::slot);
        registers.push_back({.texture = frame.texture, .chroma = {.slot = chroma->slot, .stage = toStageIndex(chroma->stage), .number = static_cast<UINT>(chroma->binding)}, .conversion = static_cast<std::size_t>(frame.planes->conversion)});
    }

    return registers;
}

ComPtr<ID3D11ShaderResourceView> Device::makePlaneView(ID3D11Resource& resource, DXGI_FORMAT format, std::string_view label) {
    D3D11_SHADER_RESOURCE_VIEW_DESC view{.Format = format, .ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D};
    view.Texture2D = {.MostDetailedMip = 0, .MipLevels = 1};
    ComPtr<ID3D11ShaderResourceView> made;
    HResult::check(device->CreateShaderResourceView(&resource, &view, made.GetAddressOf()), std::format("create a view of a plane of the video frame \"{}\"", label));
    setName(*made.Get(), label);
    return made;
}

// A shared texture of video samples through a view of each plane where the GPU reads the format in a pixel shader.
bool Device::samplesPlanes(DXGI_FORMAT format) const {
    UINT support = 0;
    if (FAILED(device->CheckFormatSupport(format, &support))) {
        return false;
    }

    const auto needed = static_cast<UINT>(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE);
    return (support & needed) == needed;
}

gpu::Device::Program Device::makeProgram(const ProgramDesc& desc) try {
    if (isLost()) {
        return {programs.reserve()};
    }

    ProgramRecord record{.slots = direct3d::ShaderRegisters::check(desc, capabilities, getLanguage(), {.blocks = D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT, .samplers = static_cast<int>(kMaxSamplers)})};
    for (const BlockBinding& block : desc.blocks) {
        record.blocks[static_cast<std::size_t>(block.slot)] = BlockRegister{.slot = block.slot, .stages = block.stages, .number = static_cast<UINT>(block.binding), .size = block.size};
    }

    record.storageBuffers = readRegisters(desc.storageBuffers, false);
    record.writableBuffers = readRegisters(desc.storageBuffers, true);
    record.storageImages = readRegisters(desc.storageImages);
    record.textures = readRegisters(desc.textures);
    std::erase_if(record.textures, [&record](const Register& texture) { return (record.slots.chromaTextures & (1U << static_cast<unsigned>(texture.slot))) != 0; });
    record.samplers = readRegisters(desc.samplers);
    record.frames = readFrames(desc);
    makeStages(desc, record);
    return {programs.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {programs.reserve()};
}

void Device::makeStages(const ProgramDesc& desc, ProgramRecord& record) {
    if (desc.isCompute()) {
        const direct3d::Bytecode computeCode = compiler->compile(desc.compute, desc.label);
        HResult::check(device->CreateComputeShader(computeCode.getData(), computeCode.getSize(), nullptr, record.compute.GetAddressOf()), std::format("create the compute shader of \"{}\"", desc.label));
        setName(*record.compute.Get(), desc.label);
        return;
    }

    record.vertexCode = compiler->compile(desc.vertex, desc.label);
    const direct3d::Bytecode fragmentCode = compiler->compile(desc.fragment, desc.label);
    HResult::check(device->CreateVertexShader(record.vertexCode.getData(), record.vertexCode.getSize(), nullptr, record.vertex.GetAddressOf()), std::format("create the vertex shader of \"{}\"", desc.label));
    HResult::check(device->CreatePixelShader(fragmentCode.getData(), fragmentCode.getSize(), nullptr, record.fragment.GetAddressOf()), std::format("create the pixel shader of \"{}\"", desc.label));
    setName(*record.vertex.Get(), desc.label);
    setName(*record.fragment.Get(), desc.label);
}

gpu::Device::Preparation Device::prepareProgram(const ProgramDesc& desc, core::SerialQueue&) {
    if (isLost()) {
        return {};
    }

    return compiler->prepare(desc);
}

// Direct3D 11 has no pipelines of its own, so what it compiles and keeps is the bytecode of the stages, from which the driver makes its shaders.
gpu::Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    return compiler->getCounts();
}

void Device::keepPipelines(core::SerialQueue& queue) {
    compiler->keep(queue);
}

gpu::Device::Pipeline Device::makePipeline(const PipelineDesc& desc) try {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    const PipelineRules::Description description = PipelineRules::check(desc, program.slots, capabilities);

    std::vector<D3D11_INPUT_ELEMENT_DESC> elements;
    for (const VertexAttribute& attribute : desc.attributes) {
        const bool instanced = desc.buffers[static_cast<std::size_t>(attribute.buffer)].perInstance;
        elements.push_back({.SemanticName = "TEXCOORD", .SemanticIndex = static_cast<UINT>(attribute.location), .Format = Formats::getVertexFormat(attribute.format), .InputSlot = static_cast<UINT>(attribute.buffer), .AlignedByteOffset = static_cast<UINT>(attribute.offset), .InputSlotClass = instanced ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA, .InstanceDataStepRate = instanced ? 1U : 0U});
    }

    PipelineRecord record{.vertex = program.vertex, .fragment = program.fragment, .blocks = program.blocks, .storageBuffers = program.storageBuffers, .textures = program.textures, .samplers = program.samplers, .frames = program.frames, .description = description};
    if (!elements.empty()) {
        HResult::check(device->CreateInputLayout(elements.data(), static_cast<UINT>(elements.size()), program.vertexCode.getData(), program.vertexCode.getSize(), record.layout.GetAddressOf()), std::format("create the vertex layout of the pipeline \"{}\"", desc.label));
        setName(*record.layout.Get(), desc.label);
    }

    record.blend = StateObjects::makeBlend(*device.Get(), desc);
    record.rasterizer = StateObjects::makeRasterizer(*device.Get(), desc);
    record.depthStencil = StateObjects::makeDepthStencil(*device.Get(), desc);
    record.topology = StateObjects::toTopology(desc.primitive);
    for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
        record.strides[index] = static_cast<UINT>(desc.buffers[index].stride);
    }

    record.indexFormat = Formats::getIndexFormat(desc.indexType);
    return {pipelines.add(std::move(record), desc.kept.id)};
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return {pipelines.reserve()};
}

gpu::Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record{.compute = program.compute, .blocks = program.blocks, .storageBuffers = program.storageBuffers, .writableBuffers = program.writableBuffers, .storageImages = program.storageImages, .textures = program.textures, .samplers = program.samplers, .description = PipelineRules::checkCompute(program.slots)};
    return {pipelines.add(std::move(record), desc.kept.id)};
}

// Each frame in flight runs the queries of a set in objects of its own, so the answers of a frame stay readable while the next one runs the same queries.
gpu::Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) try {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, capabilities);
    QuerySetRecord record{.results = QueryResults(desc.count, kFramesInFlight), .queries = std::vector<ComPtr<ID3D11Query>>(static_cast<std::size_t>(desc.count) * kFramesInFlight)};
    const D3D11_QUERY_DESC occlusion{.Query = D3D11_QUERY_OCCLUSION, .MiscFlags = 0};
    for (ComPtr<ID3D11Query>& query : record.queries) {
        HResult::check(device->CreateQuery(&occlusion, query.GetAddressOf()), "make a set of occlusion queries");
    }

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
    querySets.remove(queries.id);
}

// The GPU finished the last frame of the slot that opens, whose queries then have their answers.
void Device::collectQueries() {
    // clang-format off
    querySets.forEach([this](QuerySetRecord& record) {
        record.results.collect(frameIndex, [this, &record](std::uint32_t index) -> std::optional<bool> {
            UINT64 samples = 0;
            const HRESULT read = context->GetData(record.getQuery(frameIndex, index), &samples, sizeof(samples), D3D11_ASYNC_GETDATA_DONOTFLUSH);
            return read == S_OK ? std::optional<bool>(samples != 0) : std::nullopt;
        });
    });
    // clang-format on
}

void Device::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    buffers.continueAfter(losses, slots);
    images.continueAfter(losses, slots);
    samplers.continueAfter(losses, slots);
    programs.continueAfter(losses, slots);
    pipelines.continueAfter(losses, slots);
    querySets.continueAfter(losses, slots);
    bundles.continueAfter(losses, slots);
}

std::size_t Device::getLastSlot() const noexcept {
    return std::max({buffers.getLastSlot(), images.getLastSlot(), samplers.getLastSlot(), programs.getLastSlot(), pipelines.getLastSlot(), querySets.getLastSlot(), bundles.getLastSlot()});
}

void Device::destroy(Buffer buffer) noexcept {
    buffers.remove(buffer.id);
}

// An image destroys its views with it, and a view leaves its image, which forgets the id of the view.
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

        return;
    }

    for (const std::uint64_t view : record->views) {
        images.remove(view);
    }

    // The commands that read a video frame signal the fence of the frames with the next value at the latest.
    if (record->description.frame) {
        --heldFrames;
        endedFrames.push_back({.value = fenceValue + 1, .hold = std::move(record->frameHold), .fence = std::move(record->frameFence)});
    }
}

void Device::destroy(Sampler sampler) noexcept {
    samplers.remove(sampler.id);
}

void Device::destroy(Program program) noexcept {
    programs.remove(program.id);
}

void Device::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    pipelines.remove(pipeline.id);

    if (bound.pipeline == pipeline.id) {
        bound.pipeline = 0;
    }
}

void Device::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
}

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

    openFrame();

    if (record.mapped) {
        writeMapped(record, offset, data);
        return;
    }

    writeCopied(record, offset, data);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// A stream buffer holds in a frame only what that frame wrote, so the first write of a frame discards the buffer, which makes the driver hand over a fresh copy while the GPU still reads the old one, and the later writes of the frame fill other parts of the same copy.
void Device::writeMapped(BufferRecord& record, std::size_t offset, std::span<const std::byte> data) {
    const D3D11_MAP mode = record.writtenFrame == frameNumber ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    HResult::check(context->Map(record.buffer.Get(), 0, mode, 0, &mapped), "map a stream buffer");
    std::memcpy(static_cast<std::byte*>(mapped.pData) + offset, data.data(), data.size());
    context->Unmap(record.buffer.Get(), 0);
    record.writtenFrame = frameNumber;
}

// The bytes go through the ring of uploads in pieces that fit it, and the context copies each piece into the buffer at this point of its commands, so the passes before the write read the old bytes and the passes after it the new ones. A ring that starts over hands the GPU a fresh copy of itself, so the copies recorded before keep reading their pieces.
void Device::writeCopied(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data) {
    for (std::size_t written = 0; written < data.size(); written += kUploadRingSize) {
        const std::span<const std::byte> part = data.subspan(written, std::min<std::size_t>(kUploadRingSize, data.size() - written));
        const UploadRing::Piece piece = uploads->write(*context.Get(), part);
        const D3D11_BOX box{.left = piece.offset, .top = 0, .front = 0, .right = piece.offset + static_cast<UINT>(part.size()), .bottom = 1, .back = 1};
        context->CopySubresourceRegion(record.buffer.Get(), 0, static_cast<UINT>(offset + written), 0, 0, uploads->get(), 0, &box);
    }
}

// The context orders the copy with the passes, writes and copies around it.
void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    const BufferRecord& from = buffers.get(source.id);
    const BufferRecord& to = buffers.get(destination.id);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    rules.copyBuffer(destination);
    openFrame();

    const D3D11_BOX box{.left = static_cast<UINT>(sourceOffset), .top = 0, .front = 0, .right = static_cast<UINT>(sourceOffset + size), .bottom = 1, .back = 1};
    context->CopySubresourceRegion(to.buffer.Get(), 0, static_cast<UINT>(destinationOffset), 0, 0, from.buffer.Get(), 0, &box);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// Direct3D 11 copies no buffer into a texture, so `BlockCopier` turns the blocks into the texels of a texture of integers, which it copies into the level.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    const BufferRecord& from = buffers.get(source.id);
    const ImageRecord& image = images.get(destination.id);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, capabilities);
    rules.copyBlocks();
    openFrame();
    unbindTextures();
    bound.compute = nullptr;

    const PixelFormat format = image.description.format;
    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const std::size_t bytes = ImageInfo::getBlock(format).bytes;
    const BlockCopier::Region region{.offset = static_cast<UINT>(offset), .rowPitch = static_cast<UINT>(ImageInfo::getBlockRowPitch(format, level.width)), .blockBytes = static_cast<UINT>(bytes), .columns = static_cast<UINT>(ImageInfo::getRowBytes(format, level.width) / bytes), .rows = static_cast<UINT>(ImageInfo::getRowCount(format, level.height))};
    blockCopier->copy(*context.Get(), *from.storageView.Get(), region, *image.resource.Get(), getSubresource(image.description, mipLevel, layer));
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// Direct3D 11 copies no buffer into a texture, so the driver stages the pixels of the box in the subresource of the mip level and layer, or in the slice of a volume, and a write of the whole of an image of one subresource lets it hand the GPU a fresh copy instead of waiting for the frames that read the old one.
void Device::writeImages(std::span<const ImageWrite> writes) try {
    if (isLost()) {
        return;
    }

    rules.writeImages();
    for (const ImageWrite& write : writes) {
        ImageRules::checkWrite(images.get(write.image.id).description, write);
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return images.get(image.id).description; });
    openFrame();

    for (const ImageWrite& write : writes) {
        const ImageRecord& image = images.get(write.image.id);
        const ImageRules::Description& description = image.description;
        const ImageInfo::Extent level = description.getLevelExtent(write.mipLevel);
        const Region& region = write.region;
        const auto front = static_cast<UINT>(description.type == TextureType::Volume ? write.layer : 0);
        const D3D11_BOX box{.left = static_cast<UINT>(region.x), .top = static_cast<UINT>(region.y), .front = front, .right = static_cast<UINT>(region.x + region.width), .bottom = static_cast<UINT>(region.y + region.height), .back = front + 1};

        const auto row = static_cast<UINT>(ImageInfo::getRowBytes(description.format, region.width));
        const bool whole = description.mipLevels == 1 && level.depth == 1 && region.width == level.width && region.height == level.height;
        const UINT flags = whole ? static_cast<UINT>(D3D11_COPY_DISCARD) : 0U;
        context->UpdateSubresource1(image.resource.Get(), getSubresource(description, write.mipLevel, write.layer), &box, write.pixels.data(), row, static_cast<UINT>(write.pixels.size()), flags);
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The driver fills the smaller mip levels from the first one through the view of the whole image, at this point of the commands of the context.
void Device::generateMipmaps(Image image) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    const ImageRecord& record = images.get(image.id);
    ImageRules::checkMipmaps(record.description, capabilities);
    rules.generateMipmaps();
    openFrame();
    context->GenerateMips(record.view.Get());
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The frame waits for the GPU to finish the frame that used the same slot, so the GPU runs at most `kFramesInFlight` frames behind. The signal of that frame may still wait in the commands that the driver holds, which the context hands over before the CPU sleeps. A removed device passes every fence value at once, so no wait outlives it.
void Device::openFrame() {
    if (frameOpen) {
        return;
    }

    frameOpen = true;
    const std::uint64_t value = frameFences[frameIndex];
    if (!lost && fence->GetCompletedValue() < value) {
        context->Flush();

        HResult::check(fence->SetEventOnCompletion(value, fenceEvent.Get()), "wait for a frame of the GPU");
        waitForEvent();
    }

    endFrames();
    collectQueries();

    timer->begin(*context.Get());
}

void Device::waitForEvent() noexcept {
    const GpuWait wait(adapterName);
    if (!wait.until([this](std::chrono::milliseconds slice) { return WaitForSingleObject(fenceEvent.Get(), static_cast<DWORD>(slice.count())) != WAIT_TIMEOUT; })) {
        lost = true;
        core::Log::error("{}", wait.describeSilence());
    }
}

// The producers of the video frames that the GPU no longer reads take their buffers back, in the order the device let go of them, and a removed device passes every value of the fence at once.
void Device::endFrames() noexcept {
    const std::uint64_t completed = fence->GetCompletedValue();
    const auto pending = std::ranges::find_if(endedFrames, [completed](const EndedFrame& ended) { return ended.value > completed; });
    for (auto ended = endedFrames.begin(); ended != pending; ++ended) {
        ended->hold.end();
    }

    endedFrames.erase(endedFrames.begin(), pending);
}

// The GPU finishes every command that may read a video frame before the device goes, so every producer takes its buffers back.
void Device::waitForFrames() noexcept {
    if ((heldFrames == 0 && endedFrames.empty()) || lost || fence == nullptr || FAILED(context->Signal(fence.Get(), fenceValue + 1))) {
        return;
    }

    ++fenceValue;
    context->Flush();
    if (fence->GetCompletedValue() < fenceValue && SUCCEEDED(fence->SetEventOnCompletion(fenceValue, fenceEvent.Get()))) {
        waitForEvent();
    }
}

bool Device::prepareSwapchain(SurfaceChain& chain) {
    if (!chain.surface || chain.surface->size.width <= 0 || chain.surface->size.height <= 0 || lost) {
        return false;
    }

    if (chain.swapchain == nullptr) {
        chain.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *device.Get(), *chain.surface, extendedRange);
        makeSwapchainTargets(chain);
        return true;
    }

    // A new size applies from the first pass of a frame into the swapchain, so the passes of one frame draw into the same buffers.
    if (chain.presentPending || chain.swapchain->getSize() == chain.surface->size) {
        return true;
    }

    // The buffers resize only once nothing refers to them, the views of the device and the bindings of the context.
    releaseSwapchainTargets(chain);
    context->OMSetRenderTargets(0, nullptr, nullptr);
    context->Flush();
    HResult::check(chain.swapchain->resize(chain.surface->size), "resize the swapchain");

    // The driver keeps the buffers of every earlier size until the device is trimmed, which piles them up while a drag resizes the window every frame.
    ComPtr<IDXGIDevice3> dxgiDevice;
    HResult::check(device.As(&dxgiDevice), "reach the DXGI device to trim it");
    dxgiDevice->Trim();
    makeSwapchainTargets(chain);
    return true;
}

// A surface of a lost device stays without a swapchain until the platform adds it to the device that replaces the lost one.
void Device::openChain(SurfaceChain& chain) try {
    const Surface& target = *chain.surface;
    if (isLost() || target.size.width <= 0 || target.size.height <= 0) {
        return;
    }

    chain.swapchain = std::make_unique<direct3d::Swapchain>(*factory.Get(), *device.Get(), target, extendedRange);
    makeSwapchainTargets(chain);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The pass of extended range compiles once, when the device is made, and keeps the scale of the white in a constant buffer that each swapchain writes before its pass.
void Device::makeExtendedRangePass() {
    swapchainColor = direct3d::ExtendedRange::kColor;
    const direct3d::Bytecode vertexCode = compiler->compile(direct3d::ExtendedRange::getVertexStage(), direct3d::ExtendedRange::kLabel);
    const direct3d::Bytecode fragmentCode = compiler->compile(direct3d::ExtendedRange::getFragmentStage(), direct3d::ExtendedRange::kLabel);
    HResult::check(device->CreateVertexShader(vertexCode.getData(), vertexCode.getSize(), nullptr, extendedVertex.GetAddressOf()), "create the vertex shader of the pass of extended range");
    HResult::check(device->CreatePixelShader(fragmentCode.getData(), fragmentCode.getSize(), nullptr, extendedFragment.GetAddressOf()), "create the pixel shader of the pass of extended range");

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = direct3d::ExtendedRange::kConstants * sizeof(float);
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    HResult::check(device->CreateBuffer(&desc, nullptr, extendedConstants.GetAddressOf()), "create the constants of the pass of extended range");
    setName(*extendedConstants.Get(), "haylen-extended-range");
}

// The pass sets its own shaders, states and views, and the bound state records them, so the next draws of the device set theirs again.
void Device::showExtendedRange(SurfaceChain& chain) {
    chain.swapchain->followMonitor();
    const std::array<float, direct3d::ExtendedRange::kConstants> constants{chain.swapchain->getWhiteScale(), 0.0F, 0.0F, 0.0F};
    context->UpdateSubresource(extendedConstants.Get(), 0, nullptr, constants.data(), 0, 0);

    unbindTextures();
    ID3D11RenderTargetView* backBuffer = chain.backBufferView.Get();
    context->OMSetRenderTargets(1, &backBuffer, nullptr);
    setViewportAndScissor(chain.swapchain->getSize().width, chain.swapchain->getSize().height);

    bound.pipeline = 0;
    bound.layout = nullptr;
    bound.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    bound.vertex = extendedVertex.Get();
    bound.fragment = extendedFragment.Get();
    bound.blend = nullptr;
    bound.rasterizer = nullptr;
    bound.depthStencil = nullptr;
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(bound.topology);
    context->VSSetShader(bound.vertex, nullptr, 0);
    context->PSSetShader(bound.fragment, nullptr, 0);
    context->OMSetBlendState(nullptr, blendColor.data(), D3D11_DEFAULT_SAMPLE_MASK);
    context->RSSetState(nullptr);
    context->OMSetDepthStencilState(nullptr, stencilReference);

    ID3D11Buffer* buffer = extendedConstants.Get();
    ID3D11ShaderResourceView* source = chain.extendedSource.Get();
    context->PSSetConstantBuffers(0, 1, &buffer);
    context->PSSetShaderResources(0, 1, &source);
    context->Draw(3, 0);

    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none);
    context->OMSetRenderTargets(0, nullptr, nullptr);
}

void Device::makeSwapchainTargets(SurfaceChain& chain) {
    ComPtr<ID3D11Texture2D> backBuffer;
    HResult::check(chain.swapchain->get().GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf())), "reach the buffer of the swapchain");
    HResult::check(device->CreateRenderTargetView(backBuffer.Get(), nullptr, chain.backBufferView.GetAddressOf()), "create the view of the swapchain");

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(chain.swapchain->getSize().width);
    desc.Height = static_cast<UINT>(chain.swapchain->getSize().height);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;

    // A swapchain of extended range shows the image that its passes draw into, or that their samples resolve into, through the pass of extended range.
    if (extendedRange) {
        desc.Format = direct3d::ExtendedRange::kColor;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        HResult::check(device->CreateTexture2D(&desc, nullptr, chain.extendedColor.GetAddressOf()), "create the color of extended range of the swapchain");
        HResult::check(device->CreateRenderTargetView(chain.extendedColor.Get(), nullptr, chain.extendedView.GetAddressOf()), "create the view of the color of extended range of the swapchain");
        HResult::check(device->CreateShaderResourceView(chain.extendedColor.Get(), nullptr, chain.extendedSource.GetAddressOf()), "create the source of the color of extended range of the swapchain");
        setName(*chain.extendedColor.Get(), "haylen-swapchain-extended");
    }

    // Flip model swapchains hold one sample, so a multisampled window draws into a texture of its own that resolves into the swapchain when the frame is presented.
    desc.SampleDesc.Count = static_cast<UINT>(swapchainSampleCount);
    if (desc.SampleDesc.Count > 1) {
        desc.Format = swapchainColor;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        HResult::check(device->CreateTexture2D(&desc, nullptr, chain.multisampleColor.GetAddressOf()), "create the multisampled color of the swapchain");
        HResult::check(device->CreateRenderTargetView(chain.multisampleColor.Get(), nullptr, chain.multisampleView.GetAddressOf()), "create the view of the multisampled color of the swapchain");
        setName(*chain.multisampleColor.Get(), "haylen-swapchain-color");
    }

    if (!capabilities.windowDepth) {
        return;
    }

    desc.Format = Formats::getDepthFormat(Formats::kSwapchainDepthFormat);
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ComPtr<ID3D11Texture2D> depth;
    HResult::check(device->CreateTexture2D(&desc, nullptr, depth.GetAddressOf()), "create the depth and stencil of the swapchain");
    HResult::check(device->CreateDepthStencilView(depth.Get(), nullptr, chain.depthView.GetAddressOf()), "create the view of the depth and stencil of the swapchain");
    setName(*depth.Get(), "haylen-swapchain-depth");
}

void Device::releaseSwapchainTargets(SurfaceChain& chain) {
    chain.backBufferView.Reset();
    chain.extendedSource.Reset();
    chain.extendedView.Reset();
    chain.extendedColor.Reset();
    chain.multisampleView.Reset();
    chain.multisampleColor.Reset();
    chain.depthView.Reset();
}

// The context lets go of the views before the swapchain goes, so its window takes another swapchain at once.
void Device::releaseChain(SurfaceChain& chain) {
    context->OMSetRenderTargets(0, nullptr, nullptr);
    releaseSwapchainTargets(chain);
    chain.swapchain.reset();
    context->Flush();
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

// A render target sampled by one pass is drawn by a later one, and the context refuses to bind an image both ways, so a pass and a compute pass start with no texture or storage buffer bound.
void Device::unbindTextures() {
    static constexpr std::array<ID3D11ShaderResourceView*, direct3d::ShaderRegisters::kShaderResources> kNone{};
    if (bound.textureEnds[0] > 0) {
        context->VSSetShaderResources(0, bound.textureEnds[0], kNone.data());
    }

    if (bound.textureEnds[1] > 0) {
        context->PSSetShaderResources(0, bound.textureEnds[1], kNone.data());
    }

    if (bound.textureEnds[2] > 0) {
        context->CSSetShaderResources(0, bound.textureEnds[2], kNone.data());
    }

    bound.textures = {};
    bound.textureEnds = {};
}

// The context binds no resource as an input and an unordered access view at once and silently empties the registers of the older one, so each dispatch binds its resources to empty registers and sees what the dispatches before it wrote.
void Device::unbindComputeResources() {
    static constexpr std::array<ID3D11ShaderResourceView*, direct3d::ShaderRegisters::kShaderResources> kNone{};
    unbindUnorderedViews();
    if (bound.textureEnds[2] > 0) {
        context->CSSetShaderResources(0, bound.textureEnds[2], kNone.data());
    }

    bound.textures[2] = {};
    bound.textureEnds[2] = 0;
}

// The dispatches may write the vertices and the indices that an earlier draw read, whose bindings the context would empty.
void Device::unbindVertexInputs() {
    static constexpr std::array<ID3D11Buffer*, kMaxVertexBuffers> kNone{};
    static constexpr std::array<UINT, kMaxVertexBuffers> kZeros{};
    context->IASetVertexBuffers(0, static_cast<UINT>(kNone.size()), kNone.data(), kZeros.data(), kZeros.data());
    context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    bound.vertexBuffers = {};
    bound.indexBuffer = nullptr;
}

// The blend color and the stencil reference belong to the states that the next pipeline sets, so forgetting those states gives the pass the default ones.
void Device::resetPassState() noexcept {
    blendColor = {};
    stencilReference = 0;
    bound.pipeline = 0;
    bound.blend = nullptr;
    bound.depthStencil = nullptr;
}

void Device::setViewportAndScissor(int width, int height) {
    const D3D11_VIEWPORT viewport{.TopLeftX = 0.0F, .TopLeftY = 0.0F, .Width = static_cast<float>(width), .Height = static_cast<float>(height), .MinDepth = 0.0F, .MaxDepth = 1.0F};
    const D3D11_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};
    context->RSSetViewports(1, &viewport);
    context->RSSetScissorRects(1, &scissor);
}

// The rules check the pass before the device records anything, and a pass whose recording fails closes again, so it leaves no pass open. The surfaces beyond the window draw with the samples of the window.
void Device::beginPass(const PassDesc& desc) try {
    if (isLost()) {
        return;
    }

    const std::optional<int> samples = findChain(desc.surface) != nullptr ? std::optional<int>(swapchainSampleCount) : std::nullopt;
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

void Device::recordPass(const PassDesc& desc, const PassRules::Extent& extent) {
    openFrame();
    pass = {};
    skipping = false;
    unbindTextures();
    resetPassState();

    if (desc.colors.empty() && !desc.depthStencil) {
        beginSwapchainPass(desc);
    } else {
        beginOffscreenPass(desc, extent);
    }

    if (annotation != nullptr && !desc.label.empty()) {
        annotation->BeginEvent(markerText.convert(desc.label));
        pass.labeled = true;
    }
}

void Device::beginSwapchainPass(const PassDesc& desc) {
    SurfaceChain& chain = requireChain(desc.surface);
    skipping = !prepareSwapchain(chain);
    if (skipping) {
        return;
    }

    chain.presentPending = true;
    timer->beginPass(*context.Get(), desc.label, false);
    ID3D11RenderTargetView* drawn = chain.extendedView != nullptr ? chain.extendedView.Get() : chain.backBufferView.Get();
    pass.colors[0] = chain.multisampleView != nullptr ? chain.multisampleView.Get() : drawn;
    pass.colorCount = 1;
    pass.depthStencil = chain.depthView.Get();
    context->OMSetRenderTargets(1, pass.colors.data(), pass.depthStencil);

    if (desc.load == Load::Clear) {
        const std::array<float, 4> clear{desc.clear.r, desc.clear.g, desc.clear.b, desc.clear.a};
        context->ClearRenderTargetView(pass.colors[0], clear.data());
        if (pass.depthStencil != nullptr) {
            context->ClearDepthStencilView(pass.depthStencil, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, desc.clearDepth, desc.clearStencil);
        }
    } else if (desc.load == Load::DontCare) {
        context->DiscardView(pass.colors[0]);
        if (pass.depthStencil != nullptr) {
            context->DiscardView(pass.depthStencil);
        }
    }

    pass.width = chain.swapchain->getSize().width;
    pass.height = chain.swapchain->getSize().height;
    pass.samples = swapchainSampleCount;
    setViewportAndScissor(pass.width, pass.height);
}

void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    timer->beginPass(*context.Get(), desc.label, false);
    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorAttachment& color = desc.colors[index];
        ImageRecord& image = images.get(color.image.id);
        ID3D11RenderTargetView* view = getAttachment(image, color.mipLevel, color.layer).color.Get();
        pass.colors[index] = view;
        pass.discardColors[index] = color.store == Store::Discard;

        if (color.load == Load::Clear) {
            const std::array<float, 4> clear{color.clear.r, color.clear.g, color.clear.b, color.clear.a};
            context->ClearRenderTargetView(view, clear.data());
        } else if (color.load == Load::DontCare) {
            context->DiscardView(view);
        }

        if (color.resolve.isValid()) {
            const ImageRecord& resolve = images.get(color.resolve.id);
            const UINT source = getSubresource(image.description, color.mipLevel, color.layer);
            const UINT destination = getSubresource(resolve.description, color.resolveMipLevel, color.resolveLayer);
            pass.resolves[index] = {.source = image.resource.Get(), .sourceSubresource = source, .destination = resolve.resource.Get(), .destinationSubresource = destination, .format = Formats::getViewFormat(image.description.format)};
        }
    }

    pass.colorCount = static_cast<UINT>(desc.colors.size());

    if (desc.depthStencil) {
        const DepthStencilAttachment& attachment = *desc.depthStencil;
        ImageRecord& image = images.get(attachment.image.id);
        pass.depthStencil = getAttachment(image, attachment.mipLevel, attachment.layer).depth.Get();
        const bool stencil = ImageInfo::hasStencil(image.description.format);
        pass.discardDepthStencil = attachment.depthStore == Store::Discard && (!stencil || attachment.stencilStore == Store::Discard);

        UINT clear = attachment.depthLoad == Load::Clear ? static_cast<UINT>(D3D11_CLEAR_DEPTH) : 0U;
        clear |= stencil && attachment.stencilLoad == Load::Clear ? static_cast<UINT>(D3D11_CLEAR_STENCIL) : 0U;
        if (clear != 0) {
            context->ClearDepthStencilView(pass.depthStencil, clear, attachment.clearDepth, attachment.clearStencil);
        } else if (attachment.depthLoad == Load::DontCare && (!stencil || attachment.stencilLoad == Load::DontCare)) {
            context->DiscardView(pass.depthStencil);
        }
    }

    const Image sampled = desc.colors.empty() ? desc.depthStencil->image : desc.colors.front().image;
    pass.width = extent.width;
    pass.height = extent.height;
    pass.samples = images.get(sampled.id).description.sampleCount;
    context->OMSetRenderTargets(pass.colorCount, pass.colors.data(), pass.depthStencil);
    setViewportAndScissor(extent.width, extent.height);
}

Device::Attachment& Device::getAttachment(ImageRecord& image, int mipLevel, int layer) {
    for (Attachment& attachment : image.attachments) {
        if (attachment.mipLevel == mipLevel && attachment.layer == layer) {
            return attachment;
        }
    }

    // The view joins the attachments of the image only once it exists, so a view that fails to be made leaves nothing behind.
    Attachment attachment{.mipLevel = mipLevel, .layer = layer};
    const auto mip = static_cast<UINT>(mipLevel);
    const auto slice = static_cast<UINT>(layer);
    const ImageRules::Description& description = image.description;
    const bool multisampled = description.sampleCount > 1;

    // A depth stencil view of an array, a cube or a cube array writes one of its layers or faces at a mip level.
    if (description.kind == ImageKind::DepthStencil) {
        D3D11_DEPTH_STENCIL_VIEW_DESC view{};
        view.Format = Formats::getDepthFormat(description.format);
        if (description.type == TextureType::Flat) {
            view.ViewDimension = multisampled ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D;
            view.Texture2D.MipSlice = mip;
        } else {
            view.ViewDimension = multisampled ? D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY : D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
            if (multisampled) {
                view.Texture2DMSArray = {.FirstArraySlice = slice, .ArraySize = 1};
            } else {
                view.Texture2DArray = {.MipSlice = mip, .FirstArraySlice = slice, .ArraySize = 1};
            }
        }

        HResult::check(device->CreateDepthStencilView(image.resource.Get(), &view, attachment.depth.GetAddressOf()), "create the depth stencil view of a pass");
        return image.attachments.emplace_back(std::move(attachment));
    }

    D3D11_RENDER_TARGET_VIEW_DESC view{};
    view.Format = Formats::getViewFormat(description.format);
    switch (description.type) {
    case TextureType::Flat:
        view.ViewDimension = multisampled ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D;
        view.Texture2D.MipSlice = mip;
        break;
    case TextureType::Array:
    case TextureType::Cube:
    case TextureType::CubeArray:
        view.ViewDimension = multisampled ? D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY : D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
        if (multisampled) {
            view.Texture2DMSArray = {.FirstArraySlice = slice, .ArraySize = 1};
        } else {
            view.Texture2DArray = {.MipSlice = mip, .FirstArraySlice = slice, .ArraySize = 1};
        }

        break;
    case TextureType::Volume:
        view.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
        view.Texture3D = {.MipSlice = mip, .FirstWSlice = slice, .WSize = 1};
        break;
    }

    HResult::check(device->CreateRenderTargetView(image.resource.Get(), &view, attachment.color.GetAddressOf()), "create the render target view of a pass");
    return image.attachments.emplace_back(std::move(attachment));
}

void Device::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (skipping) {
        return;
    }

    const D3D11_VIEWPORT viewport{.TopLeftX = pixels.x, .TopLeftY = pixels.y, .Width = pixels.width, .Height = pixels.height, .MinDepth = 0.0F, .MaxDepth = 1.0F};
    context->RSSetViewports(1, &viewport);
}

void Device::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (skipping) {
        return;
    }

    const D3D11_RECT scissor{.left = std::lround(pixels.x), .top = std::lround(pixels.y), .right = std::lround(pixels.x + pixels.width), .bottom = std::lround(pixels.y + pixels.height)};
    context->RSSetScissorRects(1, &scissor);
}

void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    rules.requirePass();
    const PipelineRecord& record = pipelines.get(pipeline.id);
    rules.applyPipeline(pipeline, record.description);
    if (bundles.record(pipeline)) {
        return;
    }

    blocksApplied = {};

    if (skipping || bound.pipeline == pipeline.id) {
        return;
    }

    bound.pipeline = pipeline.id;
    bound.indexed = record.indexFormat != DXGI_FORMAT_UNKNOWN;

    if (bound.layout != record.layout.Get()) {
        bound.layout = record.layout.Get();
        context->IASetInputLayout(bound.layout);
    }

    if (bound.topology != record.topology) {
        bound.topology = record.topology;
        context->IASetPrimitiveTopology(bound.topology);
    }

    if (bound.vertex != record.vertex.Get()) {
        bound.vertex = record.vertex.Get();
        context->VSSetShader(bound.vertex, nullptr, 0);
    }

    if (bound.fragment != record.fragment.Get()) {
        bound.fragment = record.fragment.Get();
        context->PSSetShader(bound.fragment, nullptr, 0);
    }

    if (bound.blend != record.blend.Get()) {
        bound.blend = record.blend.Get();
        context->OMSetBlendState(bound.blend, blendColor.data(), D3D11_DEFAULT_SAMPLE_MASK);
    }

    if (bound.rasterizer != record.rasterizer.Get()) {
        bound.rasterizer = record.rasterizer.Get();
        context->RSSetState(bound.rasterizer);
    }

    if (bound.depthStencil != record.depthStencil.Get()) {
        bound.depthStencil = record.depthStencil.Get();
        context->OMSetDepthStencilState(bound.depthStencil, stencilReference);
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

    std::array<ID3D11Buffer*, kMaxVertexBuffers> vertexBuffers{};
    std::array<UINT, kMaxVertexBuffers> offsets{};
    bool changed = false;
    for (std::size_t index = 0; index < bufferCount; ++index) {
        const BufferRecord& buffer = buffers.get(bindings.vertexBuffers[index].id);
        vertexBuffers[index] = buffer.buffer.Get();
        offsets[index] = static_cast<UINT>(bindings.vertexOffsets[index]);
        changed = changed || vertexBuffers[index] != bound.vertexBuffers[index] || offsets[index] != bound.vertexOffsets[index] || pipeline.strides[index] != bound.vertexStrides[index];
    }

    if (changed) {
        context->IASetVertexBuffers(0, bufferCount, vertexBuffers.data(), pipeline.strides.data(), offsets.data());
        bound.vertexBuffers = vertexBuffers;
        bound.vertexOffsets = offsets;
        bound.vertexStrides = pipeline.strides;
    }

    if (pipeline.indexFormat != DXGI_FORMAT_UNKNOWN) {
        const BufferRecord& buffer = buffers.get(bindings.indexBuffer.id);
        ID3D11Buffer* index = buffer.buffer.Get();
        const auto offset = static_cast<UINT>(bindings.indexOffset);
        if (index != bound.indexBuffer || offset != bound.indexOffset || pipeline.indexFormat != bound.indexFormat) {
            context->IASetIndexBuffer(index, pipeline.indexFormat, offset);
            bound.indexBuffer = index;
            bound.indexOffset = offset;
            bound.indexFormat = pipeline.indexFormat;
        }
    }

    bindUniformBuffers(pipeline, bindings.uniformBuffers);
    applyStorageBuffers(pipeline, bindings.storageBuffers);
    applyTextures(pipeline, bindings.textures);
    applyFrames(pipeline, bindings.textures);
    applySamplers(pipeline, bindings.samplers);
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

// A block reads the range of the uniform buffer that the bindings name at its slot, which `applyUniforms` never fed since the pipeline, and the ring of uniforms feeds the other blocks.
void Device::bindUniformBuffers(const PipelineRecord& pipeline, std::span<const BufferRange> ranges) {
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const std::optional<BlockRegister>& block = pipeline.blocks[slot];
        const BufferRange& range = ranges[slot];
        if (!block || !range.buffer.isValid()) {
            continue;
        }

        const BufferRecord& buffer = buffers.get(range.buffer.id);
        bindBlock(*block, buffer.buffer.Get(), static_cast<UINT>(range.offset));
    }
}

// A storage buffer is never a stream, so its raw view reads its one buffer whole.
void Device::applyStorageBuffers(const PipelineRecord& pipeline, std::span<const Buffer> boundBuffers) {
    for (const Register& storage : pipeline.storageBuffers) {
        const BufferRecord& record = buffers.get(boundBuffers[static_cast<std::size_t>(storage.slot)].id);
        bindShaderResource(storage, record.storageView.Get());
    }
}

void Device::applyTextures(const PipelineRecord& pipeline, std::span<const Image> boundImages) {
    for (const Register& texture : pipeline.textures) {
        const ImageRecord& image = images.get(boundImages[static_cast<std::size_t>(texture.slot)].id);
        bindShaderResource(texture, image.view.Get());
    }
}

// The chroma of a frame of video, or the one plane of any other image, and the conversion of the image reach the slots of each stream frame, so the program samples the frame in colors.
void Device::applyFrames(const PipelineRecord& pipeline, std::span<const Image> boundImages) {
    for (const FrameRegister& frame : pipeline.frames) {
        const ImageRecord& image = images.get(boundImages[static_cast<std::size_t>(frame.texture)].id);
        bindShaderResource(frame.chroma, image.chromaView ? image.chromaView.Get() : image.view.Get());

        const FrameConversion::Block conversion = FrameConversion::make(image.description);
        writeBlock(pipeline, frame.conversion, std::span<const std::byte>(conversion.data(), pipeline.blocks[frame.conversion]->size));
    }
}

void Device::bindShaderResource(const Register& resource, ID3D11ShaderResourceView* view) {
    ID3D11ShaderResourceView*& held = bound.textures[resource.stage][resource.number];
    if (held == view) {
        return;
    }

    held = view;
    bound.textureEnds[resource.stage] = std::max(bound.textureEnds[resource.stage], resource.number + 1);

    switch (resource.stage) {
    case 0:
        context->VSSetShaderResources(resource.number, 1, &view);
        break;
    case 1:
        context->PSSetShaderResources(resource.number, 1, &view);
        break;
    default:
        context->CSSetShaderResources(resource.number, 1, &view);
        break;
    }
}

void Device::applySamplers(const PipelineRecord& pipeline, std::span<const Sampler> boundSamplers) {
    for (const Register& sampler : pipeline.samplers) {
        ID3D11SamplerState* state = samplers.get(boundSamplers[static_cast<std::size_t>(sampler.slot)].id).state.Get();
        ID3D11SamplerState*& held = bound.samplers[sampler.stage][sampler.number];
        if (held == state) {
            continue;
        }

        held = state;

        switch (sampler.stage) {
        case 0:
            context->VSSetSamplers(sampler.number, 1, &state);
            break;
        case 1:
            context->PSSetSamplers(sampler.number, 1, &state);
            break;
        default:
            context->CSSetSamplers(sampler.number, 1, &state);
            break;
        }
    }
}

// Each draw reads its uniforms from its own window of the ring.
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

// The ring of constants may start over, which leaves the windows of the blocks written before in the old buffer, so the bytes of every block of the pipeline go into the new one too.
void Device::writeBlock(const PipelineRecord& pipeline, std::size_t index, std::span<const std::byte> data) {
    blockBytes[index].assign(data.begin(), data.end());
    blocksApplied[index] = true;

    const UploadRing::Piece piece = uniforms->write(*context.Get(), data);
    bindBlock(*pipeline.blocks[index], uniforms->get(), piece.offset);

    if (piece.restarted) {
        rewriteBlocks(pipeline, index);
    }
}

// Direct3D 11.1 binds a window of a constant buffer by its offset in constants of 16 bytes, a multiple of 16 constants.
void Device::bindBlock(const BlockRegister& block, ID3D11Buffer* buffer, UINT offset) {
    const UINT first = offset / 16;
    const UINT count = (block.size + kUniformAlignment - 1) / kUniformAlignment * (kUniformAlignment / 16);
    if (block.stages.vertex) {
        context->VSSetConstantBuffers1(block.number, 1, &buffer, &first, &count);
    }
    if (block.stages.fragment) {
        context->PSSetConstantBuffers1(block.number, 1, &buffer, &first, &count);
    }
    if (block.stages.compute) {
        context->CSSetConstantBuffers1(block.number, 1, &buffer, &first, &count);
    }
}

// A ring that started over hands the GPU a fresh copy of its buffer, which lacks the other blocks that the next draw reads, so they go into it again.
void Device::rewriteBlocks(const PipelineRecord& pipeline, std::size_t written) {
    for (std::size_t index = 0; index < kMaxBlocks; ++index) {
        if (index == written || !blocksApplied[index]) {
            continue;
        }

        const UploadRing::Piece piece = uniforms->write(*context.Get(), blockBytes[index]);
        bindBlock(*pipeline.blocks[index], uniforms->get(), piece.offset);
    }
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    stencilReference = value;
    if (!skipping && bound.depthStencil != nullptr) {
        context->OMSetDepthStencilState(bound.depthStencil, stencilReference);
    }
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    blendColor = {value.r, value.g, value.b, value.a};
    if (!skipping && bound.blend != nullptr) {
        context->OMSetBlendState(bound.blend, blendColor.data(), D3D11_DEFAULT_SAMPLE_MASK);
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

    if (bound.indexed) {
        context->DrawIndexedInstanced(static_cast<UINT>(count), static_cast<UINT>(instances), static_cast<UINT>(first), 0, 0);
        return;
    }

    context->DrawInstanced(static_cast<UINT>(count), static_cast<UINT>(instances), static_cast<UINT>(first), 0);
}

// Direct3D 11 reads one record of arguments for each draw, in the layout of `D3D11_DRAW_INSTANCED_INDIRECT_ARGS` and `D3D11_DRAW_INDEXED_INSTANCED_INDIRECT_ARGS`, so the records run one command each.
void Device::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    const BufferRecord& arguments = buffers.get(indirect.arguments.id);
    const BufferRules::Description* count = indirect.countBuffer.isValid() ? &buffers.get(indirect.countBuffer.id).description : nullptr;
    rules.drawIndirect(indirect, arguments.description, count, capabilities);
    if (bundles.record(indirect)) {
        return;
    }

    if (skipping) {
        return;
    }

    const std::size_t stride = BufferRules::getDrawStride(indirect, bound.indexed);
    for (int record = 0; record < indirect.count; ++record) {
        const auto offset = static_cast<UINT>(indirect.offset + (static_cast<std::size_t>(record) * stride));
        if (bound.indexed) {
            context->DrawIndexedInstancedIndirect(arguments.buffer.Get(), offset);
        } else {
            context->DrawInstancedIndirect(arguments.buffer.Get(), offset);
        }
    }
}

// Resolving reads the multisampled attachment, so the discards that tile GPUs skip writing back come after it.
void Device::endPass() {
    if (isLost()) {
        return;
    }

    rules.endPass();
    if (!skipping) {
        for (UINT index = 0; index < pass.colorCount; ++index) {
            const PassState::Resolve& resolve = pass.resolves[index];
            if (resolve.source != nullptr) {
                context->ResolveSubresource(resolve.destination, resolve.destinationSubresource, resolve.source, resolve.sourceSubresource, resolve.format);
            }

            if (pass.discardColors[index]) {
                context->DiscardView(pass.colors[index]);
            }
        }

        if (pass.discardDepthStencil) {
            context->DiscardView(pass.depthStencil);
        }

        timer->endPass(*context.Get());
    }

    if (pass.labeled) {
        annotation->EndEvent();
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
    openQuery = record.getQuery(frameIndex, static_cast<std::uint32_t>(index));
    context->Begin(openQuery.Get());
    record.results.run(frameIndex, index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(rules.endOcclusionQuery());
    context->End(openQuery.Get());
    openQuery.Reset();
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

// A compute pass binds no render target, since the context refuses to bind an image as a render target and an unordered access view at once, and Direct3D 11 orders the writes of each dispatch before the dispatches, passes and copies after it.
void Device::beginComputePass(std::string_view label) try {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, capabilities);
    openFrame();
    pass = {};
    skipping = false;
    unbindTextures();
    unbindVertexInputs();
    context->OMSetRenderTargets(0, nullptr, nullptr);
    timer->beginPass(*context.Get(), label, true);
    if (annotation != nullptr && !label.empty()) {
        annotation->BeginEvent(markerText.convert(label));
        pass.labeled = true;
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const PipelineRecord& record = pipelines.get(pipeline.id);
    rules.applyComputePipeline(pipeline, record.description);
    bound.pipeline = pipeline.id;
    if (bound.compute != record.compute.Get()) {
        bound.compute = record.compute.Get();
        context->CSSetShader(bound.compute, nullptr, 0);
    }
}

void Device::applyComputeBindings(const ComputeBindings& bindings) try {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    const PipelineRecord& pipeline = pipelines.get(bound.pipeline);
    unbindComputeResources();
    bindUniformBuffers(pipeline, bindings.uniformBuffers);
    applyStorageBuffers(pipeline, bindings.storageBuffers);
    applyTextures(pipeline, bindings.textures);
    applySamplers(pipeline, bindings.samplers);
    bindUnorderedViews(pipeline, bindings);
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// The writable storage buffers and the storage images of the program bind as the unordered access views of their registers, which a register the program leaves out keeps empty.
void Device::bindUnorderedViews(const PipelineRecord& pipeline, const ComputeBindings& bindings) {
    std::array<ID3D11UnorderedAccessView*, direct3d::ShaderRegisters::kUnorderedRegisters> views{};
    UINT end = 0;
    for (const Register& storage : pipeline.writableBuffers) {
        views[storage.number] = buffers.get(bindings.storageBuffers[static_cast<std::size_t>(storage.slot)].id).writableView.Get();
        end = std::max(end, storage.number + 1);
    }

    for (const Register& image : pipeline.storageImages) {
        const StorageImage& storage = bindings.storageImages[static_cast<std::size_t>(image.slot)];
        views[image.number] = getStorageView(images.get(storage.image.id), storage.mipLevel);
        end = std::max(end, image.number + 1);
    }

    if (end > 0) {
        context->CSSetUnorderedAccessViews(0, end, views.data(), nullptr);
    }

    bound.unorderedEnd = end;
}

void Device::unbindUnorderedViews() {
    static constexpr std::array<ID3D11UnorderedAccessView*, direct3d::ShaderRegisters::kUnorderedRegisters> kNone{};
    if (bound.unorderedEnd > 0) {
        context->CSSetUnorderedAccessViews(0, bound.unorderedEnd, kNone.data(), nullptr);
    }

    bound.unorderedEnd = 0;
}

void Device::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    rules.dispatch(x, y, z, capabilities);
    if (x == 0 || y == 0 || z == 0) {
        return;
    }

    context->Dispatch(static_cast<UINT>(x), static_cast<UINT>(y), static_cast<UINT>(z));
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.dispatchIndirect(buffer, record.description, offset);
    context->DispatchIndirect(record.buffer.Get(), static_cast<UINT>(offset));
}

// The pass leaves no unordered access view bound, so a later pass samples or draws into what the dispatches wrote.
void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    unbindUnorderedViews();
    unbindTextures();
    timer->endPass(*context.Get());
    if (pass.labeled) {
        annotation->EndEvent();
    }
}

void Device::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    if (annotation != nullptr) {
        annotation->BeginEvent(markerText.convert(name));
    }
}

void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    if (annotation != nullptr) {
        annotation->EndEvent();
    }
}

// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() try {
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

        if (chain->multisampleColor != nullptr) {
            ComPtr<ID3D11Resource> backBuffer;
            chain->backBufferView->GetResource(backBuffer.GetAddressOf());
            ID3D11Resource* resolved = chain->extendedColor != nullptr ? chain->extendedColor.Get() : backBuffer.Get();
            context->ResolveSubresource(resolved, 0, chain->multisampleColor.Get(), 0, swapchainColor);
        }

        if (chain->extendedColor != nullptr) {
            showExtendedRange(*chain);
        }
    }

    // The queries close the work of the frame before it is presented, so the time of the GPU leaves out the wait for the display.
    timer->end(*context.Get());

    // A value that the context never signals would hold the frame that waits for it, so the frames count only the values the context took.
    const HRESULT signaled = context->Signal(fence.Get(), fenceValue + 1);
    if (FAILED(signaled)) {
        loseDevice(signaled);
    } else {
        ++fenceValue;
        frameFences[frameIndex] = fenceValue;
    }

    frameIndex = (frameIndex + 1) % kFramesInFlight;
    ++frameNumber;
    frameOpen = false;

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

// The driver gives back only what no object of the context holds, so the context lets go of every bound object first, and the next draws bind their state again.
void Device::trim() {
    rules.requireNoPass();
    if (lost) {
        return;
    }

    context->ClearState();
    bound = {};

    ComPtr<IDXGIDevice3> dxgi;
    HResult::check(device.As(&dxgi), "reach the DXGI device of the GPU");
    dxgi->Trim();
}

void Device::drainMessages() {
    if (messages != nullptr) {
        messages->drain<ID3D11InfoQueue, D3D11_MESSAGE>(*infoQueue.Get(), "Direct3D 11");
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
    releaseChain(window);
    window.surface.reset();
}

int Device::chooseSamples(int asked) {
    return windowSamples.choose(asked, WindowSamples::getCounts(capabilities, PixelFormat::Bgra8, PixelFormat::Depth24Stencil8));
}

// A window that comes back with another sample count makes the attachments of every surface beyond it again, which the context let go of as the window went.
void Device::attachSurface(const Surface& target) try {
    rules.requireNoPass();
    detachSurface();
    chains.front()->surface = target;

    const int samples = chooseSamples(target.sampleCount);
    if (samples == swapchainSampleCount) {
        return;
    }

    swapchainSampleCount = samples;
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr && chain->swapchain != nullptr) {
            releaseSwapchainTargets(*chain);
            makeSwapchainTargets(*chain);
        }
    }
} catch (const CallFailure& failure) {
    takeFailure(failure);
}

// A copy keeps the dimension of its source, so the first slice of a volume reaches a staging volume of one slice.
std::unique_ptr<gpu::Device::Readback> Device::readImage(Image image, int width, int height, PixelLayout layout) try {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRecord& record = images.get(image.id);
    rules.readImage(image, record.description);
    const ImageRules::Description& description = record.description;
    ImageRules::checkReadback(description, width, height);
    openFrame();

    ComPtr<ID3D11Resource> staging;
    if (description.type == TextureType::Volume) {
        D3D11_TEXTURE3D_DESC desc{};
        desc.Width = static_cast<UINT>(width);
        desc.Height = static_cast<UINT>(height);
        desc.Depth = 1;
        desc.MipLevels = 1;
        desc.Format = Formats::getViewFormat(description.format);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture3D> volume;
        HResult::check(device->CreateTexture3D(&desc, nullptr, volume.GetAddressOf()), "find memory to read the pixels of a render target into");
        staging = volume;
    } else {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(width);
        desc.Height = static_cast<UINT>(height);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = Formats::getViewFormat(description.format);
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> flat;
        HResult::check(device->CreateTexture2D(&desc, nullptr, flat.GetAddressOf()), "find memory to read the pixels of a render target into");
        staging = flat;
    }

    const D3D11_BOX box{.left = 0, .top = 0, .front = 0, .right = static_cast<UINT>(width), .bottom = static_cast<UINT>(height), .back = 1};
    context->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, record.resource.Get(), 0, &box);
    auto copy = std::make_unique<Staging>(*device.Get(), context, std::move(staging), static_cast<std::size_t>(height), ImageInfo::getRowBytes(description.format, width));
    return std::make_unique<MappedReadback>(std::move(copy), MappedReadback::Pixels{.format = description.format, .layout = layout, .width = width, .height = height});
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return MappedReadback::lostImage();
}

// The copy follows the commands that the context holds, which hold the frames committed before it.
std::unique_ptr<gpu::Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) try {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.readBuffer(buffer, record.description);
    BufferRules::checkRead(record.description, offset, size);
    openFrame();

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = static_cast<UINT>(size);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> staging;
    HResult::check(device->CreateBuffer(&desc, nullptr, staging.GetAddressOf()), "find memory to read the bytes of a buffer into");

    const D3D11_BOX box{.left = static_cast<UINT>(offset), .top = 0, .front = 0, .right = static_cast<UINT>(offset + size), .bottom = 1, .back = 1};
    context->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, record.buffer.Get(), 0, &box);
    auto copy = std::make_unique<Staging>(*device.Get(), context, std::move(staging), 1, size);
    return std::make_unique<MappedReadback>(std::move(copy), size);
} catch (const CallFailure& failure) {
    takeFailure(failure);
    return MappedReadback::lostBuffer();
}

// A surface beyond the window draws through the pipelines of the swapchain, so its attachments take the samples of the window, and it makes its swapchain now, so a surface that Direct3D 11 cannot draw into fails at once.
int Device::addSurface(const Surface& added) {
    rules.requireNoPass();
    auto chain = std::make_unique<SurfaceChain>(SurfaceChain{.surface = added});
    openChain(*chain);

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

void Device::removeSurface(int number) {
    rules.releaseSurface(number);
    SurfaceChain& chain = requireAddedChain(number);

    releaseChain(chain);
    chains[static_cast<std::size_t>(number)].reset();
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return capture.getSupport();
}

gpu::Device::DynamicRange Device::getDynamicRange() const {
    if (extendedRange || !extendedRangeAsked) {
        return {.extended = extendedRange};
    }

    return {.missing = "The driver of the GPU shows no swapchain of half floats in linear light, which Windows needs for extended range, so the windows of the Direct3D 11 device show standard range."};
}

// Windows shows colors beyond sRGB only from swapchains of linear light, whose colors of sRGB below 0 and above 1 hold the colors of Display P3, so a window of standard range shows sRGB.
gpu::Device::Gamut Device::getGamut() const {
    if (!displayP3Asked) {
        return {};
    }

    if (extendedRange) {
        return {.displayP3 = true};
    }

    return {.missing = "Windows shows the colors of Display P3 only through a swapchain of extended range, so a window of standard range of the Direct3D 11 device shows the colors of sRGB. Set \"window.dynamicRange\" to \"extended\" in \"haylen.json\" for them."};
}

void Device::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path Device::endCapture() {
    return capture.end(rules);
}

} // namespace haylen::gpu::d3d11
