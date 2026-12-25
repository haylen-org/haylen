// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `1cf7137c25ebae06045940448bd83c82c80e53f442fbee2f393a51a8da28de0a`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsPacerClient.hpp"
#include "haylen/gpu/GraphicsPreparationClient.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/gpu/NativeInteropClient.hpp"
#include "haylen/gpu/PipelineState.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/gpu/ReadbackLayout.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GraphicsDevice`, whose object fills the table of the contract with the functions of the class.
class GraphicsDeviceProvider {
  public:
    virtual ~GraphicsDeviceProvider() = default;

    GraphicsDeviceProvider(const GraphicsDeviceProvider&) = delete;
    GraphicsDeviceProvider& operator=(const GraphicsDeviceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GraphicsDeviceClient getClient() noexcept {
        return GraphicsDeviceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GraphicsDeviceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GraphicsDeviceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual Api getApi() noexcept = 0;
    [[nodiscard]] virtual Language getLanguage() noexcept = 0;
    [[nodiscard]] virtual DeviceCapabilities getCapabilities() noexcept = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::FormatSupport getFormatSupport(PixelFormat format) noexcept = 0;
    [[nodiscard]] virtual NativeHandles getNativeHandles() noexcept = 0;
    [[nodiscard]] virtual NativeInteropClient::Image getNativeImage(HaylenHandle image) = 0;
    [[nodiscard]] virtual NativeInteropClient::Buffer getNativeBuffer(HaylenHandle buffer) = 0;
    [[nodiscard]] virtual NativeInteropClient::Scope beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) = 0;
    virtual void endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) = 0;
    [[nodiscard]] virtual std::string_view getAdapterName() = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::FrameTime getFrameTime() noexcept = 0;
    virtual void setPassTiming(bool enabled) = 0;
    virtual void readPassTimes(HaylenSink times) noexcept = 0;
    [[nodiscard]] virtual double getInputAge() noexcept = 0;
    virtual void readPools(HaylenSink pools) = 0;
    [[nodiscard]] virtual std::uint64_t getSpareBytes() noexcept = 0;
    [[nodiscard]] virtual bool isLost() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle makeBuffer(const GraphicsDeviceClient::BufferOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeImage(const GraphicsDeviceClient::ImageOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeSampler(const GraphicsDeviceClient::SamplerOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeProgram(const GraphicsDeviceClient::ProgramOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makePipeline(const GraphicsDeviceClient::PipelineOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeComputePipeline(const GraphicsDeviceClient::ComputePipelineOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeView(const GraphicsDeviceClient::ViewOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle importImage(const GraphicsDeviceClient::ExternalImage& image) = 0;
    [[nodiscard]] virtual HaylenHandle importFrame(const GraphicsDeviceClient::ExternalFrame& frame) = 0;
    [[nodiscard]] virtual GraphicsPreparationClient prepareProgram(const GraphicsDeviceClient::ProgramOptions& program, GraphicsQueueClient queue) = 0;
    [[nodiscard]] virtual PipelineState getPipelineState(HaylenHandle pipeline) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::PipelineCounts getPipelineCounts() noexcept = 0;
    virtual void keepPipelines(GraphicsQueueClient queue) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::TileLayout getTileLayout(const GraphicsDeviceClient::ImageOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeTilePool(const GraphicsDeviceClient::TilePoolOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeQuerySet(const GraphicsDeviceClient::QuerySetOptions& options) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::Occlusion getOcclusion(HaylenHandle queries, std::int32_t index) = 0;
    virtual void continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getLastSlot() noexcept = 0;
    virtual void destroyBuffer(HaylenHandle buffer) noexcept = 0;
    virtual void destroyImage(HaylenHandle image) noexcept = 0;
    virtual void destroySampler(HaylenHandle sampler) noexcept = 0;
    virtual void destroyProgram(HaylenHandle program) noexcept = 0;
    virtual void destroyPipeline(HaylenHandle pipeline) noexcept = 0;
    virtual void destroyBundle(HaylenHandle bundle) noexcept = 0;
    virtual void destroyQuerySet(HaylenHandle queries) noexcept = 0;
    virtual void destroyTilePool(HaylenHandle pool) noexcept = 0;
    virtual void writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) = 0;
    virtual void copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) = 0;
    virtual void copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) = 0;
    virtual void bindTiles(std::span<const HaylenGpuGraphicsDeviceTileBinding> bindings) = 0;
    virtual void writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) = 0;
    virtual void generateMipmaps(HaylenHandle image) = 0;
    virtual void beginPass(const GraphicsDeviceClient::PassOptions& options) = 0;
    [[nodiscard]] virtual std::int32_t getPassTurns() noexcept = 0;
    virtual void applyViewport(haylen::math::Rect2D pixels) = 0;
    virtual void applyScissor(haylen::math::Rect2D pixels) = 0;
    virtual void applyPipeline(HaylenHandle pipeline) = 0;
    virtual void applyBindings(const GraphicsDeviceClient::Bindings& bindings) = 0;
    virtual void applyUniforms(std::int32_t slot, std::span<const std::byte> data) = 0;
    virtual void applyStencilReference(std::uint32_t value) = 0;
    virtual void applyBlendColor(haylen::math::Color value) = 0;
    virtual void draw(std::int32_t first, std::int32_t count, std::int32_t instances) = 0;
    virtual void drawIndirect(const GraphicsDeviceClient::IndirectDraws& draws) = 0;
    virtual void endPass() = 0;
    virtual void beginOcclusionQuery(std::int32_t index) = 0;
    virtual void endOcclusionQuery() = 0;
    virtual void beginBundle(const GraphicsDeviceClient::BundleOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle endBundle() = 0;
    virtual void runBundle(HaylenHandle bundle) = 0;
    virtual void beginComputePass(std::string_view label) = 0;
    virtual void applyComputePipeline(HaylenHandle pipeline) = 0;
    virtual void applyComputeBindings(const GraphicsDeviceClient::Bindings& bindings) = 0;
    virtual void dispatch(std::int32_t x, std::int32_t y, std::int32_t z) = 0;
    virtual void dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) = 0;
    virtual void endComputePass() = 0;
    virtual void pushDebugGroup(std::string_view name) = 0;
    virtual void popDebugGroup() = 0;
    virtual void commit() = 0;
    virtual void presentWithWindow() = 0;
    virtual void waitForDisplay() = 0;
    [[nodiscard]] virtual bool canTakeFrame() noexcept = 0;
    [[nodiscard]] virtual bool paceWindow(std::int32_t framesPerSecond, GraphicsPacerClient pacer) = 0;
    virtual void trim() = 0;
    virtual void resizeSurface(std::int32_t surface, const GraphicsDeviceClient::Size& size) = 0;
    virtual void setVsync(bool value) = 0;
    virtual void detachSurface() = 0;
    virtual void attachSurface(const GraphicsDeviceClient::Surface& surface) = 0;
    [[nodiscard]] virtual std::int32_t addSurface(const GraphicsDeviceClient::Surface& surface) = 0;
    virtual void removeSurface(std::int32_t surface) = 0;
    [[nodiscard]] virtual GraphicsReadbackClient readImage(HaylenHandle image, std::int32_t width, std::int32_t height, ReadbackLayout layout) = 0;
    [[nodiscard]] virtual GraphicsReadbackClient readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::CaptureSupport getCaptureSupport() = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::DynamicRange getDynamicRange() = 0;
    [[nodiscard]] virtual GraphicsDeviceClient::Gamut getGamut() = 0;
    virtual void beginCapture(std::string_view path) = 0;
    [[nodiscard]] virtual std::string_view endCapture() = 0;
    virtual void release() noexcept = 0;

  protected:
    GraphicsDeviceProvider() = default;

  private:
    static uint32_t getApiEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getApi", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<GraphicsDeviceProvider*>(self)->getApi()); });
    }

    static uint32_t getLanguageEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getLanguage", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<GraphicsDeviceProvider*>(self)->getLanguage()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenGpuDeviceCapabilities* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getCapabilities", {}}, [&]() noexcept { *result = DeviceCapabilities::toC(static_cast<GraphicsDeviceProvider*>(self)->getCapabilities()); });
    }

    static void getFormatSupportEntry(void* self, uint32_t format, HaylenGpuGraphicsDeviceFormatSupport* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getFormatSupport", {}}, [&]() noexcept { *result = GraphicsDeviceClient::FormatSupport::toC(static_cast<GraphicsDeviceProvider*>(self)->getFormatSupport(static_cast<PixelFormat>(format))); });
    }

    static void getNativeHandlesEntry(void* self, HaylenGpuNativeHandles* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getNativeHandles", {}}, [&]() noexcept { *result = NativeHandles::toC(static_cast<GraphicsDeviceProvider*>(self)->getNativeHandles()); });
    }

    static HaylenResult getNativeImageEntry(void* self, HaylenHandle image, HaylenGpuNativeInteropImage* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getNativeImage", {}}, [&] { *result = NativeInteropClient::Image::toC(static_cast<GraphicsDeviceProvider*>(self)->getNativeImage(image)); });
    }

    static HaylenResult getNativeBufferEntry(void* self, HaylenHandle buffer, HaylenGpuNativeInteropBuffer* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getNativeBuffer", {}}, [&] { *result = NativeInteropClient::Buffer::toC(static_cast<GraphicsDeviceProvider*>(self)->getNativeBuffer(buffer)); });
    }

    static HaylenResult beginNativeScopeEntry(void* self, const HaylenGpuNativeInteropUse* uses, size_t usesCount, HaylenGpuNativeInteropScope* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginNativeScope", {}}, [&] { *result = NativeInteropClient::Scope::toC(static_cast<GraphicsDeviceProvider*>(self)->beginNativeScope(usesCount == 0 ? std::span<const HaylenGpuNativeInteropUse>() : std::span<const HaylenGpuNativeInteropUse>(uses, usesCount))); });
    }

    static HaylenResult endNativeScopeEntry(void* self, const HaylenGpuNativeInteropUse* left, size_t leftCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endNativeScope", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->endNativeScope(leftCount == 0 ? std::span<const HaylenGpuNativeInteropUse>() : std::span<const HaylenGpuNativeInteropUse>(left, leftCount)); });
    }

    static HaylenResult getAdapterNameEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getAdapterName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GraphicsDeviceProvider*>(self)->getAdapterName()); });
    }

    static void getFrameTimeEntry(void* self, HaylenGpuGraphicsDeviceFrameTime* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getFrameTime", {}}, [&]() noexcept { *result = GraphicsDeviceClient::FrameTime::toC(static_cast<GraphicsDeviceProvider*>(self)->getFrameTime()); });
    }

    static HaylenResult setPassTimingEntry(void* self, bool enabled, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "setPassTiming", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->setPassTiming(enabled); });
    }

    static void readPassTimesEntry(void* self, HaylenSink times) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "readPassTimes", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->readPassTimes(times); });
    }

    static double getInputAgeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getInputAge", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->getInputAge(); });
    }

    static HaylenResult readPoolsEntry(void* self, HaylenSink pools, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "readPools", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->readPools(pools); });
    }

    static uint64_t getSpareBytesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getSpareBytes", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->getSpareBytes(); });
    }

    static bool isLostEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "isLost", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->isLost(); });
    }

    static HaylenResult makeBufferEntry(void* self, const HaylenGpuGraphicsDeviceBufferOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeBuffer", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_BUFFER_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.BufferOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeBuffer");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeBuffer(GraphicsDeviceClient::BufferOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeImageEntry(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeImage", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ImageOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeImage");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeImage(GraphicsDeviceClient::ImageOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeSamplerEntry(void* self, const HaylenGpuGraphicsDeviceSamplerOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeSampler", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_SAMPLER_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.SamplerOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeSampler");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeSampler(GraphicsDeviceClient::SamplerOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeProgramEntry(void* self, const HaylenGpuGraphicsDeviceProgramOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeProgram", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_PROGRAM_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ProgramOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeProgram");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeProgram(GraphicsDeviceClient::ProgramOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makePipelineEntry(void* self, const HaylenGpuGraphicsDevicePipelineOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makePipeline", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_PIPELINE_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.PipelineOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makePipeline");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makePipeline(GraphicsDeviceClient::PipelineOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeComputePipelineEntry(void* self, const HaylenGpuGraphicsDeviceComputePipelineOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeComputePipeline", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_COMPUTE_PIPELINE_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ComputePipelineOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeComputePipeline");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeComputePipeline(GraphicsDeviceClient::ComputePipelineOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeViewEntry(void* self, const HaylenGpuGraphicsDeviceViewOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeView", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_VIEW_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ViewOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeView");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeView(GraphicsDeviceClient::ViewOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult importImageEntry(void* self, const HaylenGpuGraphicsDeviceExternalImage* image, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "importImage", {{image == nullptr ? nullptr : &image->header, HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_IMAGE_TYPE, "haylen.gpu.GraphicsDevice.ExternalImage"}}}, [&] {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "importImage");
            *result = static_cast<GraphicsDeviceProvider*>(self)->importImage(GraphicsDeviceClient::ExternalImage::fromC(*image));
        });
        // clang-format on
    }

    static HaylenResult importFrameEntry(void* self, const HaylenGpuGraphicsDeviceExternalFrame* frame, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "importFrame", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_FRAME_TYPE, "haylen.gpu.GraphicsDevice.ExternalFrame"}}}, [&]() noexcept {
            if (frame != nullptr && frame->header.type == HAYLEN_GPU_GRAPHICS_DEVICE_EXTERNAL_FRAME_TYPE) {
                haylen::core::ContractArguments::release(frame->released);
                static_cast<GraphicsDeviceProvider*>(self)->releaseChain(frame->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "importFrame");
            const auto frameValue = GraphicsDeviceClient::ExternalFrame::fromC(*frame);
            handed.pass();
            *result = static_cast<GraphicsDeviceProvider*>(self)->importFrame(frameValue);
        });
        // clang-format on
    }

    static HaylenResult prepareProgramEntry(void* self, const HaylenGpuGraphicsDeviceProgramOptions* program, HaylenObject queue, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "prepareProgram", {{program == nullptr ? nullptr : &program->header, HAYLEN_GPU_GRAPHICS_DEVICE_PROGRAM_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ProgramOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(program->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "prepareProgram");
            haylen::core::ContractArguments::require(queue, GraphicsDeviceClient::kName, "prepareProgram", "queue");
            *result = static_cast<GraphicsDeviceProvider*>(self)->prepareProgram(GraphicsDeviceClient::ProgramOptions::fromC(*program), GraphicsQueueClient(queue)).getObject();
        });
        // clang-format on
    }

    static HaylenResult getPipelineStateEntry(void* self, HaylenHandle pipeline, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getPipelineState", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<GraphicsDeviceProvider*>(self)->getPipelineState(pipeline)); });
    }

    static void getPipelineCountsEntry(void* self, HaylenGpuGraphicsDevicePipelineCounts* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getPipelineCounts", {}}, [&]() noexcept { *result = GraphicsDeviceClient::PipelineCounts::toC(static_cast<GraphicsDeviceProvider*>(self)->getPipelineCounts()); });
    }

    static HaylenResult keepPipelinesEntry(void* self, HaylenObject queue, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "keepPipelines", {}}, [&] {
            haylen::core::ContractArguments::require(queue, GraphicsDeviceClient::kName, "keepPipelines", "queue");
            static_cast<GraphicsDeviceProvider*>(self)->keepPipelines(GraphicsQueueClient(queue));
        });
        // clang-format on
    }

    static HaylenResult getTileLayoutEntry(void* self, const HaylenGpuGraphicsDeviceImageOptions* options, HaylenGpuGraphicsDeviceTileLayout* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getTileLayout", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_IMAGE_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.ImageOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "getTileLayout");
            *result = GraphicsDeviceClient::TileLayout::toC(static_cast<GraphicsDeviceProvider*>(self)->getTileLayout(GraphicsDeviceClient::ImageOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult makeTilePoolEntry(void* self, const HaylenGpuGraphicsDeviceTilePoolOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeTilePool", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_TILE_POOL_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.TilePoolOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeTilePool");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeTilePool(GraphicsDeviceClient::TilePoolOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeQuerySetEntry(void* self, const HaylenGpuGraphicsDeviceQuerySetOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "makeQuerySet", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_QUERY_SET_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.QuerySetOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "makeQuerySet");
            *result = static_cast<GraphicsDeviceProvider*>(self)->makeQuerySet(GraphicsDeviceClient::QuerySetOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getOcclusionEntry(void* self, HaylenHandle queries, int32_t index, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getOcclusion", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<GraphicsDeviceProvider*>(self)->getOcclusion(queries, index)); });
    }

    static void continueHandlesEntry(void* self, uint32_t losses, uint64_t slots) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "continueHandles", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->continueHandles(losses, slots); });
    }

    static uint64_t getLastSlotEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getLastSlot", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->getLastSlot(); });
    }

    static void destroyBufferEntry(void* self, HaylenHandle buffer) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyBuffer", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyBuffer(buffer); });
    }

    static void destroyImageEntry(void* self, HaylenHandle image) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyImage", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyImage(image); });
    }

    static void destroySamplerEntry(void* self, HaylenHandle sampler) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroySampler", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroySampler(sampler); });
    }

    static void destroyProgramEntry(void* self, HaylenHandle program) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyProgram", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyProgram(program); });
    }

    static void destroyPipelineEntry(void* self, HaylenHandle pipeline) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyPipeline", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyPipeline(pipeline); });
    }

    static void destroyBundleEntry(void* self, HaylenHandle bundle) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyBundle", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyBundle(bundle); });
    }

    static void destroyQuerySetEntry(void* self, HaylenHandle queries) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyQuerySet", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyQuerySet(queries); });
    }

    static void destroyTilePoolEntry(void* self, HaylenHandle pool) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "destroyTilePool", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->destroyTilePool(pool); });
    }

    static HaylenResult writeBufferEntry(void* self, HaylenHandle buffer, uint64_t offset, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "writeBuffer", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->writeBuffer(buffer, offset, haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult copyBufferEntry(void* self, HaylenHandle source, uint64_t sourceOffset, HaylenHandle destination, uint64_t destinationOffset, uint64_t size, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "copyBuffer", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->copyBuffer(source, sourceOffset, destination, destinationOffset, size); });
    }

    static HaylenResult copyBlocksEntry(void* self, HaylenHandle source, uint64_t offset, HaylenHandle destination, int32_t mipLevel, int32_t layer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "copyBlocks", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->copyBlocks(source, offset, destination, mipLevel, layer); });
    }

    static HaylenResult bindTilesEntry(void* self, const HaylenGpuGraphicsDeviceTileBinding* bindings, size_t bindingsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "bindTiles", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->bindTiles(bindingsCount == 0 ? std::span<const HaylenGpuGraphicsDeviceTileBinding>() : std::span<const HaylenGpuGraphicsDeviceTileBinding>(bindings, bindingsCount)); });
    }

    static HaylenResult writeImagesEntry(void* self, const HaylenGpuGraphicsDeviceImageWrite* writes, size_t writesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "writeImages", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->writeImages(writesCount == 0 ? std::span<const HaylenGpuGraphicsDeviceImageWrite>() : std::span<const HaylenGpuGraphicsDeviceImageWrite>(writes, writesCount)); });
    }

    static HaylenResult generateMipmapsEntry(void* self, HaylenHandle image, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "generateMipmaps", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->generateMipmaps(image); });
    }

    static HaylenResult beginPassEntry(void* self, const HaylenGpuGraphicsDevicePassOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginPass", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_PASS_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.PassOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "beginPass");
            static_cast<GraphicsDeviceProvider*>(self)->beginPass(GraphicsDeviceClient::PassOptions::fromC(*options));
        });
        // clang-format on
    }

    static int32_t getPassTurnsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getPassTurns", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->getPassTurns(); });
    }

    static HaylenResult applyViewportEntry(void* self, HaylenRect pixels, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyViewport", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyViewport(haylen::core::ContractValues::fromC(pixels)); });
    }

    static HaylenResult applyScissorEntry(void* self, HaylenRect pixels, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyScissor", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyScissor(haylen::core::ContractValues::fromC(pixels)); });
    }

    static HaylenResult applyPipelineEntry(void* self, HaylenHandle pipeline, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyPipeline", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyPipeline(pipeline); });
    }

    static HaylenResult applyBindingsEntry(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyBindings", {{bindings == nullptr ? nullptr : &bindings->header, HAYLEN_GPU_GRAPHICS_DEVICE_BINDINGS_TYPE, "haylen.gpu.GraphicsDevice.Bindings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(bindings->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "applyBindings");
            static_cast<GraphicsDeviceProvider*>(self)->applyBindings(GraphicsDeviceClient::Bindings::fromC(*bindings));
        });
        // clang-format on
    }

    static HaylenResult applyUniformsEntry(void* self, int32_t slot, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyUniforms", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyUniforms(slot, haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult applyStencilReferenceEntry(void* self, uint32_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyStencilReference", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyStencilReference(value); });
    }

    static HaylenResult applyBlendColorEntry(void* self, HaylenColor value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyBlendColor", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyBlendColor(haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult drawEntry(void* self, int32_t first, int32_t count, int32_t instances, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "draw", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->draw(first, count, instances); });
    }

    static HaylenResult drawIndirectEntry(void* self, const HaylenGpuGraphicsDeviceIndirectDraws* draws, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "drawIndirect", {{draws == nullptr ? nullptr : &draws->header, HAYLEN_GPU_GRAPHICS_DEVICE_INDIRECT_DRAWS_TYPE, "haylen.gpu.GraphicsDevice.IndirectDraws"}}}, [&] {
            haylen::core::ContractChain::requireKnown(draws->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "drawIndirect");
            static_cast<GraphicsDeviceProvider*>(self)->drawIndirect(GraphicsDeviceClient::IndirectDraws::fromC(*draws));
        });
        // clang-format on
    }

    static HaylenResult endPassEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endPass", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->endPass(); });
    }

    static HaylenResult beginOcclusionQueryEntry(void* self, int32_t index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginOcclusionQuery", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->beginOcclusionQuery(index); });
    }

    static HaylenResult endOcclusionQueryEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endOcclusionQuery", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->endOcclusionQuery(); });
    }

    static HaylenResult beginBundleEntry(void* self, const HaylenGpuGraphicsDeviceBundleOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginBundle", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_GRAPHICS_DEVICE_BUNDLE_OPTIONS_TYPE, "haylen.gpu.GraphicsDevice.BundleOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "beginBundle");
            static_cast<GraphicsDeviceProvider*>(self)->beginBundle(GraphicsDeviceClient::BundleOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult endBundleEntry(void* self, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endBundle", {}}, [&] { *result = static_cast<GraphicsDeviceProvider*>(self)->endBundle(); });
    }

    static HaylenResult runBundleEntry(void* self, HaylenHandle bundle, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "runBundle", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->runBundle(bundle); });
    }

    static HaylenResult beginComputePassEntry(void* self, HaylenString label, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginComputePass", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->beginComputePass(haylen::core::ContractValues::fromC(label)); });
    }

    static HaylenResult applyComputePipelineEntry(void* self, HaylenHandle pipeline, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyComputePipeline", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->applyComputePipeline(pipeline); });
    }

    static HaylenResult applyComputeBindingsEntry(void* self, const HaylenGpuGraphicsDeviceBindings* bindings, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "applyComputeBindings", {{bindings == nullptr ? nullptr : &bindings->header, HAYLEN_GPU_GRAPHICS_DEVICE_BINDINGS_TYPE, "haylen.gpu.GraphicsDevice.Bindings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(bindings->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "applyComputeBindings");
            static_cast<GraphicsDeviceProvider*>(self)->applyComputeBindings(GraphicsDeviceClient::Bindings::fromC(*bindings));
        });
        // clang-format on
    }

    static HaylenResult dispatchEntry(void* self, int32_t x, int32_t y, int32_t z, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "dispatch", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->dispatch(x, y, z); });
    }

    static HaylenResult dispatchIndirectEntry(void* self, HaylenHandle buffer, uint64_t offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "dispatchIndirect", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->dispatchIndirect(buffer, offset); });
    }

    static HaylenResult endComputePassEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endComputePass", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->endComputePass(); });
    }

    static HaylenResult pushDebugGroupEntry(void* self, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "pushDebugGroup", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->pushDebugGroup(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult popDebugGroupEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "popDebugGroup", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->popDebugGroup(); });
    }

    static HaylenResult commitEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "commit", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->commit(); });
    }

    static HaylenResult presentWithWindowEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "presentWithWindow", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->presentWithWindow(); });
    }

    static HaylenResult waitForDisplayEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "waitForDisplay", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->waitForDisplay(); });
    }

    static bool canTakeFrameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "canTakeFrame", {}}, [&]() noexcept { return static_cast<GraphicsDeviceProvider*>(self)->canTakeFrame(); });
    }

    static HaylenResult paceWindowEntry(void* self, int32_t framesPerSecond, HaylenObject pacer, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "paceWindow", {}}, [&] { *result = static_cast<GraphicsDeviceProvider*>(self)->paceWindow(framesPerSecond, GraphicsPacerClient(pacer)); });
    }

    static HaylenResult trimEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "trim", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->trim(); });
    }

    static HaylenResult resizeSurfaceEntry(void* self, int32_t surface, const HaylenGpuGraphicsDeviceSize* size, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "resizeSurface", {{size == nullptr ? nullptr : &size->header, HAYLEN_GPU_GRAPHICS_DEVICE_SIZE_TYPE, "haylen.gpu.GraphicsDevice.Size"}}}, [&] {
            haylen::core::ContractChain::requireKnown(size->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "resizeSurface");
            static_cast<GraphicsDeviceProvider*>(self)->resizeSurface(surface, GraphicsDeviceClient::Size::fromC(*size));
        });
        // clang-format on
    }

    static HaylenResult setVsyncEntry(void* self, bool value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "setVsync", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->setVsync(value); });
    }

    static HaylenResult detachSurfaceEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "detachSurface", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->detachSurface(); });
    }

    static HaylenResult attachSurfaceEntry(void* self, const HaylenGpuGraphicsDeviceSurface* surface, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "attachSurface", {{surface == nullptr ? nullptr : &surface->header, HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE, "haylen.gpu.GraphicsDevice.Surface"}}}, [&] {
            haylen::core::ContractChain::requireKnown(surface->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "attachSurface");
            static_cast<GraphicsDeviceProvider*>(self)->attachSurface(GraphicsDeviceClient::Surface::fromC(*surface));
        });
        // clang-format on
    }

    static HaylenResult addSurfaceEntry(void* self, const HaylenGpuGraphicsDeviceSurface* surface, int32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "addSurface", {{surface == nullptr ? nullptr : &surface->header, HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE, "haylen.gpu.GraphicsDevice.Surface"}}}, [&] {
            haylen::core::ContractChain::requireKnown(surface->header.next, static_cast<GraphicsDeviceProvider*>(self)->getKnownChains(), GraphicsDeviceClient::kName, "addSurface");
            *result = static_cast<GraphicsDeviceProvider*>(self)->addSurface(GraphicsDeviceClient::Surface::fromC(*surface));
        });
        // clang-format on
    }

    static HaylenResult removeSurfaceEntry(void* self, int32_t surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "removeSurface", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->removeSurface(surface); });
    }

    static HaylenResult readImageEntry(void* self, HaylenHandle image, int32_t width, int32_t height, uint32_t layout, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "readImage", {}}, [&] { *result = static_cast<GraphicsDeviceProvider*>(self)->readImage(image, width, height, static_cast<ReadbackLayout>(layout)).getObject(); });
    }

    static HaylenResult readBufferEntry(void* self, HaylenHandle buffer, uint64_t offset, uint64_t size, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "readBuffer", {}}, [&] { *result = static_cast<GraphicsDeviceProvider*>(self)->readBuffer(buffer, offset, size).getObject(); });
    }

    static HaylenResult getCaptureSupportEntry(void* self, HaylenGpuGraphicsDeviceCaptureSupport* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getCaptureSupport", {}}, [&] { *result = GraphicsDeviceClient::CaptureSupport::toC(static_cast<GraphicsDeviceProvider*>(self)->getCaptureSupport()); });
    }

    static HaylenResult getDynamicRangeEntry(void* self, HaylenGpuGraphicsDeviceDynamicRange* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getDynamicRange", {}}, [&] { *result = GraphicsDeviceClient::DynamicRange::toC(static_cast<GraphicsDeviceProvider*>(self)->getDynamicRange()); });
    }

    static HaylenResult getGamutEntry(void* self, HaylenGpuGraphicsDeviceGamut* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "getGamut", {}}, [&] { *result = GraphicsDeviceClient::Gamut::toC(static_cast<GraphicsDeviceProvider*>(self)->getGamut()); });
    }

    static HaylenResult beginCaptureEntry(void* self, HaylenString path, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "beginCapture", {}}, [&] { static_cast<GraphicsDeviceProvider*>(self)->beginCapture(haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult endCaptureEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "endCapture", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GraphicsDeviceProvider*>(self)->endCapture()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsDeviceClient::kName, "release", {}}, [&]() noexcept { static_cast<GraphicsDeviceProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuGraphicsDeviceTable& getTable() noexcept {
        static constexpr HaylenGpuGraphicsDeviceTable table{.getApi = &GraphicsDeviceProvider::getApiEntry, .getLanguage = &GraphicsDeviceProvider::getLanguageEntry, .getCapabilities = &GraphicsDeviceProvider::getCapabilitiesEntry, .getFormatSupport = &GraphicsDeviceProvider::getFormatSupportEntry, .getNativeHandles = &GraphicsDeviceProvider::getNativeHandlesEntry, .getNativeImage = &GraphicsDeviceProvider::getNativeImageEntry, .getNativeBuffer = &GraphicsDeviceProvider::getNativeBufferEntry, .beginNativeScope = &GraphicsDeviceProvider::beginNativeScopeEntry, .endNativeScope = &GraphicsDeviceProvider::endNativeScopeEntry, .getAdapterName = &GraphicsDeviceProvider::getAdapterNameEntry, .getFrameTime = &GraphicsDeviceProvider::getFrameTimeEntry, .setPassTiming = &GraphicsDeviceProvider::setPassTimingEntry, .readPassTimes = &GraphicsDeviceProvider::readPassTimesEntry, .getInputAge = &GraphicsDeviceProvider::getInputAgeEntry, .readPools = &GraphicsDeviceProvider::readPoolsEntry, .getSpareBytes = &GraphicsDeviceProvider::getSpareBytesEntry, .isLost = &GraphicsDeviceProvider::isLostEntry, .makeBuffer = &GraphicsDeviceProvider::makeBufferEntry, .makeImage = &GraphicsDeviceProvider::makeImageEntry, .makeSampler = &GraphicsDeviceProvider::makeSamplerEntry, .makeProgram = &GraphicsDeviceProvider::makeProgramEntry, .makePipeline = &GraphicsDeviceProvider::makePipelineEntry, .makeComputePipeline = &GraphicsDeviceProvider::makeComputePipelineEntry, .makeView = &GraphicsDeviceProvider::makeViewEntry, .importImage = &GraphicsDeviceProvider::importImageEntry, .importFrame = &GraphicsDeviceProvider::importFrameEntry, .prepareProgram = &GraphicsDeviceProvider::prepareProgramEntry, .getPipelineState = &GraphicsDeviceProvider::getPipelineStateEntry, .getPipelineCounts = &GraphicsDeviceProvider::getPipelineCountsEntry, .keepPipelines = &GraphicsDeviceProvider::keepPipelinesEntry, .getTileLayout = &GraphicsDeviceProvider::getTileLayoutEntry, .makeTilePool = &GraphicsDeviceProvider::makeTilePoolEntry, .makeQuerySet = &GraphicsDeviceProvider::makeQuerySetEntry, .getOcclusion = &GraphicsDeviceProvider::getOcclusionEntry, .continueHandles = &GraphicsDeviceProvider::continueHandlesEntry, .getLastSlot = &GraphicsDeviceProvider::getLastSlotEntry, .destroyBuffer = &GraphicsDeviceProvider::destroyBufferEntry, .destroyImage = &GraphicsDeviceProvider::destroyImageEntry, .destroySampler = &GraphicsDeviceProvider::destroySamplerEntry, .destroyProgram = &GraphicsDeviceProvider::destroyProgramEntry, .destroyPipeline = &GraphicsDeviceProvider::destroyPipelineEntry, .destroyBundle = &GraphicsDeviceProvider::destroyBundleEntry, .destroyQuerySet = &GraphicsDeviceProvider::destroyQuerySetEntry, .destroyTilePool = &GraphicsDeviceProvider::destroyTilePoolEntry, .writeBuffer = &GraphicsDeviceProvider::writeBufferEntry, .copyBuffer = &GraphicsDeviceProvider::copyBufferEntry, .copyBlocks = &GraphicsDeviceProvider::copyBlocksEntry, .bindTiles = &GraphicsDeviceProvider::bindTilesEntry, .writeImages = &GraphicsDeviceProvider::writeImagesEntry, .generateMipmaps = &GraphicsDeviceProvider::generateMipmapsEntry, .beginPass = &GraphicsDeviceProvider::beginPassEntry, .getPassTurns = &GraphicsDeviceProvider::getPassTurnsEntry, .applyViewport = &GraphicsDeviceProvider::applyViewportEntry, .applyScissor = &GraphicsDeviceProvider::applyScissorEntry, .applyPipeline = &GraphicsDeviceProvider::applyPipelineEntry, .applyBindings = &GraphicsDeviceProvider::applyBindingsEntry, .applyUniforms = &GraphicsDeviceProvider::applyUniformsEntry, .applyStencilReference = &GraphicsDeviceProvider::applyStencilReferenceEntry, .applyBlendColor = &GraphicsDeviceProvider::applyBlendColorEntry, .draw = &GraphicsDeviceProvider::drawEntry, .drawIndirect = &GraphicsDeviceProvider::drawIndirectEntry, .endPass = &GraphicsDeviceProvider::endPassEntry, .beginOcclusionQuery = &GraphicsDeviceProvider::beginOcclusionQueryEntry, .endOcclusionQuery = &GraphicsDeviceProvider::endOcclusionQueryEntry, .beginBundle = &GraphicsDeviceProvider::beginBundleEntry, .endBundle = &GraphicsDeviceProvider::endBundleEntry, .runBundle = &GraphicsDeviceProvider::runBundleEntry, .beginComputePass = &GraphicsDeviceProvider::beginComputePassEntry, .applyComputePipeline = &GraphicsDeviceProvider::applyComputePipelineEntry, .applyComputeBindings = &GraphicsDeviceProvider::applyComputeBindingsEntry, .dispatch = &GraphicsDeviceProvider::dispatchEntry, .dispatchIndirect = &GraphicsDeviceProvider::dispatchIndirectEntry, .endComputePass = &GraphicsDeviceProvider::endComputePassEntry, .pushDebugGroup = &GraphicsDeviceProvider::pushDebugGroupEntry, .popDebugGroup = &GraphicsDeviceProvider::popDebugGroupEntry, .commit = &GraphicsDeviceProvider::commitEntry, .presentWithWindow = &GraphicsDeviceProvider::presentWithWindowEntry, .waitForDisplay = &GraphicsDeviceProvider::waitForDisplayEntry, .canTakeFrame = &GraphicsDeviceProvider::canTakeFrameEntry, .paceWindow = &GraphicsDeviceProvider::paceWindowEntry, .trim = &GraphicsDeviceProvider::trimEntry, .resizeSurface = &GraphicsDeviceProvider::resizeSurfaceEntry, .setVsync = &GraphicsDeviceProvider::setVsyncEntry, .detachSurface = &GraphicsDeviceProvider::detachSurfaceEntry, .attachSurface = &GraphicsDeviceProvider::attachSurfaceEntry, .addSurface = &GraphicsDeviceProvider::addSurfaceEntry, .removeSurface = &GraphicsDeviceProvider::removeSurfaceEntry, .readImage = &GraphicsDeviceProvider::readImageEntry, .readBuffer = &GraphicsDeviceProvider::readBufferEntry, .getCaptureSupport = &GraphicsDeviceProvider::getCaptureSupportEntry, .getDynamicRange = &GraphicsDeviceProvider::getDynamicRangeEntry, .getGamut = &GraphicsDeviceProvider::getGamutEntry, .beginCapture = &GraphicsDeviceProvider::beginCaptureEntry, .endCapture = &GraphicsDeviceProvider::endCaptureEntry, .release = &GraphicsDeviceProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
