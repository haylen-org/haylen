// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `ba3231a3c70874a8c2b84cea8d3f81a86a7e2cc82cec62a03b172e2cede63549`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/GraphicsDeviceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GraphicsDevice`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGraphicsDevice final : public haylen::gpu::GraphicsDeviceProvider {
  public:
    struct Answers {
        std::function<haylen::gpu::Api()> getApi;
        std::function<haylen::gpu::Language()> getLanguage;
        std::function<haylen::gpu::DeviceCapabilities()> getCapabilities;
        std::function<haylen::gpu::GraphicsDeviceClient::FormatSupport(haylen::gpu::PixelFormat format)> getFormatSupport;
        std::function<haylen::gpu::NativeHandles()> getNativeHandles;
        std::function<haylen::gpu::NativeInteropClient::Image(HaylenHandle image)> getNativeImage;
        std::function<haylen::gpu::NativeInteropClient::Buffer(HaylenHandle buffer)> getNativeBuffer;
        std::function<haylen::gpu::NativeInteropClient::Scope(std::span<const HaylenGpuNativeInteropUse> uses)> beginNativeScope;
        std::function<void(std::span<const HaylenGpuNativeInteropUse> left)> endNativeScope;
        std::function<std::string_view()> getAdapterName;
        std::function<haylen::gpu::GraphicsDeviceClient::FrameTime()> getFrameTime;
        std::function<void(bool enabled)> setPassTiming;
        std::function<void(HaylenSink times)> readPassTimes;
        std::function<double()> getInputAge;
        std::function<void(HaylenSink pools)> readPools;
        std::function<std::uint64_t()> getSpareBytes;
        std::function<bool()> isLost;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::BufferOptions& options)> makeBuffer;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ImageOptions& options)> makeImage;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::SamplerOptions& options)> makeSampler;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ProgramOptions& options)> makeProgram;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::PipelineOptions& options)> makePipeline;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ComputePipelineOptions& options)> makeComputePipeline;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ViewOptions& options)> makeView;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ExternalImage& image)> importImage;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::ExternalFrame& frame)> importFrame;
        std::function<haylen::gpu::GraphicsPreparationClient(const haylen::gpu::GraphicsDeviceClient::ProgramOptions& program, haylen::gpu::GraphicsQueueClient queue)> prepareProgram;
        std::function<haylen::gpu::PipelineState(HaylenHandle pipeline)> getPipelineState;
        std::function<haylen::gpu::GraphicsDeviceClient::PipelineCounts()> getPipelineCounts;
        std::function<void(haylen::gpu::GraphicsQueueClient queue)> keepPipelines;
        std::function<haylen::gpu::GraphicsDeviceClient::TileLayout(const haylen::gpu::GraphicsDeviceClient::ImageOptions& options)> getTileLayout;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::TilePoolOptions& options)> makeTilePool;
        std::function<HaylenHandle(const haylen::gpu::GraphicsDeviceClient::QuerySetOptions& options)> makeQuerySet;
        std::function<haylen::gpu::GraphicsDeviceClient::Occlusion(HaylenHandle queries, std::int32_t index)> getOcclusion;
        std::function<void(std::uint32_t losses, std::uint64_t slots)> continueHandles;
        std::function<std::uint64_t()> getLastSlot;
        std::function<void(HaylenHandle buffer)> destroyBuffer;
        std::function<void(HaylenHandle image)> destroyImage;
        std::function<void(HaylenHandle sampler)> destroySampler;
        std::function<void(HaylenHandle program)> destroyProgram;
        std::function<void(HaylenHandle pipeline)> destroyPipeline;
        std::function<void(HaylenHandle bundle)> destroyBundle;
        std::function<void(HaylenHandle queries)> destroyQuerySet;
        std::function<void(HaylenHandle pool)> destroyTilePool;
        std::function<void(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data)> writeBuffer;
        std::function<void(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size)> copyBuffer;
        std::function<void(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer)> copyBlocks;
        std::function<void(std::span<const HaylenGpuGraphicsDeviceTileBinding> bindings)> bindTiles;
        std::function<void(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes)> writeImages;
        std::function<void(HaylenHandle image)> generateMipmaps;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::PassOptions& options)> beginPass;
        std::function<std::int32_t()> getPassTurns;
        std::function<void(haylen::math::Rect2D pixels)> applyViewport;
        std::function<void(haylen::math::Rect2D pixels)> applyScissor;
        std::function<void(HaylenHandle pipeline)> applyPipeline;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::Bindings& bindings)> applyBindings;
        std::function<void(std::int32_t slot, std::span<const std::byte> data)> applyUniforms;
        std::function<void(std::uint32_t value)> applyStencilReference;
        std::function<void(haylen::math::Color value)> applyBlendColor;
        std::function<void(std::int32_t first, std::int32_t count, std::int32_t instances)> draw;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::IndirectDraws& draws)> drawIndirect;
        std::function<void()> endPass;
        std::function<void(std::int32_t index)> beginOcclusionQuery;
        std::function<void()> endOcclusionQuery;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::BundleOptions& options)> beginBundle;
        std::function<HaylenHandle()> endBundle;
        std::function<void(HaylenHandle bundle)> runBundle;
        std::function<void(std::string_view label)> beginComputePass;
        std::function<void(HaylenHandle pipeline)> applyComputePipeline;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::Bindings& bindings)> applyComputeBindings;
        std::function<void(std::int32_t x, std::int32_t y, std::int32_t z)> dispatch;
        std::function<void(HaylenHandle buffer, std::uint64_t offset)> dispatchIndirect;
        std::function<void()> endComputePass;
        std::function<void(std::string_view name)> pushDebugGroup;
        std::function<void()> popDebugGroup;
        std::function<void()> commit;
        std::function<void()> presentWithWindow;
        std::function<void()> waitForDisplay;
        std::function<bool()> canTakeFrame;
        std::function<bool(std::int32_t framesPerSecond, haylen::gpu::GraphicsPacerClient pacer)> paceWindow;
        std::function<void()> trim;
        std::function<void(std::int32_t surface, const haylen::gpu::GraphicsDeviceClient::Size& size)> resizeSurface;
        std::function<void(bool value)> setVsync;
        std::function<void()> detachSurface;
        std::function<void(const haylen::gpu::GraphicsDeviceClient::Surface& surface)> attachSurface;
        std::function<std::int32_t(const haylen::gpu::GraphicsDeviceClient::Surface& surface)> addSurface;
        std::function<void(std::int32_t surface)> removeSurface;
        std::function<haylen::gpu::GraphicsReadbackClient(HaylenHandle image, std::int32_t width, std::int32_t height, haylen::gpu::ReadbackLayout layout)> readImage;
        std::function<haylen::gpu::GraphicsReadbackClient(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size)> readBuffer;
        std::function<haylen::gpu::GraphicsDeviceClient::CaptureSupport()> getCaptureSupport;
        std::function<haylen::gpu::GraphicsDeviceClient::DynamicRange()> getDynamicRange;
        std::function<haylen::gpu::GraphicsDeviceClient::Gamut()> getGamut;
        std::function<void(std::string_view path)> beginCapture;
        std::function<std::string_view()> endCapture;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::gpu::Api getApi() noexcept override {
        calls.emplace_back("getApi");
        if (answers.getApi) {
            return answers.getApi();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::Language getLanguage() noexcept override {
        calls.emplace_back("getLanguage");
        if (answers.getLanguage) {
            return answers.getLanguage();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::DeviceCapabilities getCapabilities() noexcept override {
        calls.emplace_back("getCapabilities");
        if (answers.getCapabilities) {
            return answers.getCapabilities();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::FormatSupport getFormatSupport(haylen::gpu::PixelFormat format) noexcept override {
        calls.emplace_back("getFormatSupport");
        if (answers.getFormatSupport) {
            return answers.getFormatSupport(format);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeHandles getNativeHandles() noexcept override {
        calls.emplace_back("getNativeHandles");
        if (answers.getNativeHandles) {
            return answers.getNativeHandles();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Image getNativeImage(HaylenHandle image) override {
        calls.emplace_back("getNativeImage");
        if (answers.getNativeImage) {
            return answers.getNativeImage(image);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Buffer getNativeBuffer(HaylenHandle buffer) override {
        calls.emplace_back("getNativeBuffer");
        if (answers.getNativeBuffer) {
            return answers.getNativeBuffer(buffer);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::NativeInteropClient::Scope beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) override {
        calls.emplace_back("beginNativeScope");
        if (answers.beginNativeScope) {
            return answers.beginNativeScope(uses);
        }
        return {};
    }

    void endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) override {
        calls.emplace_back("endNativeScope");
        if (answers.endNativeScope) {
            answers.endNativeScope(left);
        }
    }

    [[nodiscard]] std::string_view getAdapterName() override {
        calls.emplace_back("getAdapterName");
        if (answers.getAdapterName) {
            return answers.getAdapterName();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::FrameTime getFrameTime() noexcept override {
        calls.emplace_back("getFrameTime");
        if (answers.getFrameTime) {
            return answers.getFrameTime();
        }
        return {};
    }

    void setPassTiming(bool enabled) override {
        calls.emplace_back("setPassTiming");
        if (answers.setPassTiming) {
            answers.setPassTiming(enabled);
        }
    }

    void readPassTimes(HaylenSink times) noexcept override {
        calls.emplace_back("readPassTimes");
        if (answers.readPassTimes) {
            answers.readPassTimes(times);
        }
    }

    [[nodiscard]] double getInputAge() noexcept override {
        calls.emplace_back("getInputAge");
        if (answers.getInputAge) {
            return answers.getInputAge();
        }
        return {};
    }

    void readPools(HaylenSink pools) override {
        calls.emplace_back("readPools");
        if (answers.readPools) {
            answers.readPools(pools);
        }
    }

    [[nodiscard]] std::uint64_t getSpareBytes() noexcept override {
        calls.emplace_back("getSpareBytes");
        if (answers.getSpareBytes) {
            return answers.getSpareBytes();
        }
        return {};
    }

    [[nodiscard]] bool isLost() noexcept override {
        calls.emplace_back("isLost");
        if (answers.isLost) {
            return answers.isLost();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeBuffer(const haylen::gpu::GraphicsDeviceClient::BufferOptions& options) override {
        calls.emplace_back("makeBuffer");
        if (answers.makeBuffer) {
            return answers.makeBuffer(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeImage(const haylen::gpu::GraphicsDeviceClient::ImageOptions& options) override {
        calls.emplace_back("makeImage");
        if (answers.makeImage) {
            return answers.makeImage(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeSampler(const haylen::gpu::GraphicsDeviceClient::SamplerOptions& options) override {
        calls.emplace_back("makeSampler");
        if (answers.makeSampler) {
            return answers.makeSampler(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeProgram(const haylen::gpu::GraphicsDeviceClient::ProgramOptions& options) override {
        calls.emplace_back("makeProgram");
        if (answers.makeProgram) {
            return answers.makeProgram(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makePipeline(const haylen::gpu::GraphicsDeviceClient::PipelineOptions& options) override {
        calls.emplace_back("makePipeline");
        if (answers.makePipeline) {
            return answers.makePipeline(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeComputePipeline(const haylen::gpu::GraphicsDeviceClient::ComputePipelineOptions& options) override {
        calls.emplace_back("makeComputePipeline");
        if (answers.makeComputePipeline) {
            return answers.makeComputePipeline(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeView(const haylen::gpu::GraphicsDeviceClient::ViewOptions& options) override {
        calls.emplace_back("makeView");
        if (answers.makeView) {
            return answers.makeView(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle importImage(const haylen::gpu::GraphicsDeviceClient::ExternalImage& image) override {
        calls.emplace_back("importImage");
        if (answers.importImage) {
            return answers.importImage(image);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle importFrame(const haylen::gpu::GraphicsDeviceClient::ExternalFrame& frame) override {
        calls.emplace_back("importFrame");
        if (answers.importFrame) {
            return answers.importFrame(frame);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsPreparationClient prepareProgram(const haylen::gpu::GraphicsDeviceClient::ProgramOptions& program, haylen::gpu::GraphicsQueueClient queue) override {
        calls.emplace_back("prepareProgram");
        if (answers.prepareProgram) {
            return answers.prepareProgram(program, queue);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::PipelineState getPipelineState(HaylenHandle pipeline) override {
        calls.emplace_back("getPipelineState");
        if (answers.getPipelineState) {
            return answers.getPipelineState(pipeline);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::PipelineCounts getPipelineCounts() noexcept override {
        calls.emplace_back("getPipelineCounts");
        if (answers.getPipelineCounts) {
            return answers.getPipelineCounts();
        }
        return {};
    }

    void keepPipelines(haylen::gpu::GraphicsQueueClient queue) override {
        calls.emplace_back("keepPipelines");
        if (answers.keepPipelines) {
            answers.keepPipelines(queue);
        }
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::TileLayout getTileLayout(const haylen::gpu::GraphicsDeviceClient::ImageOptions& options) override {
        calls.emplace_back("getTileLayout");
        if (answers.getTileLayout) {
            return answers.getTileLayout(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeTilePool(const haylen::gpu::GraphicsDeviceClient::TilePoolOptions& options) override {
        calls.emplace_back("makeTilePool");
        if (answers.makeTilePool) {
            return answers.makeTilePool(options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle makeQuerySet(const haylen::gpu::GraphicsDeviceClient::QuerySetOptions& options) override {
        calls.emplace_back("makeQuerySet");
        if (answers.makeQuerySet) {
            return answers.makeQuerySet(options);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::Occlusion getOcclusion(HaylenHandle queries, std::int32_t index) override {
        calls.emplace_back("getOcclusion");
        if (answers.getOcclusion) {
            return answers.getOcclusion(queries, index);
        }
        return {};
    }

    void continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept override {
        calls.emplace_back("continueHandles");
        if (answers.continueHandles) {
            answers.continueHandles(losses, slots);
        }
    }

    [[nodiscard]] std::uint64_t getLastSlot() noexcept override {
        calls.emplace_back("getLastSlot");
        if (answers.getLastSlot) {
            return answers.getLastSlot();
        }
        return {};
    }

    void destroyBuffer(HaylenHandle buffer) noexcept override {
        calls.emplace_back("destroyBuffer");
        if (answers.destroyBuffer) {
            answers.destroyBuffer(buffer);
        }
    }

    void destroyImage(HaylenHandle image) noexcept override {
        calls.emplace_back("destroyImage");
        if (answers.destroyImage) {
            answers.destroyImage(image);
        }
    }

    void destroySampler(HaylenHandle sampler) noexcept override {
        calls.emplace_back("destroySampler");
        if (answers.destroySampler) {
            answers.destroySampler(sampler);
        }
    }

    void destroyProgram(HaylenHandle program) noexcept override {
        calls.emplace_back("destroyProgram");
        if (answers.destroyProgram) {
            answers.destroyProgram(program);
        }
    }

    void destroyPipeline(HaylenHandle pipeline) noexcept override {
        calls.emplace_back("destroyPipeline");
        if (answers.destroyPipeline) {
            answers.destroyPipeline(pipeline);
        }
    }

    void destroyBundle(HaylenHandle bundle) noexcept override {
        calls.emplace_back("destroyBundle");
        if (answers.destroyBundle) {
            answers.destroyBundle(bundle);
        }
    }

    void destroyQuerySet(HaylenHandle queries) noexcept override {
        calls.emplace_back("destroyQuerySet");
        if (answers.destroyQuerySet) {
            answers.destroyQuerySet(queries);
        }
    }

    void destroyTilePool(HaylenHandle pool) noexcept override {
        calls.emplace_back("destroyTilePool");
        if (answers.destroyTilePool) {
            answers.destroyTilePool(pool);
        }
    }

    void writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) override {
        calls.emplace_back("writeBuffer");
        if (answers.writeBuffer) {
            answers.writeBuffer(buffer, offset, data);
        }
    }

    void copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) override {
        calls.emplace_back("copyBuffer");
        if (answers.copyBuffer) {
            answers.copyBuffer(source, sourceOffset, destination, destinationOffset, size);
        }
    }

    void copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) override {
        calls.emplace_back("copyBlocks");
        if (answers.copyBlocks) {
            answers.copyBlocks(source, offset, destination, mipLevel, layer);
        }
    }

    void bindTiles(std::span<const HaylenGpuGraphicsDeviceTileBinding> bindings) override {
        calls.emplace_back("bindTiles");
        if (answers.bindTiles) {
            answers.bindTiles(bindings);
        }
    }

    void writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) override {
        calls.emplace_back("writeImages");
        if (answers.writeImages) {
            answers.writeImages(writes);
        }
    }

    void generateMipmaps(HaylenHandle image) override {
        calls.emplace_back("generateMipmaps");
        if (answers.generateMipmaps) {
            answers.generateMipmaps(image);
        }
    }

    void beginPass(const haylen::gpu::GraphicsDeviceClient::PassOptions& options) override {
        calls.emplace_back("beginPass");
        if (answers.beginPass) {
            answers.beginPass(options);
        }
    }

    [[nodiscard]] std::int32_t getPassTurns() noexcept override {
        calls.emplace_back("getPassTurns");
        if (answers.getPassTurns) {
            return answers.getPassTurns();
        }
        return {};
    }

    void applyViewport(haylen::math::Rect2D pixels) override {
        calls.emplace_back("applyViewport");
        if (answers.applyViewport) {
            answers.applyViewport(pixels);
        }
    }

    void applyScissor(haylen::math::Rect2D pixels) override {
        calls.emplace_back("applyScissor");
        if (answers.applyScissor) {
            answers.applyScissor(pixels);
        }
    }

    void applyPipeline(HaylenHandle pipeline) override {
        calls.emplace_back("applyPipeline");
        if (answers.applyPipeline) {
            answers.applyPipeline(pipeline);
        }
    }

    void applyBindings(const haylen::gpu::GraphicsDeviceClient::Bindings& bindings) override {
        calls.emplace_back("applyBindings");
        if (answers.applyBindings) {
            answers.applyBindings(bindings);
        }
    }

    void applyUniforms(std::int32_t slot, std::span<const std::byte> data) override {
        calls.emplace_back("applyUniforms");
        if (answers.applyUniforms) {
            answers.applyUniforms(slot, data);
        }
    }

    void applyStencilReference(std::uint32_t value) override {
        calls.emplace_back("applyStencilReference");
        if (answers.applyStencilReference) {
            answers.applyStencilReference(value);
        }
    }

    void applyBlendColor(haylen::math::Color value) override {
        calls.emplace_back("applyBlendColor");
        if (answers.applyBlendColor) {
            answers.applyBlendColor(value);
        }
    }

    void draw(std::int32_t first, std::int32_t count, std::int32_t instances) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(first, count, instances);
        }
    }

    void drawIndirect(const haylen::gpu::GraphicsDeviceClient::IndirectDraws& draws) override {
        calls.emplace_back("drawIndirect");
        if (answers.drawIndirect) {
            answers.drawIndirect(draws);
        }
    }

    void endPass() override {
        calls.emplace_back("endPass");
        if (answers.endPass) {
            answers.endPass();
        }
    }

    void beginOcclusionQuery(std::int32_t index) override {
        calls.emplace_back("beginOcclusionQuery");
        if (answers.beginOcclusionQuery) {
            answers.beginOcclusionQuery(index);
        }
    }

    void endOcclusionQuery() override {
        calls.emplace_back("endOcclusionQuery");
        if (answers.endOcclusionQuery) {
            answers.endOcclusionQuery();
        }
    }

    void beginBundle(const haylen::gpu::GraphicsDeviceClient::BundleOptions& options) override {
        calls.emplace_back("beginBundle");
        if (answers.beginBundle) {
            answers.beginBundle(options);
        }
    }

    [[nodiscard]] HaylenHandle endBundle() override {
        calls.emplace_back("endBundle");
        if (answers.endBundle) {
            return answers.endBundle();
        }
        return {};
    }

    void runBundle(HaylenHandle bundle) override {
        calls.emplace_back("runBundle");
        if (answers.runBundle) {
            answers.runBundle(bundle);
        }
    }

    void beginComputePass(std::string_view label) override {
        calls.emplace_back("beginComputePass");
        if (answers.beginComputePass) {
            answers.beginComputePass(label);
        }
    }

    void applyComputePipeline(HaylenHandle pipeline) override {
        calls.emplace_back("applyComputePipeline");
        if (answers.applyComputePipeline) {
            answers.applyComputePipeline(pipeline);
        }
    }

    void applyComputeBindings(const haylen::gpu::GraphicsDeviceClient::Bindings& bindings) override {
        calls.emplace_back("applyComputeBindings");
        if (answers.applyComputeBindings) {
            answers.applyComputeBindings(bindings);
        }
    }

    void dispatch(std::int32_t x, std::int32_t y, std::int32_t z) override {
        calls.emplace_back("dispatch");
        if (answers.dispatch) {
            answers.dispatch(x, y, z);
        }
    }

    void dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) override {
        calls.emplace_back("dispatchIndirect");
        if (answers.dispatchIndirect) {
            answers.dispatchIndirect(buffer, offset);
        }
    }

    void endComputePass() override {
        calls.emplace_back("endComputePass");
        if (answers.endComputePass) {
            answers.endComputePass();
        }
    }

    void pushDebugGroup(std::string_view name) override {
        calls.emplace_back("pushDebugGroup");
        if (answers.pushDebugGroup) {
            answers.pushDebugGroup(name);
        }
    }

    void popDebugGroup() override {
        calls.emplace_back("popDebugGroup");
        if (answers.popDebugGroup) {
            answers.popDebugGroup();
        }
    }

    void commit() override {
        calls.emplace_back("commit");
        if (answers.commit) {
            answers.commit();
        }
    }

    void presentWithWindow() override {
        calls.emplace_back("presentWithWindow");
        if (answers.presentWithWindow) {
            answers.presentWithWindow();
        }
    }

    void waitForDisplay() override {
        calls.emplace_back("waitForDisplay");
        if (answers.waitForDisplay) {
            answers.waitForDisplay();
        }
    }

    [[nodiscard]] bool canTakeFrame() noexcept override {
        calls.emplace_back("canTakeFrame");
        if (answers.canTakeFrame) {
            return answers.canTakeFrame();
        }
        return {};
    }

    [[nodiscard]] bool paceWindow(std::int32_t framesPerSecond, haylen::gpu::GraphicsPacerClient pacer) override {
        calls.emplace_back("paceWindow");
        if (answers.paceWindow) {
            return answers.paceWindow(framesPerSecond, pacer);
        }
        return {};
    }

    void trim() override {
        calls.emplace_back("trim");
        if (answers.trim) {
            answers.trim();
        }
    }

    void resizeSurface(std::int32_t surface, const haylen::gpu::GraphicsDeviceClient::Size& size) override {
        calls.emplace_back("resizeSurface");
        if (answers.resizeSurface) {
            answers.resizeSurface(surface, size);
        }
    }

    void setVsync(bool value) override {
        calls.emplace_back("setVsync");
        if (answers.setVsync) {
            answers.setVsync(value);
        }
    }

    void detachSurface() override {
        calls.emplace_back("detachSurface");
        if (answers.detachSurface) {
            answers.detachSurface();
        }
    }

    void attachSurface(const haylen::gpu::GraphicsDeviceClient::Surface& surface) override {
        calls.emplace_back("attachSurface");
        if (answers.attachSurface) {
            answers.attachSurface(surface);
        }
    }

    [[nodiscard]] std::int32_t addSurface(const haylen::gpu::GraphicsDeviceClient::Surface& surface) override {
        calls.emplace_back("addSurface");
        if (answers.addSurface) {
            return answers.addSurface(surface);
        }
        return {};
    }

    void removeSurface(std::int32_t surface) override {
        calls.emplace_back("removeSurface");
        if (answers.removeSurface) {
            answers.removeSurface(surface);
        }
    }

    [[nodiscard]] haylen::gpu::GraphicsReadbackClient readImage(HaylenHandle image, std::int32_t width, std::int32_t height, haylen::gpu::ReadbackLayout layout) override {
        calls.emplace_back("readImage");
        if (answers.readImage) {
            return answers.readImage(image, width, height, layout);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsReadbackClient readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) override {
        calls.emplace_back("readBuffer");
        if (answers.readBuffer) {
            return answers.readBuffer(buffer, offset, size);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::CaptureSupport getCaptureSupport() override {
        calls.emplace_back("getCaptureSupport");
        if (answers.getCaptureSupport) {
            return answers.getCaptureSupport();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::DynamicRange getDynamicRange() override {
        calls.emplace_back("getDynamicRange");
        if (answers.getDynamicRange) {
            return answers.getDynamicRange();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient::Gamut getGamut() override {
        calls.emplace_back("getGamut");
        if (answers.getGamut) {
            return answers.getGamut();
        }
        return {};
    }

    void beginCapture(std::string_view path) override {
        calls.emplace_back("beginCapture");
        if (answers.beginCapture) {
            answers.beginCapture(path);
        }
    }

    [[nodiscard]] std::string_view endCapture() override {
        calls.emplace_back("endCapture");
        if (answers.endCapture) {
            return answers.endCapture();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
