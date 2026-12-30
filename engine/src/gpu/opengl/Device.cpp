#include "gpu/opengl/Device.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/DriverIssues.hpp"
#include "gpu/FrameConversion.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/GpuWait.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/MobileSystem.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/opengl/GlxConfig.hpp"
#include "gpu/opengl/Staging.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/GlContext.hpp"

namespace haylen::gpu::opengl {

std::unique_ptr<gpu::Device> Device::create(Api flavour, const std::optional<Surface>& surface, const DeviceOptions& options) {
    if (!surface || surface->kind != SurfaceKind::Gl || surface->gl == nullptr) {
        throw std::runtime_error("The OpenGL device draws through an OpenGL context, and the platform gave it no surface with one.");
    }

    auto device = std::make_unique<Device>(flavour, *surface, options);
    DeviceRequestList requests(options.requests);
    device->checkVersion(flavour, requests);

    if (options.displayP3) {
        device->displayP3Asked = true;
        device->displayP3Missing = surface->gl->showDisplayP3();
    }

    device->configureWindowFrames();
    return device;
}

// The context exists before the device, so a version that a required request does not take fails the device, and the platform tries the next graphics API.
void Device::checkVersion(Api flavour, DeviceRequestList& requests) const {
    const Gl::Features& features = gl.getFeatures();
    const DeviceRequest::Version version{.major = features.majorVersion, .minor = features.minorVersion};
    const char* named = flavour == Api::OpenGl ? "OpenGL" : flavour == Api::OpenGlEs ? "OpenGL ES" : "WebGL";
    requests.requireVersion(version, named);
}

std::shared_ptr<Context> Device::makeContext(Api flavour, const Surface& surface, const DeviceOptions& options) {
    surface.gl->makeCurrent();
    auto made = std::make_shared<Context>();
    made->gl.load(*surface.gl, flavour);
    made->state.reset();
    made->window = surface.gl;
    made->losses = surface.gl->getLossCount();

    // A driver that hands over no programs, such as every browser, or that refuses them afterwards compiles them in every run.
    const PipelineFile::Driver driver{.api = flavour, .adapter = std::format("{} {}", made->gl.getString(Gl::kVendor), made->gl.getString(Gl::kRenderer)), .version = made->gl.getString(Gl::kVersion)};
    const std::string renderer = made->gl.getString(Gl::kRenderer);
    const bool refused = DriverIssues::find({.api = flavour, .renderer = renderer, .version = driver.version}, DriverIssues::Issue::RefusesKeptPrograms).has_value();
    made->code.emplace(made->gl.getFeatures().programBinary && !refused ? options.pipelineCache : std::nullopt, driver);
    return made;
}

Device::Device(Api flavour, const Surface& surface, const DeviceOptions& options) : context(makeContext(flavour, surface, options)), gl(context->gl), state(context->state), api(flavour), surfaceContext(surface.gl), surfaceSize(surface.size), surfaceAttached(true), surfaceVsync(surface.vsync), surfaceTransparent(surface.transparent), adapterName(gl.getString(Gl::kRenderer)), debug(gl, options.validation), timer(*context), uniformRing(*context, kFramesInFlight, readUniformAlignment(gl)), framebuffers(*context) {
    gl.pixelStorei(Gl::kPackAlignment, 1);
    gl.pixelStorei(Gl::kUnpackAlignment, 1);

    if (gl.isDesktop()) {
        gl.enable(Gl::kProgramPointSize);
        gl.enable(Gl::kTextureCubeMapSeamless);
    }

    if (!gl.isWeb()) {
        ring = std::make_unique<UploadRing>(*context, kFramesInFlight);
    }

    surfaceContext->setSwapInterval(surface.vsync ? 1 : 0);
    frameBuffers = std::make_unique<HardwareBuffers>(*context);
    applyDriverIssues();
    readCapabilities();
    surfaceSamples = windowSamples.choose(surface.sampleCount, WindowSamples::getCounts(capabilities, PixelFormat::Rgba8, PixelFormat::Depth24Stencil8));
    scaleDrawable(surfaceScaled, surfaceSize);
    gl.genVertexArrays(1, &uploadVertexArray);

    if (surface.transactions != nullptr) {
        windowFrames = std::make_unique<WindowFrames>(*context, *surface.transactions);
    }
}

// The parts of the device are destroyed after it and read whether the objects are gone from the context, which stops asking the window, since a readback may outlive the device.
// The images of EGL of the video frames belong to the display, so they go even when the context is lost, and the producers take their buffers back with the records once the GPU finished every frame.
Device::~Device() {
    context->lost = context->isLost();
    context->window = nullptr;
    // clang-format off
    images.forEach([&](const ImageRecord& record) {
        if (record.frameImage != nullptr) {
            frameBuffers->destroyFrame(record.frameImage);
        }
    });
    // clang-format on
    if (context->lost) {
        return;
    }

    for (std::size_t slot = 0; slot < kFramesInFlight && frameBuffers->isSupported(); ++slot) {
        waitForFrame(slot);
    }

    for (Gl::Sync& fence : frameFences) {
        if (fence != nullptr) {
            gl.deleteSync(fence);
        }
    }

    querySets.forEach([&](const QuerySetRecord& record) { gl.deleteQueries(static_cast<Gl::Sizei>(record.names.size()), record.names.data()); });
    buffers.forEach([&](const BufferRecord& record) { gl.deleteBuffers(1, &record.name); });
    samplers.forEach([&](const SamplerRecord& sampler) { gl.deleteSamplers(1, &sampler.name); });
    images.forEach([&](const ImageRecord& record) { deleteImage(record); });
    gl.deleteVertexArrays(1, &uploadVertexArray);
    if (packedBlocks != 0) {
        gl.deleteBuffers(1, &packedBlocks);
    }
}

std::uintptr_t Device::toAddress(const void* pointer) noexcept {
    return reinterpret_cast<std::uintptr_t>(pointer);
}

std::size_t Device::readUniformAlignment(const Gl& functions) {
    Gl::Int value = 0;
    functions.getIntegerv(Gl::kUniformBufferOffsetAlignment, &value);
    return static_cast<std::size_t>(value);
}

void Device::copyPixels(std::byte* destination, std::span<const std::byte> source, bool swapsRedBlue) noexcept {
    if (!swapsRedBlue) {
        std::memcpy(destination, source.data(), source.size());
        return;
    }

    for (std::size_t index = 0; index + 3 < source.size(); index += 4) {
        destination[index] = source[index + 2];
        destination[index + 1] = source[index + 1];
        destination[index + 2] = source[index];
        destination[index + 3] = source[index + 3];
    }
}

// The issues are applied before the device makes any program, since the compiling of the context follows one of them.
void Device::applyDriverIssues() {
    const std::string version = gl.getString(Gl::kVersion);
    const DriverIssues::Driver driver{.api = api, .renderer = adapterName, .version = version, .versionNumber = DriverIssues::readMesaVersion(version)};
    const std::optional<std::string_view> floatFiltering = DriverIssues::find(driver, DriverIssues::Issue::NoFloatFiltering);
    const std::optional<std::string_view> passFlushes = DriverIssues::find(driver, DriverIssues::Issue::FlushEachPass);
    const std::optional<std::string_view> noGpuDisjoint = DriverIssues::find(driver, DriverIssues::Issue::NoGpuDisjoint);
    const std::optional<std::string_view> callingThread = DriverIssues::find(driver, DriverIssues::Issue::CompileOnCallingThread);
    const std::optional<std::string_view> layerClears = DriverIssues::find(driver, DriverIssues::Issue::ClearLayersByDrawing);
    const std::optional<std::string_view> layerBlits = DriverIssues::find(driver, DriverIssues::Issue::BlitLayersByDrawing);
    const std::optional<std::string_view> copiesOvertaken = DriverIssues::find(driver, DriverIssues::Issue::FlushCopiesBeforeCompute);
    const std::optional<std::string_view> keptUniforms = DriverIssues::find(driver, DriverIssues::Issue::BindWrittenUniforms);
    const std::optional<std::string_view> invalidatesLost = DriverIssues::find(driver, DriverIssues::Issue::ClearUnneededContents);
    const std::optional<std::string_view> blocksLost = DriverIssues::find(driver, DriverIssues::Issue::NoBlockCopies);
    const std::optional<std::string_view> programsRefused = DriverIssues::find(driver, DriverIssues::Issue::RefusesKeptPrograms);
    const std::optional<std::string_view> sampleClears = DriverIssues::find(driver, DriverIssues::Issue::ClearSamplesByDrawing);
    const std::optional<std::string_view> noAnisotropy = DriverIssues::find(driver, DriverIssues::Issue::NoAnisotropy);
    const std::optional<std::string_view> depthWithStencil = DriverIssues::find(driver, DriverIssues::Issue::MakeFloatDepthWithStencil);
    const std::optional<std::string_view> laterDepthLayers = DriverIssues::find(driver, DriverIssues::Issue::NoDepthLayers);
    const std::optional<std::string_view> colorlessDepth = DriverIssues::find(driver, DriverIssues::Issue::NoColorlessFragmentDepth);
    const std::optional<std::string_view> comparedDepths = DriverIssues::find(driver, DriverIssues::Issue::NoDepthReadsBesideComparisons);
    const std::optional<std::string_view> endlessPrograms = DriverIssues::find(driver, DriverIssues::Issue::NoLargeComputePrograms);
    const std::optional<std::string_view> lostReads = DriverIssues::find(driver, DriverIssues::Issue::LosesReadFramebuffer);
    const std::optional<std::string_view> layerInvalidates = DriverIssues::find(driver, DriverIssues::Issue::InvalidatesEveryLayer);
    const std::optional<std::string_view> lostFirstViews = DriverIssues::find(driver, DriverIssues::Issue::LosesFirstViewOfLaterLayers);
    const std::optional<std::string_view> indexReads = DriverIssues::find(driver, DriverIssues::Issue::RefusesIndexReads);
    const std::optional<std::string_view> deletedPrograms = DriverIssues::find(driver, DriverIssues::Issue::AsksDeletedPrograms);

    for (const std::optional<std::string_view>& reason : {floatFiltering, passFlushes, noGpuDisjoint, callingThread, layerClears, layerBlits, copiesOvertaken, keptUniforms, invalidatesLost, blocksLost, programsRefused, sampleClears, noAnisotropy, depthWithStencil, laterDepthLayers, colorlessDepth, comparedDepths, endlessPrograms, lostReads, layerInvalidates, lostFirstViews, indexReads, deletedPrograms}) {
        if (reason) {
            core::Log::info("The OpenGL device works around its driver. {}", *reason);
        }
    }

    noFloatFiltering = floatFiltering.has_value();
    anisotropic = !noAnisotropy.has_value();
    flushEachPass = passFlushes.has_value();
    floatDepthWithStencil = depthWithStencil.has_value();
    laterLayersByDrawing = layerClears.has_value();
    laterBlitsByDrawing = layerClears.has_value() || layerBlits.has_value();
    copiesFlushBeforeCompute = copiesOvertaken.has_value();
    writtenUniformsBindAgain = keptUniforms.has_value();
    unneededContentsClear = invalidatesLost.has_value();
    blockCopies = !blocksLost.has_value();
    layersInvalidatedTogether = layerInvalidates.has_value();
    firstViewsLost = lostFirstViews.has_value();
    samplesClearedByDrawing = sampleClears.has_value();
    depthLayers = !laterDepthLayers.has_value();
    colorlessFragmentDepth = !colorlessDepth.has_value();
    depthReadsBesideComparisons = !comparedDepths.has_value();
    largeComputePrograms = !endlessPrograms.has_value();
    indexReadUsage = indexReads ? Gl::kStreamCopy : Gl::kStreamRead;
    state.setReadFramebufferLost(lostReads.has_value());
    context->deletions.setWaitsForLink(deletedPrograms.has_value() && gl.getFeatures().completionStatus);

    if (noGpuDisjoint) {
        timer.setReadsDisjoint(false);
    }

    if (callingThread && gl.getFeatures().parallelShaderCompile) {
        gl.maxShaderCompilerThreads(0);
    }

    if (laterLayersByDrawing || samplesClearedByDrawing) {
        drawnClear = std::make_unique<DrawnClear>(*context);
    }

    if (laterBlitsByDrawing) {
        drawnResolve = std::make_unique<DrawnResolve>(*context);
    }
}

void Device::readCapabilities() {
    const Gl::Features& features = gl.getFeatures();
    Gl::Int value = 0;
    gl.getIntegerv(Gl::kMaxTextureSize, &value);
    capabilities.maxTextureSize = value;
    gl.getIntegerv(Gl::kMaxArrayTextureLayers, &value);
    capabilities.maxArrayLayers = value;
    gl.getIntegerv(Gl::kMax3dTextureSize, &value);
    capabilities.maxVolumeSize = value;
    gl.getIntegerv(Gl::kMaxCubeMapTextureSize, &value);
    capabilities.maxCubeSize = value;
    capabilities.cubeArrays = features.cubeArrays;
    capabilities.depthLayers = depthLayers;
    capabilities.imageViews = features.textureView;
    capabilities.multiview = features.multiview && framebuffers.takesViews(kMultiviewViews);
    capabilities.multiviewFaces = capabilities.multiview;
    capabilities.multisampledTextures = features.multisampledTextures;
    capabilities.colorlessFragmentDepth = colorlessFragmentDepth;
    capabilities.depthReadsBesideComparisons = depthReadsBesideComparisons;
    capabilities.largeComputePrograms = largeComputePrograms;
    capabilities.depthRange = features.clipControl ? math::Mat4::DepthRange::ZeroToOne : math::Mat4::DepthRange::NegativeOneToOne;
    capabilities.independentBlend = features.drawBuffersIndexed;

    // OpenGL names no limit for a buffer, so the device takes the largest signed size of 32 bits, which the drivers of every flavour count.
    capabilities.maxBufferSize = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());

    // OpenGL resolves depth through blits in a manner of the driver that no mode of the contract names, and keeps no attachment in the memory of tiles, so a transient image is an ordinary one that its passes invalidate.
    capabilities.depthResolves = 0;
    capabilities.memorylessAttachments = false;
    capabilities.mobileGpu = MobileSystem::isRunning();
    capabilities.externalImages = true;
    capabilities.externalFramebuffers = true;

    // A context with the extensions of EGL for the buffers of the platform samples the video frames of producers in those buffers, and WebGL2 copies the video frames of the page on the GPU.
    if (frameBuffers->isSupported()) {
        capabilities.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameKind::HardwareBuffer));
        const unsigned colors = 1U << static_cast<unsigned>(FrameFormat::Rgba8);
        const unsigned video = features.externalTextures ? 1U << static_cast<unsigned>(FrameFormat::Nv12) : 0U;
        capabilities.frameFormats = static_cast<std::uint8_t>(colors | video);
    }

    if (gl.texImageVideoFrame != nullptr) {
        capabilities.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameKind::VideoFrame));
        capabilities.frameFormats = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::Rgba8));
    }

    capabilities.gpuTiming = timer.isAvailable();
    capabilities.passTiming = timer.isAvailable();
    capabilities.occlusionQueries = true;

    // Every flavour makes and samples images of every uncompressed format and of the compressed families its version or extensions hold, and OpenGL ES and WebGL2 draw into float formats and filter 32-bit floats only with their extensions. The levels that `glGenerateMipmap` fills take a color format that the context both draws into and filters, which OpenGL ES and WebGL2 ask for.
    for (std::size_t index = 0; index < capabilities.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        const Conversions::Pixel pixel = Conversions::getPixel(format, gl.isDesktop());
        const bool renderable = !pixel.compressed && isRenderable(pixel);
        FormatSupport& support = capabilities.formats[index];
        support.sample = isSampled(format);
        support.render = renderable;
        support.blend = !pixel.depth && renderable && (!pixel.floating || features.floatBlend);
        support.filter = !pixel.depth && support.sample && (!pixel.floating || (features.textureFloatLinear && !noFloatFiltering));
        support.storage = isStorage(format);
        support.mipmaps = support.render && support.filter;
        support.blockCopies = pixel.compressed && support.sample && features.compute && blockCopies;
        support.compareFilter = pixel.depth && support.sample;
        support.sampleCounts = renderable ? getSampleCounts(pixel) : std::uint8_t{0};
        support.sampledCounts = renderable && !pixel.depth && features.multisampledTextures ? static_cast<std::uint8_t>(getSampledCounts(pixel) & support.sampleCounts) : std::uint8_t{0};
    }

    // Only OpenGL biases the level of detail in its samplers, and OpenGL ES 3.2 and the extensions of OpenGL ES read border colors, which WebGL2 lacks.
    capabilities.maxAnisotropy = 1;
    if (features.anisotropicFiltering && anisotropic) {
        gl.getIntegerv(Gl::kMaxTextureMaxAnisotropy, &value);
        capabilities.maxAnisotropy = std::max(1, value);
    }

    if (gl.isDesktop()) {
        float bias = 0.0F;
        gl.getFloatv(Gl::kMaxTextureLodBias, &bias);
        capabilities.maxLodBias = bias;
    }

    capabilities.borderColors = features.borderClamp;

    // OpenGL 4.3 and OpenGL ES 3.1 bring the storage buffers and the indirect draws that OpenGL ES 3.0 and WebGL2 lack, and the context names the largest uniform block that it reads.
    readStorageBuffers();
    readCompute();
    capabilities.indirectBuffers = features.drawIndirect;
    capabilities.multiDrawIndirect = features.multiDrawIndirect;
    capabilities.indirectDrawCount = features.indirectDrawCount;
    capabilities.indirectFirstInstance = features.drawIndirect && features.baseInstance;
    gl.getIntegerv(Gl::kMaxUniformBlockSize, &value);
    capabilities.maxUniformBlockSize = static_cast<std::size_t>(value);
}

// OpenGL 4.3 and OpenGL ES 3.1 guarantee no storage buffer in the vertex stage, and OpenGL ES 3.1 none in the fragment stage either, so the context names how many each stage reads. An OpenGL ES context that reads fewer than `kMinStorageBuffers` in a stage runs the programs without storage buffers, the language of OpenGL ES 3.0, while the device stops on an OpenGL context that reads fewer, since its programs read them.
void Device::readStorageBuffers() {
    language = gl.isDesktop() ? Language::Glsl430 : Language::Glsl300es;
    if (!hasComputeVersion()) {
        return;
    }

    Gl::Int vertex = 0;
    Gl::Int fragment = 0;
    Gl::Int size = 0;
    gl.getIntegerv(Gl::kMaxVertexShaderStorageBlocks, &vertex);
    gl.getIntegerv(Gl::kMaxFragmentShaderStorageBlocks, &fragment);
    gl.getIntegerv(Gl::kMaxShaderStorageBlockSize, &size);
    if (std::min(vertex, fragment) < kMinStorageBuffers) {
        if (gl.isDesktop()) {
            throw std::runtime_error(std::format("The OpenGL context reads {} storage buffers in the vertex stage and {} in the fragment stage, and the OpenGL device needs {} in each.", vertex, fragment, kMinStorageBuffers));
        }
        return;
    }

    const int most = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxVertexStorageBuffers = std::min(vertex, most);
    capabilities.maxFragmentStorageBuffers = std::min(fragment, most);
    capabilities.maxStorageBufferSize = static_cast<std::size_t>(size);
    language = gl.isDesktop() ? Language::Glsl430 : Language::Glsl310es;
    state.setStorageBuffers(true);
}

// Compute programs run on the contexts whose programs read storage buffers, since a compute stage of OpenGL ES is GLSL ES 3.10, which an OpenGL ES context whose vertex or fragment stages read fewer than `kMinStorageBuffers` storage buffers does not compile with. Every image unit reads the image it writes in the format `R32Float`, and the context names how many storage buffers and image units a compute stage reaches, and how large its workgroups and dispatches grow.
void Device::readCompute() {
    if (!gl.getFeatures().compute || language == Language::Glsl300es) {
        return;
    }

    Gl::Int storageBuffers = 0;
    Gl::Int storageImages = 0;
    Gl::Int invocations = 0;
    gl.getIntegerv(Gl::kMaxComputeShaderStorageBlocks, &storageBuffers);
    gl.getIntegerv(Gl::kMaxComputeImageUniforms, &storageImages);
    gl.getIntegerv(Gl::kMaxComputeWorkGroupInvocations, &invocations);

    capabilities.compute = true;
    capabilities.maxComputeStorageBuffers = std::min(storageBuffers, static_cast<Gl::Int>(kMaxStorageBuffers));
    capabilities.maxStorageImages = std::min(storageImages, static_cast<Gl::Int>(kMaxStorageImages));
    capabilities.readableStorageImages = true;
    capabilities.maxWorkgroupInvocations = invocations;
    capabilities.maxWorkgroupCount = std::numeric_limits<int>::max();
    for (Gl::Uint axis = 0; axis < 3; ++axis) {
        Gl::Int size = 0;
        Gl::Int count = 0;
        gl.getIntegeri(Gl::kMaxComputeWorkGroupSize, axis, &size);
        gl.getIntegeri(Gl::kMaxComputeWorkGroupCount, axis, &count);
        capabilities.maxWorkgroupSize[axis] = size;
        capabilities.maxWorkgroupCount = std::min(capabilities.maxWorkgroupCount, count);
    }
}

// Whether the context runs OpenGL 4.3 or OpenGL ES 3.1 or later, the versions that bring compute shaders with storage buffers, image units and indirect draws.
bool Device::hasComputeVersion() const noexcept {
    const Gl::Features& features = gl.getFeatures();
    return gl.isDesktop() || (!gl.isWeb() && features.majorVersion * 10 + features.minorVersion >= 31);
}

// The context lists the sample counts of the multisampled renderbuffers of each format, which the multisampled attachments that no program reads are, into a list that it fills from the start, and one sample stands for every format it draws into. WebGL2 answers only the list itself, so the device asks for no count of its entries.
std::uint8_t Device::getSampleCounts(const Conversions::Pixel& pixel) const {
    std::array<Gl::Int, 16> listed{};
    gl.getInternalformativ(Gl::kRenderbuffer, pixel.internalFormat, Gl::kSamples, static_cast<Gl::Sizei>(listed.size()), listed.data());

    std::uint8_t counts = 1;
    for (const Gl::Int samples : listed) {
        if (samples == 2 || samples == 4 || samples == 8) {
            counts |= static_cast<std::uint8_t>(samples);
        }
    }

    return counts;
}

// The multisampled textures that programs read list their sample counts apart from the renderbuffers, since a context may hold fewer samples for them.
std::uint8_t Device::getSampledCounts(const Conversions::Pixel& pixel) const {
    std::array<Gl::Int, 16> listed{};
    gl.getInternalformativ(Gl::kTexture2dMultisample, pixel.internalFormat, Gl::kSamples, static_cast<Gl::Sizei>(listed.size()), listed.data());

    std::uint8_t counts = 0;
    for (const Gl::Int samples : listed) {
        if (samples == 2 || samples == 4 || samples == 8) {
            counts |= static_cast<std::uint8_t>(samples);
        }
    }

    return counts;
}

// OpenGL draws into every uncompressed format of the RHI, and OpenGL ES and WebGL2 draw into float formats only with the extensions that make them renderable.
bool Device::isRenderable(const Conversions::Pixel& pixel) const noexcept {
    if (pixel.floating || pixel.packedFloating) {
        return gl.getFeatures().colorBufferFloat;
    }

    if (pixel.halfFloating) {
        return gl.getFeatures().colorBufferHalfFloat;
    }

    return true;
}

// A block compressed family samples where the version of the flavour holds it or an extension adds it.
bool Device::isSampled(PixelFormat format) const noexcept {
    const Gl::Features& features = gl.getFeatures();
    switch (ImageInfo::getCompression(format)) {
    case ImageInfo::Compression::None:
        return true;
    case ImageInfo::Compression::Bc:
        break;
    case ImageInfo::Compression::Etc2:
        return features.etc2;
    case ImageInfo::Compression::Astc:
        return features.astc;
    case ImageInfo::Compression::AstcHdr:
        return features.astcHdr;
    }

    switch (format) {
    case PixelFormat::Bc1:
    case PixelFormat::Bc2:
    case PixelFormat::Bc3:
        return features.s3tc;
    case PixelFormat::Bc1Srgb:
    case PixelFormat::Bc2Srgb:
    case PixelFormat::Bc3Srgb:
        return features.s3tcSrgb;
    case PixelFormat::Bc4:
    case PixelFormat::Bc4Snorm:
    case PixelFormat::Bc5:
    case PixelFormat::Bc5Snorm:
        return features.rgtc;
    default:
        return features.bptc;
    }
}

// Shaders write as storage images the formats of the image units of OpenGL 4.3 and of OpenGL ES 3.1, and OpenGL ES 3.0 and WebGL2 have no image units.
bool Device::isStorage(PixelFormat format) const noexcept {
    switch (format) {
    case PixelFormat::Rgba8:
    case PixelFormat::Rgba16Float:
    case PixelFormat::R32Float:
    case PixelFormat::Rgba32Float:
        return hasComputeVersion();
    case PixelFormat::R8:
    case PixelFormat::Rg8:
    case PixelFormat::Rgb10A2:
    case PixelFormat::Rg11B10Float:
    case PixelFormat::R16Float:
    case PixelFormat::Rg16Float:
    case PixelFormat::Rg32Float:
        return gl.isDesktop();
    default:
        return false;
    }
}

Language Device::getLanguage() const noexcept {
    return language;
}

Api Device::getApi() const noexcept {
    return api;
}

const Device::Capabilities& Device::getCapabilities() const noexcept {
    return capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    NativeHandles handles = surfaceContext->getNativeHandles();
    handles.api = api;
    GlxConfig::complete(handles, *surfaceContext);
    return handles;
}

std::string Device::getAdapterName() const {
    return adapterName;
}

Device::NativeImage Device::getNativeImage(Image image) const {
    const ImageRecord& record = images.get(image.id);
    return {.handle = record.name, .format = record.pixel.internalFormat};
}

Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    return {.handle = buffers.get(buffer.id).name};
}

// The scope records through the context, which holds the framebuffer of the pass that is open. Native code may change any state of the context, so the scope ends with the state cache sending every state again and with a barrier over every kind of access, which orders the writes of image units and storage blocks of the scope before what reads them later.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) try {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    beginFrame();
    if (!rules.isPassOpen()) {
        return {};
    }

    if (pass.skipped) {
        return {};
    }

    return describeNativePass();
} catch (const std::runtime_error&) {
    takeFailure();
    return {};
}

void Device::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    const bool insidePass = rules.isPassOpen();
    rules.endNativeScope(left);
    if (insidePass && pass.skipped) {
        return;
    }

    if (gl.getFeatures().compute) {
        gl.memoryBarrier(Gl::kAllBarrierBits);
    }

    state.reset();
    applied = nullptr;
    appliedUnits = 0;
    drawUnits.fill({});
    if (!insidePass) {
        return;
    }

    state.setRowsFlipped(!pass.upright);
    state.bindDrawFramebuffer(pass.framebuffer);
    state.setFramebufferSrgb(pass.srgb);
    applyPassDefaults();
}

// The default framebuffer of a window names no format, so a pass into the swapchain hands formats of 0 and the samples of the surface.
Device::NativeScope Device::describeNativePass() const {
    NativeScope inside{.target = pass.framebuffer, .samples = pass.swapchain ? surfaceSamples : 1};
    if (pass.colorCount > 0) {
        const ImageRecord& color = images.get(pass.colors.front().image.id);
        inside.colorFormat = color.pixel.internalFormat;
        inside.samples = color.description.sampleCount;
    }

    if (pass.depthStencil) {
        const ImageRecord& depth = images.get(pass.depthStencil->image.id);
        inside.depthFormat = depth.pixel.internalFormat;
        inside.samples = depth.description.sampleCount;
    }

    return inside;
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    return timer.getTime();
}

void Device::setPassTiming(bool enabled) {
    timer.setPassTiming(enabled);
}

std::span<const Device::PassTime> Device::getPassTimes() const noexcept {
    return timer.getPassTimes();
}

void Device::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "images", .used = images.size(), .size = images.capacity()},
        {.name = "buffers", .used = buffers.size(), .size = buffers.capacity()},
        {.name = "samplers", .used = samplers.size(), .size = samplers.capacity()},
        {.name = "programs", .used = programs.size(), .size = programs.capacity()},
        {.name = "pipelines", .used = pipelines.size(), .size = pipelines.capacity()},
        {.name = "querySets", .used = querySets.size(), .size = querySets.capacity()},
    });
}

bool Device::isLost() const noexcept {
    return context->isLost();
}

// WebGL2 fixes a buffer to indices by the first target it is bound to and to other data by any other one, after which only the targets of copies take both kinds, and it copies between buffers of one kind alone. The element array binding belongs to a vertex array, so a buffer of indices binds to the one of uploads.
Gl::Uint Device::makeBufferName(bool indices) {
    Gl::Uint name = 0;
    gl.genBuffers(1, &name);
    if (indices) {
        state.bindVertexArray(uploadVertexArray);
        gl.bindBuffer(Gl::kElementArrayBuffer, name);
        gl.bindBuffer(Gl::kElementArrayBuffer, 0);
    }

    return name;
}

Device::Buffer Device::makeBuffer(const BufferDesc& desc) {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, capabilities);
    const Gl::Uint name = makeBufferName(description.usage.index);
    state.bindBuffer(Gl::kCopyWriteBuffer, name);
    gl.bufferData(Gl::kCopyWriteBuffer, static_cast<Gl::SizeiPtr>(description.size), desc.data.empty() ? nullptr : desc.data.data(), Conversions::toBufferUsage(description.update));
    debug.label(Gl::kBuffer, name, desc.label);
    return {buffers.add(BufferRecord{.name = name, .description = description}, desc.kept.id)};
}

Gl::Uint Device::makeRenderbuffer(const ImageDesc& desc, const Conversions::Pixel& pixel) {
    Gl::Uint name = 0;
    gl.genRenderbuffers(1, &name);
    gl.bindRenderbuffer(Gl::kRenderbuffer, name);
    gl.renderbufferStorageMultisample(Gl::kRenderbuffer, desc.sampleCount, pixel.internalFormat, desc.width, desc.height);
    gl.bindRenderbuffer(Gl::kRenderbuffer, 0);
    return name;
}

// The samples sit at the same places in every pixel, which a framebuffer that also holds a renderbuffer, such as the depth of the pass, needs.
Gl::Uint Device::makeMultisampledTexture(const ImageDesc& desc, const Conversions::Pixel& pixel) {
    Gl::Uint name = 0;
    gl.genTextures(1, &name);
    state.editTexture(Gl::kTexture2dMultisample, name);
    gl.texStorage2DMultisample(Gl::kTexture2dMultisample, desc.sampleCount, pixel.internalFormat, desc.width, desc.height, 1);
    return name;
}

Gl::Uint Device::makeTexture(const ImageDesc& desc, const Conversions::Pixel& pixel, Gl::Enum target) {
    Gl::Uint name = 0;
    gl.genTextures(1, &name);
    state.editTexture(target, name);

    if (desc.type == TextureType::Flat || desc.type == TextureType::Cube) {
        gl.texStorage2D(target, desc.mipLevels, pixel.internalFormat, desc.width, desc.height);
    } else {
        gl.texStorage3D(target, desc.mipLevels, pixel.internalFormat, desc.width, desc.height, desc.layers);
    }

    // The texture names its last level itself, since the OpenGL ES translator of the Android emulator stores immutable textures without their level count and samples a texture of one level as incomplete under the default mipmap filter, which reads zero.
    gl.texParameteri(target, Gl::kTextureMaxLevel, desc.mipLevels - 1);
    return name;
}

// The source is the address of the pixels, or their offset in the pixel unpack buffer while one is bound, and the faces of a cube follow one another in it.
void Device::uploadLevel(const ImageRecord& record, int level, std::uintptr_t source) {
    const ImageInfo::Extent extent = record.description.getLevelExtent(level);
    state.editTexture(record.target, record.name);

    switch (record.description.type) {
    case TextureType::Flat:
        uploadLayers(record, Gl::kTexture2d, level, extent, source);
        return;
    case TextureType::Cube: {
        const std::size_t face = ImageInfo::getRegionBytes(record.description.format, extent.width, extent.height);
        for (Gl::Enum index = 0; index < 6; ++index) {
            uploadLayers(record, Gl::kTextureCubeMapPositiveX + index, level, {extent.width, extent.height, 1}, source + face * index);
        }

        return;
    }
    case TextureType::Array:
    case TextureType::Volume:
    case TextureType::CubeArray:
        uploadLayers(record, record.target, level, extent, source);
        return;
    }
}

// A compressed format takes its blocks as they are, with the bytes they hold, and the other formats take their pixels by their format and type.
void Device::uploadLayers(const ImageRecord& record, Gl::Enum target, int level, const ImageInfo::Extent& extent, std::uintptr_t source) {
    const Conversions::Pixel& pixel = record.pixel;
    const auto* data = reinterpret_cast<const void*>(source);
    const bool flat = target != Gl::kTexture2dArray && target != Gl::kTexture3d && target != Gl::kTextureCubeMapArray;
    if (pixel.compressed) {
        const auto size = static_cast<Gl::Sizei>(ImageInfo::getRegionBytes(record.description.format, extent.width, extent.height) * static_cast<std::size_t>(extent.depth));
        if (flat) {
            gl.compressedTexSubImage2D(target, level, 0, 0, extent.width, extent.height, pixel.internalFormat, size, data);
            return;
        }

        gl.compressedTexSubImage3D(target, level, 0, 0, 0, extent.width, extent.height, extent.depth, pixel.internalFormat, size, data);
        return;
    }

    if (flat) {
        gl.texSubImage2D(target, level, 0, 0, extent.width, extent.height, pixel.format, pixel.type, data);
        return;
    }

    gl.texSubImage3D(target, level, 0, 0, 0, extent.width, extent.height, extent.depth, pixel.format, pixel.type, data);
}

// The region of a write takes the pixels at the address or the offset into the pixel unpack buffer, at the mip level of the write and in its layer: a face of a cube, a layer of an array, a face of a cube of a cube array, or a slice of a volume.
void Device::uploadRegion(const ImageRecord& record, const ImageWrite& write, std::uintptr_t source) {
    const Conversions::Pixel& pixel = record.pixel;
    const Region& region = write.region;
    const auto* data = reinterpret_cast<const void*>(source);
    state.editTexture(record.target, record.name);

    switch (record.description.type) {
    case TextureType::Flat:
        gl.texSubImage2D(Gl::kTexture2d, write.mipLevel, region.x, region.y, region.width, region.height, pixel.format, pixel.type, data);
        return;
    case TextureType::Cube:
        gl.texSubImage2D(Gl::kTextureCubeMapPositiveX + static_cast<Gl::Enum>(write.layer), write.mipLevel, region.x, region.y, region.width, region.height, pixel.format, pixel.type, data);
        return;
    case TextureType::Array:
    case TextureType::Volume:
    case TextureType::CubeArray:
        gl.texSubImage3D(record.target, write.mipLevel, region.x, region.y, write.layer, region.width, region.height, 1, pixel.format, pixel.type, data);
        return;
    }
}

void Device::uploadTexture(const ImageDesc& desc, const ImageRecord& record) {
    state.bindBuffer(Gl::kPixelUnpackBuffer, 0);

    for (int level = 0; level < desc.mipLevels; ++level) {
        std::span<const std::byte> pixels = desc.levels[static_cast<std::size_t>(level)];
        if (record.pixel.swapsRedBlue) {
            staging.resize(pixels.size());
            copyPixels(staging.data(), pixels, true);
            pixels = staging;
        }

        uploadLevel(record, level, toAddress(pixels.data()));
    }
}

// Every image of one sample is a texture of immutable storage, which views of it need, and a texture of 32-bit float depth on a driver that needs it takes a stencil plane, which no pass attaches or clears, since its depth still attaches alone. A multisampled image that programs may read is a multisampled texture, and the other multisampled images are renderbuffers.
Device::Image Device::makeImage(const ImageDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, capabilities);
    const Conversions::Pixel pixel = Conversions::getPixel(desc.format, gl.isDesktop());
    const bool multisampled = desc.sampleCount > 1;
    const bool sampled = !desc.transient && (capabilities.getFormat(desc.format).sampledCounts & static_cast<unsigned>(desc.sampleCount)) != 0;

    ImageRecord record{.target = multisampled ? Gl::kRenderbuffer : Conversions::toTextureTarget(desc.type), .pixel = pixel, .description = description};
    if (multisampled && sampled) {
        record.target = Gl::kTexture2dMultisample;
        record.name = makeMultisampledTexture(desc, pixel);
        debug.label(Gl::kTexture, record.name, desc.label);
        return {images.add(std::move(record), desc.kept.id)};
    }

    if (multisampled) {
        record.name = makeRenderbuffer(desc, pixel);
        debug.label(Gl::kRenderbuffer, record.name, desc.label);
        return {images.add(std::move(record), desc.kept.id)};
    }

    if (floatDepthWithStencil && desc.format == PixelFormat::Depth32Float) {
        record.pixel.internalFormat = Gl::kDepth32fStencil8;
    }

    record.name = makeTexture(desc, record.pixel, record.target);
    if (desc.kind == ImageKind::Texture) {
        uploadTexture(desc, record);
    }

    debug.label(Gl::kTexture, record.name, desc.label);
    return {images.add(std::move(record), desc.kept.id)};
}

// A texture of an owner outside the device attaches by its name like a texture of the device, a face of a cube through the target of that face, and a framebuffer of such an owner becomes the framebuffer of the passes that draw into it.
Device::Image Device::importImage(const ExternalImage& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, capabilities);
    Gl::Enum target = desc.layers > 1 ? Gl::kTexture2dArray : Gl::kTexture2d;
    if (desc.kind == ExternalImage::Kind::Cube) {
        target = Gl::kTextureCubeMap;
    }

    ImageRecord record{.name = static_cast<Gl::Uint>(desc.handle), .target = target, .pixel = Conversions::getPixel(desc.format, gl.isDesktop()), .description = description, .layer = desc.layer};
    return {images.add(std::move(record), desc.kept.id)};
}

// A video frame in a buffer of the platform becomes a texture over the image of EGL of the buffer, a flat texture for colors and an external one for video, whose colors the driver makes as a program samples it, so the device keeps it as a frame of colors. The GPU reads it once the fence of the producer signals, and the release of the frame runs once the GPU finished the last frame that may read it. A video frame of the page fills a texture of its own through one copy on the GPU, after which the page closes it at once.
Device::Image Device::importFrame(ExternalFrame&& desc) try {
    FrameHold hold(std::move(desc.release));
    ImageRules::Description description = ImageRules::checkFrame(desc, capabilities);
    if (isLost()) {
        return {images.reserve()};
    }

    if (desc.kind == FrameKind::VideoFrame) {
        return importPageFrame(desc, description);
    }

    const std::optional<void*> image = frameBuffers->importFrame(desc.handle, desc.width, desc.height, desc.format, static_cast<int>(desc.fence));
    if (!image) {
        ImageRules::refuseFrame();
    }

    const Gl::Enum target = description.isVideo() ? Gl::kTextureExternal : Gl::kTexture2d;
    description.frameFormat = FrameFormat::Rgba8;
    ImageRecord record{.target = target, .pixel = Conversions::getPixel(PixelFormat::Rgba8, gl.isDesktop()), .description = std::move(description), .frameImage = *image, .frameHold = std::move(hold)};
    gl.genTextures(1, &record.name);
    state.editTexture(target, record.name);
    try {
        frameBuffers->bindFrame(target, record.frameImage);
    } catch (...) {
        deleteImage(record);
        frameBuffers->destroyFrame(record.frameImage);
        throw;
    }

    if (target == Gl::kTexture2d) {
        gl.texParameteri(target, Gl::kTextureMaxLevel, 0);
    }

    debug.label(Gl::kTexture, record.name, desc.label);

    // The releases of every frame that the device holds fit in the room of the ended frames, so a destroy, which allocates nothing, never grows it.
    endedFrames.reserve(endedFrames.size() + heldFrames + 1);
    const Image made{images.add(std::move(record), desc.kept.id)};
    ++heldFrames;
    return made;
} catch (const std::runtime_error&) {
    takeFailure();
    return {images.reserve()};
}

Device::Image Device::importPageFrame(const ExternalFrame& desc, const ImageRules::Description& description) {
    Gl::Uint name = 0;
    gl.genTextures(1, &name);
    state.editTexture(Gl::kTexture2d, name);
    state.bindBuffer(Gl::kPixelUnpackBuffer, 0);
    if (gl.texImageVideoFrame(static_cast<Gl::Uint>(desc.handle), desc.width, desc.height) == 0) {
        gl.deleteTextures(1, &name);
        state.forgetTexture(name);
        ImageRules::refuseFrame();
    }

    gl.texParameteri(Gl::kTexture2d, Gl::kTextureMaxLevel, 0);
    debug.label(Gl::kTexture, name, desc.label);
    return {images.add(ImageRecord{.name = name, .target = Gl::kTexture2d, .pixel = Conversions::getPixel(PixelFormat::Rgba8, gl.isDesktop()), .description = description}, desc.kept.id)};
}

// A view is a texture of its own that shares the immutable storage of its image over the range of the view, in the format the image is stored in. The layers of a view of a volume are its one layer of slices, and those of a cube or a cube array count faces.
Device::Image Device::makeView(const ViewDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    ImageRecord& image = images.get(desc.image.id);
    const ImageRules::Description description = ImageRules::checkView(image.description, desc, capabilities);
    image.views.reserve(image.views.size() + 1);

    const Gl::Enum target = Conversions::toTextureTarget(desc.type);
    const int layers = desc.type == TextureType::Volume ? 1 : desc.layers;
    Gl::Uint name = 0;
    gl.genTextures(1, &name);
    gl.textureView(name, target, image.name, image.pixel.internalFormat, static_cast<Gl::Uint>(desc.baseMipLevel), static_cast<Gl::Uint>(desc.mipLevels), static_cast<Gl::Uint>(desc.baseLayer), static_cast<Gl::Uint>(layers));

    // The view names its last level itself, as the textures of the device do.
    state.editTexture(target, name);
    gl.texParameteri(target, Gl::kTextureMaxLevel, desc.mipLevels - 1);
    debug.label(Gl::kTexture, name, desc.label);

    const std::uint64_t id = images.add(ImageRecord{.name = name, .target = target, .pixel = image.pixel, .description = description}, desc.kept.id);
    image.views.push_back(id);
    return {id};
}

Device::Sampler Device::makeSampler(const SamplerDesc& desc) {
    if (isLost()) {
        return {samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, capabilities);
    Gl::Uint name = 0;
    gl.genSamplers(1, &name);
    gl.samplerParameteri(name, Gl::kTextureMinFilter, static_cast<Gl::Int>(Conversions::toMinification(desc.minification, desc.mipmap)));
    gl.samplerParameteri(name, Gl::kTextureMagFilter, static_cast<Gl::Int>(Conversions::toMagnification(desc.magnification)));
    gl.samplerParameteri(name, Gl::kTextureWrapS, static_cast<Gl::Int>(Conversions::toWrap(desc.wrapU)));
    gl.samplerParameteri(name, Gl::kTextureWrapT, static_cast<Gl::Int>(Conversions::toWrap(desc.wrapV)));
    gl.samplerParameteri(name, Gl::kTextureWrapR, static_cast<Gl::Int>(Conversions::toWrap(desc.wrapW)));
    gl.samplerParameterf(name, Gl::kTextureMinLod, desc.minLod);
    gl.samplerParameterf(name, Gl::kTextureMaxLod, desc.maxLod);

    if (desc.compare) {
        gl.samplerParameteri(name, Gl::kTextureCompareMode, static_cast<Gl::Int>(Gl::kCompareRefToTexture));
        gl.samplerParameteri(name, Gl::kTextureCompareFunc, static_cast<Gl::Int>(Conversions::toCompare(*desc.compare)));
    }

    if (desc.maxAnisotropy > 1) {
        gl.samplerParameterf(name, Gl::kTextureMaxAnisotropy, static_cast<float>(desc.maxAnisotropy));
    }

    if (desc.lodBias != 0.0F) {
        gl.samplerParameterf(name, Gl::kTextureLodBias, desc.lodBias);
    }

    if (desc.wrapU == Wrap::Border || desc.wrapV == Wrap::Border || desc.wrapW == Wrap::Border) {
        const std::array<float, 4> border = Conversions::toBorderColor(desc.borderColor);
        gl.samplerParameterfv(name, Gl::kTextureBorderColor, border.data());
    }

    debug.label(Gl::kSampler, name, desc.label);
    return {samplers.add({.name = name, .description = description}, desc.kept.id)};
}

Device::Program Device::makeProgram(const ProgramDesc& desc) try {
    if (isLost()) {
        return {programs.reserve()};
    }

    const ProgramSlots::Description slots = ProgramSlots::check(desc, capabilities, getLanguage());

    // The code of a storage buffer names the binding point of its slot, and the code of a storage image the image unit of its slot, of which the context has one for each slot.
    ProgramSlots::checkRegisters(desc, {.storageBuffers = {.end = static_cast<int>(kMaxStorageBuffers)}, .storageImages = {.end = static_cast<int>(kMaxStorageImages)}});

    auto program = std::make_shared<ShaderProgram>(*context, desc, !gl.getFeatures().clipOrigin);
    debug.label(Gl::kProgram, program->getName(), desc.label);
    return {programs.add({.shader = std::move(program), .slots = slots}, desc.kept.id)};
} catch (const std::runtime_error&) {
    takeFailure();
    return {programs.reserve()};
}

// OpenGL compiles and links a program only in its context, which belongs to the frame thread, so a program goes to the driver when it is made, and nothing starts earlier.
Device::Preparation Device::prepareProgram(const ProgramDesc&, core::SerialQueue&) {
    return {};
}

StateCache::Raster Device::toRaster(const PipelineDesc& desc) const {
    // A pipeline that draws depth alone, such as into a shadow map, writes no color.
    StateCache::Raster raster;
    const ColorTarget none{.writeMask = ColorMask::None};
    const ColorTarget& first = desc.colors.empty() ? none : desc.colors.front();
    raster.independent = capabilities.independentBlend && std::ranges::any_of(desc.colors, [&](const ColorTarget& color) { return color.blend != first.blend || color.writeMask != first.writeMask; });
    for (std::size_t index = 0; index < StateCache::kTargets; ++index) {
        const ColorTarget& color = raster.independent && index < desc.colors.size() ? desc.colors[index] : first;
        const Blend& blend = color.blend;
        raster.blends[index] = {.enabled = blend.enabled, .sourceColor = Conversions::toBlendFactor(blend.sourceColor), .destinationColor = Conversions::toBlendFactor(blend.destinationColor), .colorOperation = Conversions::toBlendOperation(blend.colorOperation), .sourceAlpha = Conversions::toBlendFactor(blend.sourceAlpha), .destinationAlpha = Conversions::toBlendFactor(blend.destinationAlpha), .alphaOperation = Conversions::toBlendOperation(blend.alphaOperation)};
        raster.masks[index] = static_cast<std::uint8_t>(color.writeMask);
    }

    // OpenGL writes depth only while the depth test runs, so a pipeline that writes depth runs it even when every fragment passes.
    const DepthStencil& depth = desc.depthStencil;
    const bool hasDepth = (desc.swapchain && !desc.colorOnly) || depth.format.has_value();
    raster.depthTest = hasDepth && (depth.depthCompare != CompareFunction::Always || depth.depthWrite);
    raster.depthCompare = Conversions::toCompare(depth.depthCompare);
    raster.depthWrite = hasDepth && depth.depthWrite;
    raster.stencilTest = hasDepth && depth.stencilEnabled;
    raster.stencilFront = {.compare = Conversions::toCompare(depth.stencilFront.compare), .fail = Conversions::toStencilOperation(depth.stencilFront.fail), .depthFail = Conversions::toStencilOperation(depth.stencilFront.depthFail), .pass = Conversions::toStencilOperation(depth.stencilFront.pass)};
    raster.stencilBack = {.compare = Conversions::toCompare(depth.stencilBack.compare), .fail = Conversions::toStencilOperation(depth.stencilBack.fail), .depthFail = Conversions::toStencilOperation(depth.stencilBack.depthFail), .pass = Conversions::toStencilOperation(depth.stencilBack.pass)};
    raster.stencilReadMask = depth.stencilReadMask;
    raster.stencilWriteMask = depth.stencilWriteMask;
    raster.polygonOffset = depth.depthBias != 0.0F || depth.depthBiasSlope != 0.0F;
    raster.polygonOffsetFactor = depth.depthBiasSlope;
    raster.polygonOffsetUnits = depth.depthBias;

    raster.cull = desc.cullMode != CullMode::None;
    raster.cullFace = desc.cullMode == CullMode::Front ? Gl::kFront : Gl::kBack;
    raster.frontFace = desc.frontFace == FrontFace::Clockwise ? Gl::kClockwise : Gl::kCounterClockwise;
    raster.alphaToCoverage = desc.alphaToCoverage;
    return raster;
}

Device::Pipeline Device::makePipeline(const PipelineDesc& desc) try {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    const PipelineRules::Description description = PipelineRules::check(desc, program.slots, capabilities);
    PipelineRecord record{.shader = program.shader, .raster = toRaster(desc), .primitive = Conversions::toPrimitive(desc.primitive), .indexed = desc.indexType != IndexType::None, .indexType = Conversions::toIndexType(desc.indexType), .indexSize = Conversions::getIndexSize(desc.indexType), .description = description};
    record.vertexArray = std::make_unique<VertexArray>(*context, desc.buffers, desc.attributes);
    debug.label(Gl::kVertexArray, record.vertexArray->getName(), desc.label);
    return addPipeline(std::move(record), desc.compileQueue != nullptr, desc.kept);
} catch (const std::runtime_error&) {
    takeFailure();
    return {pipelines.reserve()};
}

// A pipeline that may compile in the background waits for the driver only while it still compiles the program.
Device::Pipeline Device::addPipeline(PipelineRecord record, bool background, Pipeline kept) {
    if (!background || record.shader->isCompiled()) {
        record.shader->finish();
        return {pipelines.add(std::move(record), kept.id)};
    }

    record.progress = PipelineState::Compiling;
    const Pipeline pipeline{pipelines.add(std::move(record), kept.id)};
    compilingPipelines.push_back(pipeline.id);
    return pipeline;
}

// OpenGL compiles a program for every pipeline that draws with it, so a pipeline is ready once the driver finished its program, and a context that went away answers for none. The end of a program sets its units, which a pass that records never does.
void Device::landPipelines() {
    // clang-format off
    std::erase_if(compilingPipelines, [this](std::uint64_t id) {
        PipelineRecord* record = pipelines.find(id);
        if (record == nullptr) {
            return true;
        }

        if (!record->shader->isCompiled()) {
            return false;
        }

        try {
            record->shader->finish();
            record->progress = PipelineState::Ready;
        } catch (const std::exception& error) {
            checkLost();
            if (isLost()) {
                return true;
            }

            record->progress = PipelineState::Failed;
            core::Log::error("{}", core::ExceptionText::describe(error));
        }

        return true;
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

// OpenGL compiles and links whole programs, so those are what it counts and keeps.
Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    return context->code->getCounts();
}

void Device::keepPipelines(core::SerialQueue& queue) {
    context->code->keep(queue);
}

Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) try {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record;
    record.shader = program.shader;
    record.description = PipelineRules::checkCompute(program.slots);
    return addPipeline(std::move(record), desc.compileQueue != nullptr, desc.kept);
} catch (const std::runtime_error&) {
    takeFailure();
    return {pipelines.reserve()};
}

// Each frame in flight runs the queries of a set in names of its own, so the answers of a frame stay readable while the next one runs the same queries.
Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, capabilities);
    QuerySetRecord record{.results = QueryResults(desc.count, kFramesInFlight), .names = std::vector<Gl::Uint>(static_cast<std::size_t>(desc.count) * kFramesInFlight)};
    gl.genQueries(static_cast<Gl::Sizei>(record.names.size()), record.names.data());
    return {querySets.add(std::move(record), desc.kept.id)};
}

std::optional<bool> Device::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return querySets.get(queries.id).results.getResult(index);
}

// The queries that the last frame of the slot ran have their answers once the GPU finished it. A page may open a frame before that, and a query without an answer then keeps the one of an earlier frame.
void Device::collectQueries(std::size_t slot) {
    // clang-format off
    querySets.forEach([this, slot](QuerySetRecord& record) {
        record.results.collect(slot, [this, slot, &record](std::uint32_t index) -> std::optional<bool> {
            const Gl::Uint name = record.getName(slot, index);
            Gl::Uint value = 0;
            gl.getQueryObjectuiv(name, Gl::kQueryResultAvailable, &value);
            if (value == 0) {
                return std::nullopt;
            }

            gl.getQueryObjectuiv(name, Gl::kQueryResult, &value);
            return value != 0;
        });
    });
    // clang-format on
}

void Device::destroy(QuerySet queries) noexcept {
    const std::optional<QuerySetRecord> record = querySets.remove(queries.id);
    if (record && !context->isLost()) {
        gl.deleteQueries(static_cast<Gl::Sizei>(record->names.size()), record->names.data());
    }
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
    const std::optional<BufferRecord> record = buffers.remove(buffer.id);
    if (!record) {
        return;
    }

    if (context->isLost()) {
        return;
    }

    gl.deleteBuffers(1, &record->name);
    state.forgetBuffer(record->name);
    // clang-format off
    pipelines.forEach([&](PipelineRecord& pipeline) {
        if (pipeline.vertexArray) {
            pipeline.vertexArray->forgetBuffer(record->name);
        }
    });
    // clang-format on
}

// An image deletes its views with it, and a view leaves the views of its image, whose storage stays. A video frame lets go of its image of EGL at once, which the driver keeps while the GPU reads it, and of its buffer once the GPU finished the frame that is open.
void Device::destroy(Image image) noexcept {
    std::optional<ImageRecord> record = images.remove(image.id);
    if (!record) {
        return;
    }

    if (record->description.isView()) {
        if (ImageRecord* viewed = images.find(record->description.viewed.id)) {
            std::erase(viewed->views, image.id);
        }

        deleteImage(*record);
        return;
    }

    for (const std::uint64_t view : record->views) {
        if (const std::optional<ImageRecord> removed = images.remove(view)) {
            deleteImage(*removed);
        }
    }

    framebuffers.forgetImage(image.id);
    deleteImage(*record);
    if (record->frameImage != nullptr) {
        frameBuffers->destroyFrame(record->frameImage);
        endedFrames.emplace_back(frameIndex, std::move(record->frameHold));
        --heldFrames;
    }
}

void Device::deleteImage(const ImageRecord& record) noexcept {
    if (context->isLost() || record.description.external) {
        return;
    }

    if (record.target == Gl::kRenderbuffer) {
        gl.deleteRenderbuffers(1, &record.name);
        return;
    }

    for (const LayeredView& view : record.layered) {
        gl.deleteTextures(1, &view.name);
        state.forgetTexture(view.name);
    }

    gl.deleteTextures(1, &record.name);
    state.forgetTexture(record.name);
}

void Device::destroy(Sampler sampler) noexcept {
    const std::optional<SamplerRecord> record = samplers.remove(sampler.id);
    if (!record) {
        return;
    }

    if (context->isLost()) {
        return;
    }

    gl.deleteSamplers(1, &record->name);
    state.forgetSampler(record->name);
}

// The pipelines made from the program keep it until the last of them is destroyed.
void Device::destroy(Program program) noexcept {
    static_cast<void>(programs.remove(program.id));
}

void Device::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    if (applied != nullptr && applied == pipelines.find(pipeline.id)) {
        applied = nullptr;
    }

    static_cast<void>(pipelines.remove(pipeline.id));
}

void Device::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
}

void Device::beginFrame() {
    if (frameStarted) {
        return;
    }

    applySurfaceChanges();
    frameStarted = true;

    if (ring) {
        waitForFrame(frameIndex % kFramesInFlight);
        ring->beginFrame(frameIndex);
        endFrames();
    }

    uniformRing.beginFrame(frameIndex);
    collectQueries(frameIndex % kFramesInFlight);
    timer.beginFrame();
}

// The fence of the slot of the frame that opens signaled for the frame that ran as many frames ago as there are frames in flight, so the GPU finished every frame up to that one, and the producers of the video frames that those frames read last take their buffers back.
void Device::endFrames() noexcept {
    if (frameIndex < kFramesInFlight) {
        return;
    }

    const std::size_t finished = frameIndex - kFramesInFlight;
    const auto pending = std::ranges::find_if(endedFrames, [finished](const auto& ended) { return ended.first > finished; });
    for (auto ended = endedFrames.begin(); ended != pending; ++ended) {
        ended->second.end();
    }

    endedFrames.erase(endedFrames.begin(), pending);
}

// The regions of the upload ring and of the uniform ring that the frame writes were read by the frame that ran as many frames ago as there are frames in flight, so the CPU waits for its fence, which bounds how far it runs ahead of the GPU.
// A context without robustness never reports a GPU that stopped, so only the bound of the wait finds it.
void Device::waitForFrame(std::size_t slot) {
    Gl::Sync& fence = frameFences[slot];
    if (fence == nullptr) {
        return;
    }

    // The first wait hands the commands of the frame to the GPU.
    Gl::Bitfield flags = Gl::kSyncFlushCommandsBit;
    const GpuWait wait(adapterName);
    // clang-format off
    const bool finished = wait.until([&](std::chrono::nanoseconds slice) {
        if (gl.clientWaitSync(fence, std::exchange(flags, 0), static_cast<Gl::Uint64>(slice.count())) != Gl::kTimeoutExpired) {
            return true;
        }

        checkLost();
        return context->lost;
    });
    // clang-format on
    if (!finished) {
        context->lost = true;
        core::Log::error("{}", wait.describeSilence());
    }

    gl.deleteSync(fence);
    fence = nullptr;
}

// The bytes of a dynamic or a stream buffer reach it through a copy from the upload ring, or straight on WebGL2, whose browser stages them. OpenGL orders the write with the draws around it, so the passes before it read the old bytes and the passes after it the new ones.
void Device::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) try {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    const BufferRecord& record = buffers.get(buffer.id);
    BufferRules::checkWrite(record.description, offset, data.size());
    rules.writeBuffer(buffer, record.description.update);
    if (data.empty()) {
        return;
    }

    beginFrame();
    renewUniforms(record);

    if (!ring) {
        state.bindBuffer(Gl::kCopyWriteBuffer, record.name);
        gl.bufferSubData(Gl::kCopyWriteBuffer, static_cast<Gl::IntPtr>(offset), static_cast<Gl::SizeiPtr>(data.size()), data.data());
        return;
    }

    const UploadRing::Slice slice = ring->map(data.size());
    std::memcpy(slice.data, data.data(), data.size());
    ring->unmap();
    state.bindBuffer(Gl::kCopyReadBuffer, ring->getBuffer());
    state.bindBuffer(Gl::kCopyWriteBuffer, record.name);
    gl.copyBufferSubData(Gl::kCopyReadBuffer, Gl::kCopyWriteBuffer, static_cast<Gl::IntPtr>(slice.offset), static_cast<Gl::IntPtr>(offset), static_cast<Gl::SizeiPtr>(data.size()));
} catch (const std::runtime_error&) {
    takeFailure();
}

// OpenGL orders the copy with the draws around it.
void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRecord& from = buffers.get(source.id);
    const BufferRecord& to = buffers.get(destination.id);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    rules.copyBuffer(destination);
    from.copies = copies;
    renewUniforms(to);

    state.bindBuffer(Gl::kCopyReadBuffer, from.name);
    state.bindBuffer(Gl::kCopyWriteBuffer, to.name);
    gl.copyBufferSubData(Gl::kCopyReadBuffer, Gl::kCopyWriteBuffer, static_cast<Gl::IntPtr>(sourceOffset), static_cast<Gl::IntPtr>(destinationOffset), static_cast<Gl::SizeiPtr>(size));
}

// The buffer binds as the pixel unpack buffer, whose barrier the dispatch that wrote it covers. OpenGL ES reads compressed rows only one right after the other, so each row of blocks of a flat level goes by a call of its own, whose last row ends at the edge of the level, which may lie inside its blocks. A layer of an array or a cube array takes its whole level in one call, from rows that a copy packed when they hold bytes between them, since the driver of the Adreno 610 on Android 10 counts the size of a call into a layer from the top of the level and refuses every row but the first one.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    const BufferRecord& from = buffers.get(source.id);
    const ImageRecord& image = images.get(destination.id);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, capabilities);
    rules.copyBlocks();

    const PixelFormat format = image.description.format;
    const TextureType type = image.description.type;
    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const int blockHeight = ImageInfo::getBlock(format).height;
    const std::size_t rowPitch = ImageInfo::getBlockRowPitch(format, level.width);
    const auto rowBytes = static_cast<Gl::Sizei>(ImageInfo::getRowBytes(format, level.width));
    const Gl::Enum face = type == TextureType::Cube ? Gl::kTextureCubeMapPositiveX + static_cast<Gl::Enum>(layer) : image.target;
    const int rows = ImageInfo::getRowCount(format, level.height);
    if (isLayered(image.target)) {
        const bool packed = rows == 1 || rowPitch == static_cast<std::size_t>(rowBytes);
        if (!packed) {
            packBlockRows(source, offset, rowPitch, static_cast<std::size_t>(rowBytes), rows);
        }

        state.bindBuffer(Gl::kPixelUnpackBuffer, packed ? from.name : packedBlocks);
        state.editTexture(image.target, image.name);
        gl.compressedTexSubImage3D(image.target, mipLevel, 0, 0, layer, level.width, level.height, 1, image.pixel.internalFormat, rows * rowBytes, reinterpret_cast<const void*>(packed ? offset : 0));
        state.bindBuffer(Gl::kPixelUnpackBuffer, 0);
        return;
    }

    state.bindBuffer(Gl::kPixelUnpackBuffer, from.name);
    state.editTexture(image.target, image.name);
    for (int row = 0; row < rows; ++row) {
        const int top = row * blockHeight;
        const int height = std::min(blockHeight, level.height - top);
        const auto* blocks = reinterpret_cast<const void*>(offset + static_cast<std::size_t>(row) * rowPitch);
        gl.compressedTexSubImage2D(face, mipLevel, 0, top, level.width, height, image.pixel.internalFormat, rowBytes, blocks);
    }

    state.bindBuffer(Gl::kPixelUnpackBuffer, 0);
}

// Each copy takes new storage for the packed rows, so it never waits for the upload before it.
void Device::packBlockRows(Buffer source, std::size_t offset, std::size_t rowPitch, std::size_t rowBytes, int rows) {
    if (packedBlocks == 0) {
        gl.genBuffers(1, &packedBlocks);
    }

    BufferRecord& from = buffers.get(source.id);
    from.copies = copies;
    state.bindBuffer(Gl::kCopyReadBuffer, from.name);
    state.bindBuffer(Gl::kCopyWriteBuffer, packedBlocks);
    gl.bufferData(Gl::kCopyWriteBuffer, static_cast<Gl::SizeiPtr>(rowBytes * static_cast<std::size_t>(rows)), nullptr, Gl::kStreamCopy);
    for (std::size_t row = 0; row < static_cast<std::size_t>(rows); ++row) {
        gl.copyBufferSubData(Gl::kCopyReadBuffer, Gl::kCopyWriteBuffer, static_cast<Gl::IntPtr>(offset + row * rowPitch), static_cast<Gl::IntPtr>(row * rowBytes), static_cast<Gl::SizeiPtr>(rowBytes));
    }
}

std::size_t Device::checkImageWrites(std::span<const ImageWrite> writes) {
    std::size_t total = 0;
    for (const ImageWrite& write : writes) {
        ImageRules::checkWrite(images.get(write.image.id).description, write);
        total += UploadRing::align(write.pixels.size());
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return images.get(image.id).description; });
    return total;
}

void Device::uploadImagesFromMemory(std::span<const ImageWrite> writes) {
    state.bindBuffer(Gl::kPixelUnpackBuffer, 0);

    for (const ImageWrite& write : writes) {
        const ImageRecord& record = images.get(write.image.id);
        std::span<const std::byte> pixels = write.pixels;
        if (record.pixel.swapsRedBlue) {
            staging.resize(pixels.size());
            copyPixels(staging.data(), pixels, true);
            pixels = staging;
        }

        uploadRegion(record, write, toAddress(pixels.data()));
    }
}

void Device::uploadImagesThroughRing(std::span<const ImageWrite> writes, std::size_t total) {
    const UploadRing::Slice slice = ring->map(total);
    std::size_t cursor = 0;
    for (const ImageWrite& write : writes) {
        copyPixels(slice.data + cursor, write.pixels, images.get(write.image.id).pixel.swapsRedBlue);
        cursor += UploadRing::align(write.pixels.size());
    }

    ring->unmap();

    state.bindBuffer(Gl::kPixelUnpackBuffer, ring->getBuffer());
    cursor = slice.offset;
    for (const ImageWrite& write : writes) {
        uploadRegion(images.get(write.image.id), write, cursor);
        cursor += UploadRing::align(write.pixels.size());
    }

    state.bindBuffer(Gl::kPixelUnpackBuffer, 0);
}

// The pixels of every image go into the upload ring in one mapping, and the mip levels and layers of the textures copy them from it as a pixel unpack buffer. WebGL2 takes them from memory, which the browser stages itself.
void Device::writeImages(std::span<const ImageWrite> writes) try {
    if (isLost()) {
        return;
    }

    rules.writeImages();
    const std::size_t total = checkImageWrites(writes);
    if (total == 0) {
        return;
    }

    beginFrame();

    if (ring) {
        uploadImagesThroughRing(writes, total);
    } else {
        uploadImagesFromMemory(writes);
    }
} catch (const std::runtime_error&) {
    takeFailure();
}

// OpenGL fills every smaller level of every layer of the texture from its first level, and of a volume the slices too, in its place among the draws, copies and writes of the frame.
void Device::generateMipmaps(Image image) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    const ImageRecord& record = images.get(image.id);
    ImageRules::checkMipmaps(record.description, capabilities);
    rules.generateMipmaps();
    state.editTexture(record.target, record.name);
    gl.generateMipmap(record.target);
}

// The views of a pass draw into the layers of an array texture, and into the faces of a cube or a cube array through an array view of them, as into the later layers of an array on a driver that loses the first view there.
FramebufferCache::Attachment Device::toAttachment(Image image, int mipLevel, int layer, int views) {
    ImageRecord& record = images.get(image.id);
    const int firstLayer = layer + record.layer;
    const bool throughView = record.target != Gl::kTexture2dArray || (firstViewsLost && firstLayer != 0);
    if (views != 1 && throughView) {
        return {.image = image.id, .name = getLayeredView(record, mipLevel, firstLayer), .target = Gl::kTexture2dArray, .mipLevel = 0, .layer = 0, .views = views};
    }

    return {.image = image.id, .name = record.name, .target = record.target, .mipLevel = mipLevel, .layer = firstLayer, .views = views};
}

Gl::Uint Device::getLayeredView(ImageRecord& record, int mipLevel, int layer) {
    const auto found = std::ranges::find_if(record.layered, [mipLevel, layer](const LayeredView& view) { return view.mipLevel == mipLevel && view.layer == layer; });
    if (found != record.layered.end()) {
        return found->name;
    }

    record.layered.reserve(record.layered.size() + 1);
    Gl::Uint name = 0;
    gl.genTextures(1, &name);
    gl.textureView(name, Gl::kTexture2dArray, record.name, record.pixel.internalFormat, static_cast<Gl::Uint>(mipLevel), 1, static_cast<Gl::Uint>(layer), static_cast<Gl::Uint>(kMultiviewViews));
    record.layered.push_back({.mipLevel = mipLevel, .layer = layer, .name = name});
    return name;
}

Gl::Uint Device::getSingleFramebuffer(Image image, int mipLevel, int layer, std::string_view label) {
    FramebufferCache::Key key{.colorCount = 1};
    key.colors[0] = toAttachment(image, mipLevel, layer, 1);
    return framebuffers.get(key, label);
}

// The rules check the pass before the device records anything, and a pass whose recording fails closes again, so it leaves no pass open. The surfaces beyond the window draw with the samples of the window.
void Device::beginPass(const PassDesc& desc) try {
    if (isLost()) {
        return;
    }

    const bool known = desc.surface == 0 || findDrawable(desc.surface) != nullptr;
    const std::optional<int> samples = known ? std::optional<int>(surfaceSamples) : std::nullopt;
    const PassRules::Extent extent = rules.beginPass(desc, capabilities, samples, [this](Image image) { return findImage(image); });
    try {
        landPipelines();
        recordPass(desc, extent);
    } catch (...) {
        rules.abandonPass();
        throw;
    }
} catch (const std::runtime_error&) {
    takeFailure();
}

const ImageRules::Description* Device::findImage(Image image) const noexcept {
    const ImageRecord* record = images.find(image.id);
    return record == nullptr ? nullptr : &record->description;
}

// Whoever shows a flat image of its own reads its bottom row first, as OpenGL counts rows, while the faces of a cube keep their top row first on every graphics API, since a direction picks the texel and not the owner. A multisampled image of the device takes the rows of the image it resolves into, since a resolve turns none.
bool Device::isShownByItsOwner(const ColorAttachment& color) const noexcept {
    const ImageRecord* record = images.find((color.resolve.isValid() ? color.resolve : color.image).id);
    return record != nullptr && record->description.external && record->target != Gl::kTextureCubeMap;
}

// Each pass starts with the viewport on all of its attachments, no scissor, no stencil reference and a transparent blend color, as the passes of every device do.
void Device::recordPass(const PassDesc& desc, const PassRules::Extent& extent) {
    const bool swapchain = desc.colors.empty() && !desc.depthStencil;
    const bool shown = !desc.colors.empty() && isShownByItsOwner(desc.colors.front());
    beginFrame();
    pass = {};
    pass.upright = swapchain || shown;
    applied = nullptr;

    // Render targets keep their first row at the top, as the images that the device uploads do, while the swapchain keeps the bottom row of the window first, as the window system shows it, and so do the flat images that an owner outside the device shows, such as the eyes of an XR runtime.
    state.setRowsFlipped(!pass.upright);

    if (swapchain) {
        beginSwapchainPass(desc);
    } else {
        beginOffscreenPass(desc, extent);
    }

    if (pass.skipped) {
        return;
    }

    if (!desc.label.empty()) {
        debug.pushGroup(desc.label);
        pass.grouped = true;
    }

    applyPassDefaults();
}

void Device::applyPassDefaults() {
    state.setViewport({.x = 0, .y = 0, .width = pass.width, .height = pass.height});
    state.setScissorTest(false);
    state.applyStencilReference(0);
    state.applyBlendColor(math::Color::transparent());
}

// A pass into a surface makes its drawable current, whose default framebuffer the context then draws into, or the framebuffer that its window shows larger. A frame that presents with the window draws into a buffer of the window instead, whose first row the compositor shows at the top, so the pass keeps the first row at the top, as the passes into render targets do.
void Device::beginSwapchainPass(const PassDesc& desc) {
    pass.swapchain = true;
    pass.surface = desc.surface;
    Gl::Uint framebuffer = 0;
    if (desc.surface == 0) {
        if (!surfaceAttached || surfaceSize.width <= 0 || surfaceSize.height <= 0) {
            pass.skipped = true;
            return;
        }

        leaveDrawable(0);
        makeDrawableCurrent(0, *surfaceContext);
        if (!acquireWindowFrame()) {
            pass.skipped = true;
            return;
        }

        pass.width = surfaceSize.width;
        pass.height = surfaceSize.height;
        if (windowFrame) {
            framebuffer = windowFrames->getFramebuffer(*windowFrame);
            pass.upright = false;
            state.setRowsFlipped(true);
        } else if (surfaceScaled) {
            framebuffer = surfaceScaled->getFramebuffer();
        }
    } else {
        const Drawable& drawable = requireDrawable(desc.surface);
        if (drawable.size.width <= 0 || drawable.size.height <= 0) {
            pass.skipped = true;
            return;
        }

        leaveDrawable(desc.surface);
        makeDrawableCurrent(desc.surface, *drawable.context);
        pass.width = drawable.size.width;
        pass.height = drawable.size.height;
        framebuffer = drawable.scaled ? drawable.scaled->getFramebuffer() : 0;
    }

    timer.beginPass(desc.label, false);
    pass.framebuffer = framebuffer;
    if (framebuffer == 0) {
        state.bindWindowFramebuffer();
    } else {
        state.bindDrawFramebuffer(framebuffer);
    }

    state.setFramebufferSrgb(false);

    if (desc.load == Load::DontCare && framebuffer != 0) {
        const std::array<Gl::Enum, 2> attachments{Gl::kColorAttachment0, Gl::kDepthStencilAttachment};
        state.invalidate(attachments);
        return;
    }

    if (desc.load == Load::DontCare) {
        const std::array<Gl::Enum, 3> attachments{Gl::kColor, Gl::kDepth, Gl::kStencil};
        state.invalidate(attachments);
        return;
    }

    if (desc.load == Load::Clear) {
        const std::array<Gl::Float, 4> color{desc.clear.r, desc.clear.g, desc.clear.b, desc.clear.a};
        state.prepareClear();
        gl.clearBufferfv(Gl::kColor, 0, color.data());
        if (!desc.colorOnly || unneededContentsClear) {
            gl.clearBufferfi(Gl::kDepthStencil, 0, desc.clearDepth, desc.clearStencil);
            return;
        }

        // The drawable holds a depth and a stencil that the pass does not use, so a tile GPU neither loads nor stores them.
        const std::array<Gl::Enum, 2> window{Gl::kDepth, Gl::kStencil};
        const std::array<Gl::Enum, 1> attached{Gl::kDepthStencilAttachment};
        state.invalidate(framebuffer == 0 ? std::span<const Gl::Enum>(window) : std::span<const Gl::Enum>(attached));
    }
}

// A pass into the framebuffer of an owner outside the device draws into that framebuffer, whose attachments its owner keeps, and every other pass into the framebuffer of its attachments.
void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    pass.width = extent.width;
    pass.height = extent.height;
    pass.views = extent.views;

    FramebufferCache::Key key{.colorCount = desc.colors.size()};
    bool srgb = false;
    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorAttachment& color = desc.colors[index];
        key.colors[index] = toAttachment(color.image, color.mipLevel, color.layer, extent.views);
        pass.colors[index] = color;
        srgb = srgb || images.get(color.image.id).pixel.srgb;
    }

    pass.colorCount = desc.colors.size();

    if (desc.depthStencil) {
        const DepthStencilAttachment& depthStencil = *desc.depthStencil;
        const ImageRecord& record = images.get(depthStencil.image.id);
        key.depthStencil = toAttachment(depthStencil.image, depthStencil.mipLevel, depthStencil.layer, extent.views);
        key.stencil = record.pixel.stencil;
        pass.depthStencil = depthStencil;
        pass.stencil = record.pixel.stencil;
    }

    const ImageRecord* first = desc.colors.empty() ? nullptr : &images.get(desc.colors.front().image.id);
    const bool external = first != nullptr && first->description.framebuffer;
    pass.framebuffer = external ? first->name : framebuffers.get(key, desc.label);
    pass.srgb = srgb;
    if (pass.views == 1) {
        timer.beginPass(desc.label, false);
    } else {
        timer.skipFrame();
    }

    state.bindDrawFramebuffer(pass.framebuffer);
    state.setFramebufferSrgb(srgb);
    if (layersInvalidatedTogether) {
        keepLayersApart();
    }

    if (unneededContentsClear) {
        clearUnneededContents();
    }

    loadAttachments();
}

// A clear reaches the attached layer alone and spares a tile GPU loading it as an invalidate does, so it takes the place of the invalidate at the start of the pass, and the end of the pass discards no layer.
void Device::keepLayersApart() {
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        ColorAttachment& color = pass.colors[index];
        if (isLayered(images.get(color.image.id).target)) {
            color.load = color.load == Load::DontCare ? Load::Clear : color.load;
            color.store = Store::Store;
        }
    }

    if (!pass.depthStencil || !isLayered(images.get(pass.depthStencil->image.id).target)) {
        return;
    }

    DepthStencilAttachment& depth = *pass.depthStencil;
    depth.depthLoad = depth.depthLoad == Load::DontCare ? Load::Clear : depth.depthLoad;
    depth.stencilLoad = depth.stencilLoad == Load::DontCare ? Load::Clear : depth.stencilLoad;
    depth.depthStore = Store::Store;
    depth.stencilStore = Store::Store;
}

// A clear spares a tile GPU loading an attachment as an invalidate does.
void Device::clearUnneededContents() {
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        Load& load = pass.colors[index].load;
        load = load == Load::DontCare ? Load::Clear : load;
    }

    if (pass.depthStencil) {
        DepthStencilAttachment& depth = *pass.depthStencil;
        depth.depthLoad = depth.depthLoad == Load::DontCare ? Load::Clear : depth.depthLoad;
        depth.stencilLoad = depth.stencilLoad == Load::DontCare ? Load::Clear : depth.stencilLoad;
    }
}

// Attachments whose old contents the pass does not need are invalidated, which spares tile GPUs loading them, and the cleared ones are cleared with every channel open.
void Device::loadAttachments() {
    std::array<Gl::Enum, kMaxColorTargets + 2> discarded{};
    std::size_t discardedCount = 0;
    bool clears = false;
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        const Load load = pass.colors[index].load;
        if (load == Load::DontCare) {
            discarded[discardedCount++] = Gl::kColorAttachment0 + static_cast<Gl::Enum>(index);
        }

        clears = clears || load == Load::Clear;
    }

    if (pass.depthStencil) {
        const DepthStencilAttachment& depth = *pass.depthStencil;
        if (depth.depthLoad == Load::DontCare && (!pass.stencil || depth.stencilLoad == Load::DontCare)) {
            discarded[discardedCount++] = pass.stencil ? Gl::kDepthStencilAttachment : Gl::kDepthAttachment;
        } else if (depth.depthLoad == Load::DontCare) {
            discarded[discardedCount++] = Gl::kDepthAttachment;
        } else if (pass.stencil && depth.stencilLoad == Load::DontCare) {
            discarded[discardedCount++] = Gl::kStencilAttachment;
        }

        clears = clears || depth.depthLoad == Load::Clear || (pass.stencil && depth.stencilLoad == Load::Clear);
    }

    if (discardedCount > 0) {
        state.invalidate(std::span(discarded).first(discardedCount));
    }

    if (!clears) {
        return;
    }

    clearByDrawing();
    state.prepareClear();

    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        const ColorAttachment& color = pass.colors[index];
        if (color.load == Load::Clear && !isClearedByDrawing(color)) {
            const std::array<Gl::Float, 4> value{color.clear.r, color.clear.g, color.clear.b, color.clear.a};
            gl.clearBufferfv(Gl::kColor, static_cast<Gl::Int>(index), value.data());
        }
    }

    if (!pass.depthStencil || isDepthStencilClearedByDrawing()) {
        return;
    }

    const DepthStencilAttachment& depth = *pass.depthStencil;
    const bool clearsStencil = pass.stencil && depth.stencilLoad == Load::Clear;
    if (depth.depthLoad == Load::Clear && clearsStencil) {
        gl.clearBufferfi(Gl::kDepthStencil, 0, depth.clearDepth, depth.clearStencil);
        return;
    }

    if (depth.depthLoad == Load::Clear) {
        gl.clearBufferfv(Gl::kDepth, 0, &depth.clearDepth);
    }

    if (clearsStencil) {
        const Gl::Int stencil = depth.clearStencil;
        gl.clearBufferiv(Gl::kStencil, 0, &stencil);
    }
}

// A color attachment that the pass clears by drawing takes the clear in a framebuffer that holds it alone, since the driver that needs it reaches one sample of a later attachment through draw buffers that leave the first one out, and the pass gets its framebuffer back. A depth that the pass clears by drawing reaches the attachment through the depth of clip space that the depth range of the device maps onto it.
void Device::clearByDrawing() {
    bool drawn = false;
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        const ColorAttachment& color = pass.colors[index];
        if (color.load == Load::Clear && isClearedByDrawing(color)) {
            const Gl::Uint alone = getSingleFramebuffer(color.image, color.mipLevel, color.layer, "haylen-drawn-clear");
            drawnClear->clear(alone, color.clear, pass.width, pass.height);
            drawn = true;
        }
    }

    if (drawn) {
        state.bindDrawFramebuffer(pass.framebuffer);
    }

    if (!pass.depthStencil || !isDepthStencilClearedByDrawing()) {
        return;
    }

    const DepthStencilAttachment& depth = *pass.depthStencil;
    std::optional<float> clipDepth;
    if (depth.depthLoad == Load::Clear) {
        const bool zeroToOne = capabilities.depthRange == math::Mat4::DepthRange::ZeroToOne;
        clipDepth = zeroToOne ? depth.clearDepth : (depth.clearDepth * 2.0F) - 1.0F;
    }

    std::optional<std::uint8_t> stencil;
    if (pass.stencil && depth.stencilLoad == Load::Clear) {
        stencil = depth.clearStencil;
    }

    if (clipDepth || stencil) {
        drawnClear->clearDepthStencil(clipDepth, stencil, pass.colorCount, pass.width, pass.height);
    }
}

bool Device::isClearedByDrawing(const ColorAttachment& color) {
    const ImageRecord& record = images.get(color.image.id);
    if (samplesClearedByDrawing && record.description.sampleCount > 1) {
        return true;
    }

    return isLayerDrawnInto(record.target, color.layer, pass.views);
}

bool Device::isDepthStencilClearedByDrawing() {
    return isLayerDrawnInto(images.get(pass.depthStencil->image.id).target, pass.depthStencil->layer, pass.views);
}

// Whether a pass reaches the layer of an attachment that `glFramebufferTextureLayer` attaches only by drawing, on a driver whose clears reach the first layer whatever layer the framebuffer attaches, while the faces of a cube attach as targets of their own and the views of a pass of several views attach and clear together.
bool Device::isLayerDrawnInto(Gl::Enum target, int layer, int views) const noexcept {
    return laterLayersByDrawing && isLayered(target) && layer > 0 && views == 1;
}

bool Device::isLayered(Gl::Enum target) noexcept {
    return target == Gl::kTexture2dArray || target == Gl::kTexture3d || target == Gl::kTextureCubeMapArray;
}

StateCache::Rectangle Device::toWindow(const math::Rect2D& pixels) const noexcept {
    const auto left = static_cast<Gl::Int>(std::lround(pixels.x));
    const auto right = static_cast<Gl::Int>(std::lround(pixels.x + pixels.width));
    const auto top = static_cast<Gl::Int>(std::lround(pixels.y));
    const auto bottom = static_cast<Gl::Int>(std::lround(pixels.y + pixels.height));
    const Gl::Int first = pass.upright ? pass.height - bottom : top;
    return {.x = left, .y = first, .width = std::max(0, right - left), .height = std::max(0, bottom - top)};
}

void Device::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);

    if (!pass.skipped) {
        state.setViewport(toWindow(pixels));
    }
}

void Device::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);

    if (!pass.skipped) {
        state.setScissorTest(true);
        state.setScissor(toWindow(pixels));
    }
}

void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    rules.requirePass();
    PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyPipeline(pipeline, record.description);
    if (bundles.record(pipeline)) {
        return;
    }

    if (pass.skipped) {
        return;
    }

    applied = &record;
    appliedShader = applied->shader.get();
    appliedUnits = 0;
    state.useProgram(appliedShader->getName());
    appliedShader->setFlipped(!pass.upright);
    state.bindVertexArray(applied->vertexArray->getName());
    state.applyRaster(applied->raster);
}

void Device::applyBindings(const Bindings& bindings) try {
    if (isLost()) {
        return;
    }

    rules.applyBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    if (bundles.record(bindings)) {
        return;
    }

    if (pass.skipped) {
        return;
    }

    std::array<Gl::Uint, kMaxVertexBuffers> vertexBuffers{};
    for (std::size_t index = 0; index < applied->description.bufferCount; ++index) {
        vertexBuffers[index] = buffers.get(bindings.vertexBuffers[index].id).name;
    }

    Gl::Uint indexBuffer = 0;
    if (applied->indexed) {
        indexBuffer = buffers.get(bindings.indexBuffer.id).name;
        indexOffset = bindings.indexOffset;
    }

    selectShader(bindings.textures);
    bindUniformBuffers(bindings.uniformBuffers);
    bindConversions(bindings.textures);
    bindStorageBuffers(bindings.storageBuffers);
    applied->vertexArray->bind(vertexBuffers, bindings.vertexOffsets, indexBuffer);
    bindUnits(bindings.textures, bindings.samplers);
    bindApplied();
} catch (const std::runtime_error&) {
    takeFailure();
}

const BufferRules::Description* Device::findBuffer(Buffer buffer) const noexcept {
    const BufferRecord* record = buffers.find(buffer.id);
    return record == nullptr ? nullptr : &record->description;
}

const SamplerRules::Description* Device::findSampler(Sampler sampler) const noexcept {
    const SamplerRecord* record = samplers.find(sampler.id);
    return record == nullptr ? nullptr : &record->description;
}

// A sampler of GLSL reads one kind of texture, so the frames of video among the textures, which lie in external textures, pick the program of the pipeline that reads them.
void Device::selectShader(std::span<const Image> textures) {
    std::uint32_t externalFrames = 0;
    const std::span<const std::size_t> frames = applied->shader->getFrames();
    for (std::size_t index = 0; index < frames.size(); ++index) {
        if (images.get(textures[frames[index]].id).target == Gl::kTextureExternal) {
            externalFrames |= 1U << index;
        }
    }

    appliedShader = &applied->shader->select(externalFrames);
    state.useProgram(appliedShader->getName());
    appliedShader->setFlipped(!pass.upright);
}

// Making an object of the device binds the program, the vertex array or the texture units it sets up, so the uniforms, the draws and the dispatches of the pipeline that the pass applied bind its state again, which the state cache makes free when nothing else bound since.
void Device::bindApplied() {
    state.useProgram(appliedShader->getName());
    if (applied->vertexArray) {
        state.bindVertexArray(applied->vertexArray->getName());
    }

    for (std::size_t unit = 0; unit < appliedUnits; ++unit) {
        const DrawUnit& bound = drawUnits[unit];
        state.bindTexture(unit, bound.target, bound.texture);
        state.bindSampler(unit, bound.sampler);
    }
}

// Each texture unit of the applied program reads the texture and the sampler of its pair, while an external texture reads through its own state, linear and clamped to its edges, which is what every driver samples it with.
void Device::bindUnits(std::span<const Image> textures, std::span<const Sampler> bound) {
    const std::span<const ShaderProgram::Unit> units = appliedShader->getUnits();
    for (std::size_t unit = 0; unit < units.size(); ++unit) {
        const ImageRecord& image = images.get(textures[units[unit].texture].id);
        const Gl::Uint sampler = image.target == Gl::kTextureExternal ? 0 : samplers.get(bound[units[unit].sampler].id).name;
        drawUnits[unit] = {.target = image.target, .texture = image.name, .sampler = sampler};
    }

    appliedUnits = units.size();
}

// A uniform block whose slot the bindings name a uniform buffer for reads the range of that buffer from the offset, and the other blocks read what `applyUniforms` gives them.
void Device::bindUniformBuffers(std::span<const BufferRange> ranges) {
    for (const ShaderProgram::Block& block : appliedShader->getBlocks()) {
        const BufferRange& range = ranges[static_cast<std::size_t>(block.slot)];
        if (!range.buffer.isValid() || !block.active) {
            continue;
        }

        const BufferRecord& record = buffers.get(range.buffer.id);
        state.bindUniformRange(static_cast<std::size_t>(block.slot), {.buffer = record.name, .offset = static_cast<Gl::IntPtr>(range.offset), .size = static_cast<Gl::SizeiPtr>(block.size)});
    }
}

// The conversion block of each stream frame reads the conversion of the image at the slot of the frame, which samples it in colors.
void Device::bindConversions(std::span<const Image> textures) {
    for (const ShaderProgram::Block& block : appliedShader->getBlocks()) {
        if (!block.frame || !block.active) {
            continue;
        }

        const ImageRecord& image = images.get(textures[*block.frame].id);
        const FrameConversion::Block conversion = FrameConversion::make(image.description);
        const auto point = static_cast<std::size_t>(block.slot);
        state.bindUniformRange(point, uniformRing.write(point, std::span<const std::byte>(conversion.data(), block.size)));
    }
}

// Each storage buffer of the program reads, or writes, the whole buffer at its slot through the binding point that its code names.
void Device::bindStorageBuffers(std::span<const Buffer> bound) {
    for (const StorageBinding& storage : appliedShader->getStorageBuffers()) {
        const BufferRecord& record = buffers.get(bound[static_cast<std::size_t>(storage.slot)].id);
        state.bindStorageBuffer(static_cast<std::size_t>(storage.binding), record.name);
    }
}

// Each storage image of the program writes the mip level at its slot through the image unit that its code names, every layer of an array or a volume at once, and reads it too when the slot is readable.
void Device::bindStorageImages(std::span<const StorageImage> bound) {
    for (const StorageImageBinding& binding : appliedShader->getStorageImages()) {
        const StorageImage& storage = bound[static_cast<std::size_t>(binding.slot)];
        const ImageRecord& record = images.get(storage.image.id);
        const bool layered = binding.type != TextureType::Flat;
        const Gl::Enum access = binding.readable ? Gl::kReadWrite : Gl::kWriteOnly;
        gl.bindImageTexture(static_cast<Gl::Uint>(binding.binding), record.name, storage.mipLevel, layered ? 1 : 0, 0, access, record.pixel.internalFormat);
    }
}

void Device::applyUniforms(int slot, std::span<const std::byte> data) try {
    if (isLost()) {
        return;
    }

    rules.applyUniforms(slot, data.size());
    if (pass.skipped) {
        return;
    }

    const ShaderProgram::Block* block = appliedShader->findBlock(slot);
    if (block->active) {
        const auto point = static_cast<std::size_t>(slot);
        state.bindUniformRange(point, uniformRing.write(point, data));
    }
} catch (const std::runtime_error&) {
    takeFailure();
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();

    if (!pass.skipped) {
        state.applyStencilReference(value);
    }
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();

    if (!pass.skipped) {
        state.applyBlendColor(value);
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

    if (pass.skipped || count == 0 || instances == 0) {
        return;
    }

    bindApplied();
    if (!applied->indexed) {
        gl.drawArraysInstanced(applied->primitive, first, count, instances);
        return;
    }

    const std::uintptr_t start = static_cast<std::uintptr_t>(indexOffset) + static_cast<std::uintptr_t>(first) * applied->indexSize;
    gl.drawElementsInstanced(applied->primitive, count, applied->indexType, reinterpret_cast<const void*>(start), instances);
}

// The arguments and the count are offsets into the buffers bound to their targets, and a context without `Gl::Features::multiDrawIndirect` draws each record through a command of its own.
void Device::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    const BufferRecord& arguments = buffers.get(indirect.arguments.id);
    const BufferRecord* count = indirect.countBuffer.isValid() ? &buffers.get(indirect.countBuffer.id) : nullptr;
    rules.drawIndirect(indirect, arguments.description, count != nullptr ? &count->description : nullptr, capabilities);
    if (bundles.record(indirect)) {
        return;
    }

    if (pass.skipped || indirect.count == 0) {
        return;
    }

    bindApplied();
    state.bindBuffer(Gl::kDrawIndirectBuffer, arguments.name);
    const auto stride = static_cast<Gl::Sizei>(BufferRules::getDrawStride(indirect, applied->indexed));
    const auto records = static_cast<Gl::Sizei>(indirect.count);
    const auto* start = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(indirect.offset));
    if (count != nullptr) {
        state.bindBuffer(Gl::kParameterBuffer, count->name);
        const auto countOffset = static_cast<Gl::IntPtr>(indirect.countOffset);
        if (applied->indexed) {
            gl.multiDrawElementsIndirectCount(applied->primitive, applied->indexType, start, countOffset, records, stride);
        } else {
            gl.multiDrawArraysIndirectCount(applied->primitive, start, countOffset, records, stride);
        }
        return;
    }

    if (capabilities.multiDrawIndirect) {
        if (applied->indexed) {
            gl.multiDrawElementsIndirect(applied->primitive, applied->indexType, start, records, stride);
        } else {
            gl.multiDrawArraysIndirect(applied->primitive, start, records, stride);
        }
        return;
    }

    for (Gl::Sizei record = 0; record < records; ++record) {
        const auto* offset = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(indirect.offset) + (static_cast<std::uintptr_t>(record) * static_cast<std::uintptr_t>(stride)));
        if (applied->indexed) {
            gl.drawElementsIndirect(applied->primitive, applied->indexType, offset);
        } else {
            gl.drawArraysIndirect(applied->primitive, offset);
        }
    }
}

// A multisampled attachment resolves into the mip level and the layer of its image by a blit, which the scissor and the write masks would limit, or by a blit and a draw on a driver whose blits miss that layer.
void Device::resolveAttachments() {
    bool resolved = false;
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        const ColorAttachment& color = pass.colors[index];
        if (!color.resolve.isValid()) {
            continue;
        }

        const ImageRecord& record = images.get(color.resolve.id);
        const Gl::Uint target = getSingleFramebuffer(color.resolve, color.resolveMipLevel, color.resolveLayer, "haylen-resolve");
        resolved = true;
        if (laterBlitsByDrawing && isLayered(record.target) && color.resolveLayer > 0) {
            drawnResolve->resolve(pass.framebuffer, index, target, record.pixel.internalFormat, pass.width, pass.height);
            continue;
        }

        state.prepareClear();
        state.bindReadFramebuffer(pass.framebuffer);
        gl.readBuffer(Gl::kColorAttachment0 + static_cast<Gl::Enum>(index));
        state.bindDrawFramebuffer(target);
        gl.blitFramebuffer(0, 0, pass.width, pass.height, 0, 0, pass.width, pass.height, Gl::kColorBufferBit, Gl::kNearest);
    }

    if (resolved) {
        state.bindDrawFramebuffer(pass.framebuffer);
    }
}

void Device::discardAttachments() {
    std::array<Gl::Enum, kMaxColorTargets + 2> discarded{};
    std::size_t discardedCount = 0;
    for (std::size_t index = 0; index < pass.colorCount; ++index) {
        if (pass.colors[index].store == Store::Discard) {
            discarded[discardedCount++] = Gl::kColorAttachment0 + static_cast<Gl::Enum>(index);
        }
    }

    if (pass.depthStencil) {
        const DepthStencilAttachment& depth = *pass.depthStencil;
        if (depth.depthStore == Store::Discard && (!pass.stencil || depth.stencilStore == Store::Discard)) {
            discarded[discardedCount++] = pass.stencil ? Gl::kDepthStencilAttachment : Gl::kDepthAttachment;
        } else if (depth.depthStore == Store::Discard) {
            discarded[discardedCount++] = Gl::kDepthAttachment;
        } else if (pass.stencil && depth.stencilStore == Store::Discard) {
            discarded[discardedCount++] = Gl::kStencilAttachment;
        }
    }

    if (discardedCount > 0) {
        state.invalidate(std::span(discarded).first(discardedCount));
    }
}

void Device::endPass() try {
    if (isLost()) {
        return;
    }

    rules.endPass();

    if (!pass.skipped && pass.swapchain && pass.surface == 0) {
        drewSwapchain = true;
    } else if (!pass.skipped && pass.swapchain) {
        drawables[static_cast<std::size_t>(pass.surface - 1)].drawn = true;
    }

    const bool offscreen = !pass.skipped && !pass.swapchain;
    if (offscreen) {
        resolveAttachments();
    }

    timer.endPass();

    if (offscreen) {
        discardAttachments();
    }

    if (flushEachPass) {
        gl.flush();
    }

    if (pass.grouped) {
        debug.popGroup();
    }

    debug.checkErrors("a pass");
    applied = nullptr;
} catch (const std::runtime_error&) {
    takeFailure();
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
    const std::size_t slot = frameIndex % kFramesInFlight;
    QuerySetRecord& record = querySets.get(query.queries.id);
    gl.beginQuery(Gl::kAnySamplesPassed, record.getName(slot, static_cast<std::uint32_t>(index)));
    record.results.run(slot, index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(rules.endOcclusionQuery());
    gl.endQuery(Gl::kAnySamplesPassed);
}

void Device::beginBundle(const BundleDesc& desc) {
    if (isLost()) {
        return;
    }

    rules.beginBundle(desc, capabilities);
    bundles.begin(desc.label);
}

Device::Bundle Device::endBundle() {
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

// A compute pass binds no framebuffer, and each dispatch ends with a barrier over every kind of access, since OpenGL orders the writes of image units and storage blocks before nothing that reads them later otherwise, whether a dispatch, a draw, a copy or an indirect argument reads them.
void Device::beginComputePass(std::string_view label) try {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, capabilities);
    beginFrame();
    pass = {};
    applied = nullptr;
    if (!label.empty()) {
        debug.pushGroup(label);
        pass.grouped = true;
    }

    timer.beginPass(label, true);
} catch (const std::runtime_error&) {
    takeFailure();
}

void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyComputePipeline(pipeline, record.description);
    applied = &record;
    appliedShader = applied->shader.get();
    appliedUnits = 0;
    state.useProgram(appliedShader->getName());
}

void Device::applyComputeBindings(const ComputeBindings& bindings) try {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    flushCopies(bindings.storageBuffers);
    bindUniformBuffers(bindings.uniformBuffers);
    bindStorageBuffers(bindings.storageBuffers);
    bindStorageImages(bindings.storageImages);
    bindUnits(bindings.textures, bindings.samplers);
    bindApplied();
} catch (const std::runtime_error&) {
    takeFailure();
}

// A driver that runs a dispatch before the copies in front of it gets those copies first, only once the program writes a buffer that one of them reads.
void Device::flushCopies(std::span<const Buffer> bound) {
    if (!copiesFlushBeforeCompute) {
        return;
    }

    // clang-format off
    const bool overtakes = std::ranges::any_of(appliedShader->getStorageBuffers(), [&](const StorageBinding& storage) {
        return storage.writable && buffers.get(bound[static_cast<std::size_t>(storage.slot)].id).copies == copies;
    });
    // clang-format on
    if (overtakes) {
        gl.flush();
        ++copies;
    }
}

void Device::renewUniforms(const BufferRecord& written) noexcept {
    if (writtenUniformsBindAgain && written.description.usage.uniform) {
        state.forgetUniformRanges(written.name);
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

    bindApplied();
    gl.dispatchCompute(static_cast<Gl::Uint>(x), static_cast<Gl::Uint>(y), static_cast<Gl::Uint>(z));
    gl.memoryBarrier(Gl::kAllBarrierBits);
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.dispatchIndirect(buffer, record.description, offset);
    bindApplied();
    state.bindBuffer(Gl::kDispatchIndirectBuffer, record.name);
    gl.dispatchComputeIndirect(static_cast<Gl::IntPtr>(offset));
    gl.memoryBarrier(Gl::kAllBarrierBits);
}

void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    timer.endPass();
    if (pass.grouped) {
        debug.popGroup();
    }

    debug.checkErrors("a compute pass");
    applied = nullptr;
}

void Device::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    debug.pushGroup(name);
}

void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    debug.popGroup();
}

void Device::trim() try {
    rules.requireNoPass();

    if (context->isLost()) {
        return;
    }

    if (ring) {
        ring->trim();
    }

    uniformRing.trim();
} catch (const std::runtime_error&) {
    takeFailure();
}

std::size_t Device::getSpareBytes() const noexcept {
    return (ring ? ring->getSpareBytes() : 0) + uniformRing.getSpareBytes();
}

// The depth and stencil of the window are never kept past the frame, so they are invalidated before the swap, and the fence of the frame tells a later frame when its regions of the upload ring and of the uniform ring are free, and on WebGL2 when the GPU can take another frame.
// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() try {
    if (isLost()) {
        rules.abandonFrame();
        endWindowFrame();
        return;
    }

    rules.commit();
    landPipelines();
    context->deletions.collect();

    beginFrame();
    timer.endFrame();
    presentCurrentDrawable();
    endWindowFrame();

    for (Drawable& drawable : drawables) {
        presentedSinceWait = presentedSinceWait || drawable.presented;
        drawable.drawn = false;
        drawable.presented = false;
    }

    presentedSinceWait = presentedSinceWait || presentedSwapchain;
    drewSwapchain = false;
    presentedSwapchain = false;

    if (surfaceAttached) {
        makeDrawableCurrent(0, *surfaceContext);
    }

    // The other flavours waited for the fence of the slot as the frame opened. A frame of WebGL2 that the platform played while the frame of the slot was still on the GPU replaces its fence, which the fence of this frame follows, since the GPU finishes the frames in order.
    Gl::Sync& fence = frameFences[frameIndex % kFramesInFlight];
    if (fence != nullptr) {
        gl.deleteSync(fence);
    }

    fence = gl.fenceSync(Gl::kSyncGpuCommandsComplete, 0);

    debug.checkErrors("the frame");
    checkLost();

    ++frameIndex;
    frameStarted = false;
} catch (const std::runtime_error&) {
    takeFailure();
    rules.abandonFrame();
    endWindowFrame();
}

// The swap of the context joins no transaction of the window, so a frame of OpenGL ES draws into a buffer that the transactions of the window show, where the platform offers them and the driver draws into its buffers, and presents through the swap elsewhere. A page shows the frame of WebGL2 with the changes of the document that the same task made, so the frame presents as always there.
void Device::presentWithWindow() {
    withWindow = true;
}

bool Device::paceWindow(int, std::function<void()>) {
    rules.requireNoPass();
    return false;
}

// OpenGL tells nothing of when a display shows a frame, so the platform reads the input of the next frame once the GPU finished the frame before the last one, which keeps one frame on the GPU while the next one records. A page may not wait for the GPU, so the device of WebGL2 waits for nothing, and `canTakeFrame` holds its frames back instead.
void Device::waitForDisplay() {
    rules.requireNoPass();

    if (!std::exchange(presentedSinceWait, false) || !ring || frameIndex < 2) {
        return;
    }

    waitForFrame((frameIndex - 2) % kFramesInFlight);
}

// OpenGL and OpenGL ES wait for their frames in flight on their fences as a frame opens and in `waitForDisplay`. A page may never wait for the GPU, so on WebGL2 the device takes no frame while the GPU still runs as many frames as it keeps in flight, which the status of the fence of the oldest of them tells without waiting. A lost context signals no fence, so it takes the frame whose commit finds it lost.
bool Device::canTakeFrame() const noexcept {
    if (!gl.isWeb() || context->isLost() || queryContextLoss()) {
        return true;
    }

    const Gl::Sync oldest = frameFences[frameIndex % kFramesInFlight];
    if (oldest == nullptr) {
        return true;
    }

    Gl::Int status = 0;
    gl.getSynciv(oldest, Gl::kSyncStatus, 1, nullptr, &status);
    return static_cast<Gl::Enum>(status) == Gl::kSignaled;
}

void Device::checkLost() {
    if (context->lost) {
        return;
    }

    context->lost = queryContextLoss() || context->isLost();
    if (context->lost) {
        core::Log::error("The OpenGL context of the GPU device was lost, so the device stops drawing.");
    }
}

// A call that failed because the context went away ends as every call of a lost device does, and any other failure goes on to the caller.
void Device::takeFailure() {
    checkLost();
    if (!isLost()) {
        throw;
    }
}

bool Device::queryContextLoss() const noexcept {
#if defined(__EMSCRIPTEN__)
    return emscripten_is_webgl_context_lost(canvasContext) != 0;
#else
    return gl.getFeatures().robustness && gl.getGraphicsResetStatus() != Gl::kNoError;
#endif
}

// A size that changes during a frame applies from the next one, so the passes of a frame draw into one framebuffer.
void Device::resizeSurface(const Surface::Size& size) {
    rules.requireNoPass();
    nextSurfaceSize = size;

    if (!frameStarted) {
        applySurfaceChanges();
    }
}

// Setting the interval of a drawable makes it current, which only happens between frames.
void Device::setVsync(bool value) {
    rules.requireNoPass();
    nextVsync = value;

    if (!frameStarted) {
        applySurfaceChanges();
    }
}

// The platform may make another drawable current or none while the window is away, so the next pass makes its drawable current again.
void Device::detachSurface() {
    rules.releaseSurface(0);
    surfaceAttached = false;
    currentSurface = -1;

    if (windowFrames) {
        windowFrames->destroyBuffers();
    }
}

// The objects of the device live in its context, so the platform keeps the context while the window is away and hands the same one back with the new drawable, whose size replaces any size that the window had before it went.
void Device::attachSurface(const Surface& surface) {
    rules.requireNoPass();
    SurfaceRules::requireContext(surface.kind == SurfaceKind::Gl && surface.gl == surfaceContext);

    surfaceContext->makeCurrent();
    surfaceContext->setSwapInterval(surface.vsync ? 1 : 0);
    currentSurface = 0;
    surfaceSize = surface.size;
    nextSurfaceSize.reset();
    scaleDrawable(surfaceScaled, surface.size);
    surfaceAttached = true;
    surfaceVsync = surface.vsync;
    surfaceTransparent = surface.transparent;
    configureWindowFrames();
}

std::unique_ptr<Device::Readback> Device::readImage(Image image, int width, int height, PixelLayout layout) try {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRecord& record = images.get(image.id);
    rules.readImage(image, record.description);
    ImageRules::checkReadback(record.description, width, height);
    const Gl::Uint framebuffer = getSingleFramebuffer(image, 0, 0, "haylen-readback");

    // Float targets come back as four floats a pixel and the others as four bytes, the two forms that every version of OpenGL reads, and their rows lie one after the other without padding.
    const bool floats = record.pixel.floating || record.pixel.halfFloating || record.pixel.packedFloating;
    const PixelFormat readFormat = floats ? PixelFormat::Rgba32Float : PixelFormat::Rgba8;
    const std::size_t rowBytes = ImageInfo::getRowBytes(readFormat, width);
    auto copy = std::make_unique<Staging>(context, makeBufferName(false), Staging::Description{.target = Gl::kPixelPackBuffer, .size = rowBytes * static_cast<std::size_t>(height), .rowPitch = rowBytes});
    context->state.bindReadFramebuffer(framebuffer);
    gl.readPixels(0, 0, width, height, Gl::kRgba, floats ? Gl::kFloat : Gl::kUnsignedByte, nullptr);
    context->state.bindBuffer(Gl::kPixelPackBuffer, 0);
    copy->fence(*context);
    return std::make_unique<MappedReadback>(std::move(copy), MappedReadback::Pixels{.format = readFormat, .layout = layout, .width = width, .height = height});
} catch (const std::runtime_error&) {
    takeFailure();
    return MappedReadback::lostImage();
}

// The copy takes its place in the command stream after the frames that the device committed, so it reads what they left in the buffer.
std::unique_ptr<Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) try {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    BufferRecord& record = buffers.get(buffer.id);
    rules.readBuffer(buffer, record.description);
    BufferRules::checkRead(record.description, offset, size);
    record.copies = copies;

    const bool indices = record.description.usage.index;
    auto copy = std::make_unique<Staging>(context, makeBufferName(indices), Staging::Description{.target = Gl::kCopyWriteBuffer, .usage = indices ? indexReadUsage : Gl::kStreamRead, .size = size, .rowPitch = size});
    context->state.bindBuffer(Gl::kCopyReadBuffer, record.name);
    gl.copyBufferSubData(Gl::kCopyReadBuffer, Gl::kCopyWriteBuffer, static_cast<Gl::IntPtr>(offset), 0, static_cast<Gl::SizeiPtr>(size));
    copy->fence(*context);
    return std::make_unique<MappedReadback>(std::move(copy), size);
} catch (const std::runtime_error&) {
    takeFailure();
    return MappedReadback::lostBuffer();
}

// The drawable takes the swap interval of its surface while it is current, and the window takes its own back, since some platforms keep the interval with the context rather than with the drawable.
int Device::addSurface(const Surface& added) {
    rules.requireNoPass();
    if (added.kind != SurfaceKind::Gl || added.gl == nullptr) {
        throw std::runtime_error("The OpenGL device draws only into a surface that holds another drawable of the context of the window, which the platform makes for it.");
    }

    added.gl->makeCurrent();
    added.gl->setSwapInterval(added.vsync ? 1 : 0);
    currentSurface = -1;

    if (surfaceAttached) {
        makeDrawableCurrent(0, *surfaceContext);
        surfaceContext->setSwapInterval(surfaceVsync ? 1 : 0);
    }

    Drawable made{.context = added.gl, .size = added.size};
    scaleDrawable(made.scaled, added.size);
    const auto free = std::ranges::find(drawables, nullptr, &Drawable::context);
    if (free != drawables.end()) {
        *free = std::move(made);
        return static_cast<int>(free - drawables.begin()) + 1;
    }

    drawables.push_back(std::move(made));
    return static_cast<int>(drawables.size());
}

void Device::resizeSurface(int number, const Surface::Size& size) {
    rules.requireNoPass();
    Drawable& drawable = requireDrawable(number);
    drawable.nextSize = size;

    if (!frameStarted) {
        applySurfaceChanges();
    }
}

void Device::applySurfaceChanges() {
    if (nextSurfaceSize) {
        surfaceSize = *nextSurfaceSize;
        scaleDrawable(surfaceScaled, surfaceSize);
        configureWindowFrames();
        nextSurfaceSize.reset();
    }

    for (Drawable& drawable : drawables) {
        if (drawable.nextSize) {
            drawable.size = *drawable.nextSize;
            scaleDrawable(drawable.scaled, drawable.size);
            drawable.nextSize.reset();
        }
    }

    if (nextVsync) {
        applyVsync(*nextVsync);
        nextVsync.reset();
    }
}

// Some platforms keep the interval with the context rather than with the drawable, so every drawable takes it while it is current, and the window comes last.
void Device::applyVsync(bool value) {
    surfaceVsync = value;
    for (std::size_t index = 0; index < drawables.size(); ++index) {
        if (GlContext* drawable = drawables[index].context) {
            makeDrawableCurrent(static_cast<int>(index) + 1, *drawable);
            drawable->setSwapInterval(value ? 1 : 0);
        }
    }

    if (surfaceAttached) {
        makeDrawableCurrent(0, *surfaceContext);
        surfaceContext->setSwapInterval(value ? 1 : 0);
    }
}

// The window becomes current again before the drawable goes, since the platform destroys the drawable once the surface is removed.
void Device::removeSurface(int number) {
    rules.releaseSurface(number);
    Drawable& drawable = requireDrawable(number);

    if (currentSurface == number) {
        currentSurface = -1;

        if (surfaceAttached) {
            makeDrawableCurrent(0, *surfaceContext);
        }
    }

    drawable = {};
}

Device::Drawable* Device::findDrawable(int number) noexcept {
    if (number < 1 || static_cast<std::size_t>(number) > drawables.size()) {
        return nullptr;
    }

    Drawable& drawable = drawables[static_cast<std::size_t>(number - 1)];
    return drawable.context == nullptr ? nullptr : &drawable;
}

Device::Drawable& Device::requireDrawable(int number) {
    return SurfaceRules::require(findDrawable(number));
}

// A surface whose window shows its drawable larger draws into a framebuffer of the size of the drawable, with the samples of the window, and the others draw into their default framebuffer.
void Device::scaleDrawable(std::unique_ptr<ScaledDrawable>& scaled, const Surface::Size& size) try {
    if (!size.isScaled() || size.width <= 0 || size.height <= 0) {
        scaled.reset();
        return;
    }

    if (scaled == nullptr) {
        scaled = std::make_unique<ScaledDrawable>(*context, size, surfaceSamples);
        return;
    }

    scaled->resize(size);
} catch (const std::runtime_error&) {
    takeFailure();
    scaled.reset();
}

void Device::makeDrawableCurrent(int number, GlContext& drawable) {
    if (currentSurface != number) {
        drawable.makeCurrent();
        currentSurface = number;
    }
}

// Some drivers, such as the software rasterizer of Mesa, keep the back buffer of a drawable only while it is current, so a pass into another drawable presents the drawable it leaves, which the rules allow since the swapchain passes of a frame into one surface follow one another.
void Device::leaveDrawable(int next) {
    if (currentSurface != next) {
        presentCurrentDrawable();
    }
}

void Device::presentCurrentDrawable() {
    if (currentSurface == 0 && drewSwapchain && windowFrame) {
        windowFrames->present(*std::exchange(windowFrame, std::nullopt));
        drewSwapchain = false;
        presentedSwapchain = true;
        return;
    }

    if (currentSurface == 0 && drewSwapchain) {
        presentDrawable(0, *surfaceContext, surfaceScaled.get());
        drewSwapchain = false;
        presentedSwapchain = true;
        return;
    }

    if (currentSurface > 0) {
        Drawable& drawable = requireDrawable(currentSurface);
        if (drawable.drawn) {
            presentDrawable(currentSurface, *drawable.context, drawable.scaled.get());
            drawable.drawn = false;
            drawable.presented = true;
        }
    }
}

// The frames that present with the window take the size and the samples of the drawable of the window and the colors that the window shows.
void Device::configureWindowFrames() {
    if (!windowFrames) {
        return;
    }

    const bool displayP3 = displayP3Asked && displayP3Missing.empty();
    const WindowTransactions::ColorSpace colorSpace = displayP3 ? WindowTransactions::ColorSpace::DisplayP3 : WindowTransactions::ColorSpace::Srgb;
    windowFrames->configure({.width = surfaceSize.width, .height = surfaceSize.height, .samples = surfaceSamples, .colorSpace = colorSpace, .transparent = surfaceTransparent});
}

// A frame that moves native views presents with the window where the window takes such frames, and so does every frame while the window has not shown the last frame that it took, so the frames keep their order.
bool Device::presentsWithWindow() {
    if (!windowFrames) {
        return false;
    }

    if (!withWindow && windowFrames->getWindow().preparePlainPresent()) {
        return false;
    }

    return windowFrames->isAvailable() && windowFrames->makeBuffers();
}

// The first pass of a frame into the window tells whether the frame presents with the window. A window that keeps every buffer that long leaves the frame without one, as a swapchain that keeps every image does, so the passes of the frame into the window draw nothing and the next frame asks again.
bool Device::acquireWindowFrame() {
    if (std::exchange(windowFrameAsked, true)) {
        return !windowFrameMissing;
    }

    if (!presentsWithWindow()) {
        return true;
    }

    std::uint32_t index = 0;
    if (!windowFrames->acquire(WindowFrames::kAcquireTimeout, index)) {
        windowFrameMissing = true;
        return false;
    }

    windowFrame = index;
    return true;
}

// A frame that ends without presenting its buffer, such as one of a lost context, gives the buffer back.
void Device::endWindowFrame() noexcept {
    if (windowFrame) {
        windowFrames->abandon(*windowFrame);
        windowFrame.reset();
    }

    windowFrameAsked = false;
    windowFrameMissing = false;
    withWindow = false;
}

// The depth and stencil of a drawable are never kept past the frame, so they are invalidated before the swap, and a drawable that its window shows larger is drawn over the window first.
void Device::presentDrawable(int number, GlContext& drawable, ScaledDrawable* scaled) {
    makeDrawableCurrent(number, drawable);

    if (scaled != nullptr) {
        state.bindDrawFramebuffer(scaled->getFramebuffer());
        const std::array<Gl::Enum, 1> depth{Gl::kDepthStencilAttachment};
        state.invalidate(depth);
        scaled->present();
    }

    const std::array<Gl::Enum, 2> attachments{Gl::kDepth, Gl::kStencil};
    state.bindDrawFramebuffer(0);
    state.invalidate(attachments);
    drawable.swapBuffers();
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return capture.getSupport();
}

gpu::Device::DynamicRange Device::getDynamicRange() const {
    return {.missing = "OpenGL, OpenGL ES and WebGL2 offer no swapchain of extended range that every driver takes, so their windows show standard range."};
}

// The context of the window tells whether its platform shows its drawables in the colors of Display P3, which the drawables beyond the window share.
gpu::Device::Gamut Device::getGamut() const {
    if (!displayP3Asked) {
        return {};
    }

    return {.displayP3 = displayP3Missing.empty(), .missing = displayP3Missing};
}

void Device::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path Device::endCapture() {
    return capture.end(rules);
}

} // namespace haylen::gpu::opengl
