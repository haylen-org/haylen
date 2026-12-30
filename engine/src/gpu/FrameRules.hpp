#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/ObjectRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RegionSweep.hpp"
#include "gpu/SamplerRules.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::gpu {

// The order of the calls of a frame against the contract of `Device`, which every device follows the same way by calling it first in each of its entries: passes, compute passes and bundles open and close in turn, a bundle takes only pipelines, bindings without stream buffers and draws and runs in a pass of its attachments, the swapchain passes into one surface follow one another and keep what a multisampled window drew only right after it, draws happen inside a pass with a pipeline of the attachments of the pass, the bindings its draws read and every uniform block of its program fed once, a draw reads only the indices and the instances that its buffers hold, no draw samples what its pass draws into, a dispatch happens inside a compute pass with a compute pipeline and the bindings it reads, where no texture samples what a storage image slot writes and no buffer that a program writes is bound twice, debug groups balance inside a pass and between passes, writes, copies, mipmaps and readbacks happen between passes, the images of a frame are written once before its passes, no pass draws twice into one mip level and layer, a readback reads nothing that the frame that records wrote, and captures begin and end in turn. A broken call throws `ContractError`, which names the hazard of a call that would race with the GPU with the labels of its pass and of the buffer or image, and nothing the rules keep allocates once a frame repeats the one before it.
class FrameRules final {
  public:
    // An occlusion query of a pass: the set of the pass and the place of the query in it.
    struct OcclusionQuery {
        Device::QuerySet queries{};
        int index = 0;
    };

    // Throws `ContractError` of the rule `PassOrder` for a pass that is open, of the rule `Surface` for a swapchain pass into a surface that does not exist, whose samples are none, into a surface that a pass into another surface left in the frame, or that keeps what a multisampled window drew without following its swapchain pass directly, or what a pass drew that had a depth and a stencil where this one has none or the other way round, and for an offscreen pass that names a surface, and of the rule `PassAttachments` for a swapchain pass of several views, for an offscreen pass that is `colorOnly`, for attachments that `PassRules` refuses and for two attachments or resolves at one mip level and layer of an image, and of the rule `Query` for a set of queries in a swapchain pass or in a pass of several views. Returns the size and the sample count of an offscreen pass, or nothing for a swapchain pass. The function `findImage` takes an image and returns its description, or null for an image that does not exist.
    template <typename FindImage> PassRules::Extent beginPass(const Device::PassDesc& desc, const Device::Capabilities& capabilities, std::optional<int> surfaceSamples, const FindImage& findImage) {
        requireNoPass();

        passLabel.assign(desc.label);
        OpenPass opened{.debugGroups = debugGroups.size()};
        PassRules::Extent extent;
        if (desc.colors.empty() && !desc.depthStencil) {
            beginSwapchainPass(desc, surfaceSamples);
            opened.targets.swapchain = true;
            opened.targets.colorOnly = desc.colorOnly;
        } else {
            if (desc.surface != 0) {
                throw ContractError(ContractError::Rule::Surface);
            }

            if (desc.colorOnly) {
                throw ContractError(ContractError::Rule::PassAttachments);
            }

            extent = PassRules::check(desc, capabilities, [&findImage](Device::Image image) -> const ImageRules::Description& { return ObjectRules::require(findImage(image)); });
            describeOffscreenPass(desc, extent, opened, [&findImage](Device::Image image) -> const ImageRules::Description& { return ObjectRules::require(findImage(image)); });
            checkDrawnOnce(opened, [&findImage](Device::Image image) -> const ImageRules::Description& { return ObjectRules::require(findImage(image)); });
        }

        if (desc.queries.isValid() && (opened.targets.swapchain || desc.views != 1)) {
            throw ContractError(ContractError::Rule::Query);
        }

        if (desc.shadingRates.isValid() && opened.targets.swapchain) {
            throw ContractError(ContractError::Rule::PassAttachments);
        }

        opened.queries = desc.queries;
        open(opened, desc.colors.empty() && !desc.depthStencil, desc.surface);
        return extent;
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass or while a bundle records, of the rule `DebugGroup` when a debug group pushed in the pass is still open, and of the rule `Query` for an occlusion query that is still open.
    void endPass();

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `Bundle` while a bundle records, of the rule `MissingObject` for a set that does not exist, and of the rule `Query` in a pass without a set, inside a query, and for a query outside the set or one that the frame ran already. The function `findQueries` returns the queries of a set, or null where none exist. Returns the query.
    template <typename FindQueries> OcclusionQuery beginOcclusionQuery(int index, const FindQueries& findQueries) {
        applyPassState();
        if (!pass->queries.isValid() || pass->query) {
            throw ContractError(ContractError::Rule::Query);
        }

        QueryResults& queries = ObjectRules::require(findQueries(pass->queries));
        queries.take(index, frame);
        pass->query = index;
        return {.queries = pass->queries, .index = index};
    }

    // Throws `ContractError` of the rules of `beginOcclusionQuery`, and of the rule `Query` without an open query. Returns the query that ends.
    OcclusionQuery endOcclusionQuery();

    // Throws `ContractError` of the rule `PassOrder` for a pass, a compute pass or a bundle that is open, and of the rule `Bundle` for attachments that `PipelineRules::checkBundle` refuses. The bundle then takes the pipelines, the bindings and the draws of a pass into its attachments, which count as no pass of the frame, until `endBundle` closes it and returns its targets.
    void beginBundle(const Device::BundleDesc& desc, const Device::Capabilities& capabilities);
    [[nodiscard]] PipelineRules::Targets endBundle();

    [[nodiscard]] bool isRecordingBundle() const noexcept {
        return pass && pass->bundle;
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `Bundle` while a bundle records, and of the rule `PassAttachments` for a bundle of other targets than the pass. Then runs the calls that `replay` makes with the rules of the pass and leaves the pass without a pipeline and its bindings.
    template <typename Replay> void runBundle(const PipelineRules::Targets& targets, const Replay& replay) {
        requirePass();
        if (pass->bundle) {
            throw ContractError(ContractError::Rule::Bundle);
        }

        if (targets != pass->targets) {
            throw ContractError(ContractError::Rule::PassAttachments);
        }

        replay();
        pipeline.reset();
        bindingsApplied = false;
        appliedBlocks = 0;
        bufferBlocks = 0;
    }

    // Closes the pass or the compute pass that a device failed to record after its rules opened it, so the frame goes on between passes.
    void abandonPass() noexcept {
        pass.reset();
        pipeline.reset();
        computePass.reset();
        computePipeline.reset();
        nativeScope.reset();
        nativeUses.clear();
    }

    // Throws `ContractError` of the rule `PassOrder` for a pass or a compute pass that is open, and of the rule `Dispatch` on a device without `Capabilities::compute`.
    void beginComputePass(std::string_view label, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `PassOrder` without a compute pass, and of the rule `DebugGroup` when a debug group pushed in the compute pass is still open.
    void endComputePass();

    // Throws `ContractError` of the rule `PassOrder` without a compute pass.
    void applyComputePipeline(Device::Pipeline handle, const PipelineRules::Description& pipeline);

    // Throws `ContractError` of the rule `PassOrder` without a compute pass, of the rule `PipelineState` without a compute pipeline, of the rule `MissingObject` for a buffer, an image or a sampler that does not exist, and of the rule `Bindings` for a block without a uniform buffer, a buffer, a storage image, a texture or a sampler that its slot does not take and an image that `importFrame` made, and for the hazards of a texture that samples the mip level of a storage image slot, two storage image slots at one mip level of an image, and a buffer that a program writes at a slot and that another slot binds too. The functions `bindBuffer`, `findImage` and `findSampler` are those of `applyBindings`.
    template <typename BindBuffer, typename FindImage, typename FindSampler> void applyComputeBindings(const Device::ComputeBindings& bindings, const Device::Capabilities& capabilities, const BindBuffer& bindBuffer, const FindImage& findImage, const FindSampler& findSampler) {
        const PipelineRules::Description& applied = requireComputePipeline();
        const ProgramSlots::Description& program = applied.program;
        std::array<Device::Buffer, Device::kMaxStorageBuffers> written{};
        std::array<Device::Image, Device::kMaxStorageImages> stored{};
        for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
            if (readsBlock(program, slot)) {
                const Device::BufferRange& range = bindings.uniformBuffers[slot];
                BufferRules::checkUniform(ObjectRules::requireBound(bindBuffer(range.buffer)), range.offset, program.blockSizes[slot]);
            }
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
            const std::uint32_t bit = 1U << slot;
            if ((program.storageBuffers & bit) == 0) {
                continue;
            }

            const BufferRules::Description& buffer = ObjectRules::requireBound(bindBuffer(bindings.storageBuffers[slot]));
            if ((program.writableStorage & bit) == 0) {
                BufferRules::checkStorage(buffer, program.storageMinimums[slot]);
                continue;
            }

            BufferRules::checkWritableStorage(buffer, program.storageMinimums[slot]);
            checkWrittenOnce(bindings, program, slot, buffer);
            written[slot] = bindings.storageBuffers[slot];
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageImages; ++slot) {
            if ((program.storageImages & (1U << slot)) != 0) {
                const Device::StorageImage& storage = bindings.storageImages[slot];
                const ImageRules::Description& image = ObjectRules::requireBound(findImage(storage.image));
                ImageRules::checkStorage(image, storage.mipLevel, program.storageImageSlots[slot]);
                checkStorageImageOnce(bindings, program, slot, image);
                stored[slot] = storage.image;
            }
        }

        for (std::size_t index = 0; index < program.textureCount; ++index) {
            const ProgramSlots::Texture& slot = program.textures[index];
            const Device::Image image = bindings.textures[slot.slot];
            const ImageRules::Description& description = ObjectRules::require(findImage(image));
            if (description.frame) {
                throw ContractError(ContractError::Rule::Bindings);
            }

            ImageRules::checkSampled(description, slot, capabilities);
            checkNotStored(bindings, program, image, description);
        }

        for (std::size_t index = 0; index < program.samplerCount; ++index) {
            const ProgramSlots::Sampler& slot = program.samplers[index];
            SamplerRules::checkBound(ObjectRules::requireBound(findSampler(bindings.samplers[slot.slot])), slot.type);
        }

        writtenBuffers = written;
        storedImages = stored;
        computeBindingsApplied = true;
    }

    // Throws `ContractError` of the rule `PassOrder` without a compute pass, of the rule `PipelineState` without a compute pipeline or the bindings it reads, and of the rule `Dispatch` for a count of workgroups below zero or above `Capabilities::maxWorkgroupCount`.
    void dispatch(int x, int y, int z, const Device::Capabilities& capabilities);

    // Throws what `dispatch` throws for the pass, the pipeline and the bindings, and of the rule `Dispatch` for arguments past the end of the buffer, for arguments that `BufferRules::checkIndirectDispatch` refuses and for the hazard of a buffer that the dispatch writes through its bindings.
    void dispatchIndirect(Device::Buffer handle, const BufferRules::Description& buffer, std::size_t offset);

    // Throws `ContractError` of the rule `NativeScope` for a native scope that is open or that begins inside a bundle or a compute pass, for uses inside a pass and for a use that names an image and a buffer, neither, or one that another use names, and of the rule `MissingObject` for an image or a buffer that does not exist. A scope between passes counts every image and buffer it uses as written by the frame that records, stands between its passes like a compute pass, and a scope inside a pass keeps the pass open for when it ends. The functions `findImage` and `findBuffer` take an object and return its description, or null for one that does not exist.
    template <typename FindImage, typename FindBuffer> void beginNativeScope(std::span<const Device::NativeUse> uses, const FindImage& findImage, const FindBuffer& findBuffer) {
        if (nativeScope || computePass || isRecordingBundle() || (pass && !uses.empty())) {
            throw ContractError(ContractError::Rule::NativeScope);
        }

        for (std::size_t index = 0; index < uses.size(); ++index) {
            const Device::NativeUse& use = uses[index];
            if (use.image.isValid() == use.buffer.isValid() || findUse(uses.first(index), use)) {
                throw ContractError(ContractError::Rule::NativeScope);
            }

            if (use.image.isValid()) {
                static_cast<void>(ObjectRules::require(findImage(use.image)));
                noteWritten(frameImages, use.image.id);
            } else {
                static_cast<void>(ObjectRules::require(findBuffer(use.buffer)));
                noteWritten(frameBuffers, use.buffer.id);
            }
        }

        nativeUses.assign(uses.begin(), uses.end());
        nativeScope = NativeScopeState{.insidePass = pass.has_value()};
        if (!pass) {
            interrupted = false;
            ++passes;
            lastPassSwapchain = false;
        }
    }

    // Throws `ContractError` of the rule `NativeScope` without a native scope, and for states that leave out an image or a buffer that the scope used, name one twice or name one that it did not use. A scope inside a pass leaves the pass without a pipeline and its bindings.
    void endNativeScope(std::span<const Device::NativeUse> left);

    // Throws `ContractError` of the rule `NativeScope` when the validation of the graphics API found an image or a buffer in another state than the one that the end of a native scope declares.
    static void requireDeclaredState(bool held) {
        if (!held) {
            throw ContractError(ContractError::Rule::NativeScope);
        }
    }

    [[nodiscard]] bool isNativeScopeOpen() const noexcept {
        return nativeScope.has_value();
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, or with a pass or a compute pass when the rule is given, for the calls that only a pass or only the time between passes takes.
    void requirePass() const;
    void requireNoPass(ContractError::Rule broken = ContractError::Rule::PassOrder) const;

    // Throws `ContractError` of the rule `PassOrder` for a pass or a compute pass that is open, and of the rule `Surface` for a surface that the frame drew into and has not committed yet, for the calls that take a surface away from the device.
    void releaseSurface(int surface) const;

    [[nodiscard]] bool isPassOpen() const noexcept {
        return pass.has_value();
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `Bundle` while a bundle records and of the rule `Draw` for a rectangle of a negative size.
    void applyRectangle(const math::Rect2D& pixels) const;

    // Throws `ContractError` of the rule `PassOrder` without a pass and of the rule `Bundle` while a bundle records, for the stencil reference and the blend color, which a bundle takes from the pass that runs it.
    void applyPassState() const;

    // Throws `ContractError` of the rule `PassOrder` without a pass and of the rule `PassAttachments` for a pipeline that draws into other attachments than the pass.
    void applyPipeline(Device::Pipeline handle, const PipelineRules::Description& pipeline);

    // Leaves the pass or the compute pass without a pipeline when the pipeline that it applied goes, so the draws and the dispatches after it break the rule `PipelineState`.
    void destroy(Device::Pipeline handle) noexcept;

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, of the rule `MissingObject` for a vertex, index, uniform buffer or texture that does not exist, of the rule `Uniforms` for a uniform buffer at the slot of a block that `applyUniforms` fed since the pipeline, and of the rule `Bindings` for a buffer, a texture or a sampler that its slot does not take, an image that `importFrame` made at a texture slot of no stream frame, a uniform buffer at the conversion block or a texture at the chroma of a stream frame, which the device binds, a missing storage buffer or sampler, an offset outside a vertex buffer or below zero for the indices, an offset between the words of a vertex buffer or between two indices, and a texture that the pass draws or resolves into. The function `bindBuffer` takes a buffer that the bindings bind and returns its description, or null for a buffer that does not exist, `findImage` does the same for an image and `findSampler` for a sampler.
    template <typename BindBuffer, typename FindImage, typename FindSampler> void applyBindings(const Device::Bindings& bindings, const Device::Capabilities& capabilities, const BindBuffer& bindBuffer, const FindImage& findImage, const FindSampler& findSampler) {
        const PipelineRules::Description& applied = requirePipeline();
        for (std::size_t index = 0; index < applied.bufferCount; ++index) {
            const BufferRules::Description& buffer = ObjectRules::require(bindBuffer(bindings.vertexBuffers[index]));
            BufferRules::checkVertex(buffer);
            checkBundled(buffer);
            checkVertexOffset(bindings.vertexOffsets[index], buffer);
            vertexBytes[index] = buffer.size - static_cast<std::size_t>(bindings.vertexOffsets[index]);
            vertexLabels[index].assign(buffer.label);
        }

        if (applied.indexType != Device::IndexType::None) {
            const BufferRules::Description& buffer = ObjectRules::require(bindBuffer(bindings.indexBuffer));
            BufferRules::checkIndex(buffer);
            checkBundled(buffer);
            checkIndexOffset(bindings.indexOffset, applied.indexType, buffer);
            indexBytes = buffer.size;
            indexOffset = static_cast<std::size_t>(bindings.indexOffset);
            indexLabel.assign(buffer.label);
        }

        bufferBlocks = 0;
        for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
            const Device::BufferRange& range = bindings.uniformBuffers[slot];
            if ((applied.program.conversionBlocks & (1U << slot)) != 0 && range.buffer.isValid()) {
                throw ContractError(ContractError::Rule::Bindings);
            }

            if (!readsBlock(applied.program, slot) || !range.buffer.isValid()) {
                continue;
            }

            bindUniformBuffer(slot, ObjectRules::require(bindBuffer(range.buffer)), range.offset);
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
            if ((applied.program.storageBuffers & (1U << slot)) != 0) {
                BufferRules::checkStorage(ObjectRules::requireBound(bindBuffer(bindings.storageBuffers[slot])), applied.program.storageMinimums[slot]);
            }
        }

        for (std::size_t index = 0; index < applied.program.textureCount; ++index) {
            const ProgramSlots::Texture& slot = applied.program.textures[index];
            const Device::Image image = bindings.textures[slot.slot];
            const ImageRules::Description& description = ObjectRules::require(findImage(image));
            if (description.frame && (applied.program.frameTextures & (1U << slot.slot)) == 0) {
                throw ContractError(ContractError::Rule::Bindings);
            }

            checkTexture(image, description, slot, capabilities);
        }

        for (std::size_t slot = 0; slot < Device::kMaxTextures; ++slot) {
            if ((applied.program.chromaTextures & (1U << slot)) != 0 && bindings.textures[slot].isValid()) {
                throw ContractError(ContractError::Rule::Bindings);
            }
        }

        for (std::size_t index = 0; index < applied.program.samplerCount; ++index) {
            const ProgramSlots::Sampler& slot = applied.program.samplers[index];
            SamplerRules::checkBound(ObjectRules::requireBound(findSampler(bindings.samplers[slot.slot])), slot.type);
        }

        bindingsApplied = true;
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, of the rule `Bundle` while a bundle records, and of the rule `Uniforms` for a slot that holds no block of the program, bytes of another size than the block, or a block that a uniform buffer of the bindings feeds.
    void applyUniforms(int slot, std::size_t size);

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, without the bindings that its draws read or without a uniform block of its program fed, and of the rule `Draw` for a negative first vertex, count or number of instances, and for the hazard of indices or instances past the end of their buffers.
    void draw(int first, int count, int instances) const;

    // Throws `ContractError` as `draw` does without a pass, a pipeline, its bindings or its uniforms, of the rule `Draw` in a pass of several views, for a pipeline with indices whose bindings read them from an offset, for a negative count, for a count buffer on a device without `indirectDrawCount` and for buffers that `BufferRules::checkIndirectDraw` refuses, and for the hazard of records or a count past the end of their buffers. The count is the description of the count buffer, or null without one.
    void drawIndirect(const Device::IndirectDraws& draws, const BufferRules::Description& arguments, const BufferRules::Description* count, const Device::Capabilities& capabilities) const;

    // Throws `ContractError` of the rule `Bundle` while a bundle records, and of the rule `DebugGroup` for a group without a name, for a pop without a group, and for a pop of a group that was pushed inside the pass or the compute pass when none is open or outside it when one is.
    void pushDebugGroup(std::string_view name);
    void popDebugGroup();

    // Throws `ContractError` of the rule `BufferWrite` inside a pass or a compute pass. A write into a dynamic buffer and a copy are recorded between the passes around them, as `Device::PassDesc` describes.
    void writeBuffer(Device::Buffer handle, Device::BufferUpdate update);
    void copyBuffer(Device::Buffer destination);

    // Throws `ContractError` of the rule `ImageWrite` inside a pass or a compute pass. The copy is recorded between the passes around it.
    void copyBlocks();

    // Throws `ContractError` of the rule `ImageWrite` for a write of images after a pass of the frame, after mipmaps of the frame or a second time in a frame.
    void writeImages();

    // Throws `ContractError` of the rule `ImageWrite` with the hazard of a write after a write and the label of the image when two writes of one call reach the same pixel of a mip level and layer of an image, whose description `findImage` returns.
    template <typename FindImage> void checkDistinctWrites(std::span<const Device::ImageWrite> writes, const FindImage& findImage) {
        sweep.clear();
        for (const Device::ImageWrite& write : writes) {
            sweep.add(write.region, {.image = write.image.id, .mipLevel = write.mipLevel, .layer = write.layer});
        }

        const std::optional<std::size_t> repeated = sweep.findOverlap();
        if (repeated) {
            const ImageRules::Description& image = findImage(writes[*repeated].image);
            throw ContractError(ContractError::Rule::ImageWrite, ContractError::Hazard::WriteAfterWrite, {}, image.label);
        }
    }

    // Throws `ContractError` of the rule `Mipmaps` inside a pass.
    void generateMipmaps();

    // Throws `ContractError` of the rule `PassOrder` for a read of an image inside a pass, of the rule `Readback` for a read of a buffer inside a pass, and of the rule `Readback` for the hazard of a read of an image that a pass or a dispatch of the frame that records drew or wrote, or of a buffer that a write, a copy or a dispatch of that frame wrote, which only the commit of the frame makes readable.
    void readImage(Device::Image handle, const ImageRules::Description& image) const;
    void readBuffer(Device::Buffer handle, const BufferRules::Description& buffer) const;

    // Throws `ContractError` of the rule `PassOrder` inside a pass and of the rule `DebugGroup` while a debug group is open, and begins the next frame.
    void commit();

    // Ends the frame of a lost device wherever it stood, inside a pass or a debug group as well, since a lost device records nothing more.
    void abandonFrame() noexcept;

    // Throws `ContractError` of the rule `PassOrder` inside a pass and of the rule `Capture` for a capture that begins while one records or ends while none does.
    void beginCapture();
    void endCapture();

  private:
    // The native scope that is open and whether it began inside a pass, whose uses `nativeUses` keeps.
    struct NativeScopeState {
        bool insidePass = false;
    };

    // Whether a use among `uses` names the image or the buffer of `use`.
    [[nodiscard]] static bool findUse(std::span<const Device::NativeUse> uses, const Device::NativeUse& use) noexcept;

    // A mip level and a layer of an image that a pass draws or resolves into.
    struct Subresource {
        Device::Image image{};
        int mipLevel = 0;
        int layer = 0;
    };

    // The pass that is open, with the attachments that its pipelines draw into, the mip levels and layers it draws or resolves into, how many debug groups were open when it began and whether it is a bundle that records. Each attachment draws a layer for each view of the pass, or one layer and the layer of its resolve.
    struct OpenPass {
        PipelineRules::Targets targets{};
        std::array<Subresource, (Device::kMaxColorTargets + 1) * std::max(Device::kMultiviewViews, 2)> drawn{};
        std::size_t drawnCount = 0;
        std::size_t debugGroups = 0;
        bool bundle = false;
        Device::QuerySet queries{};
        std::optional<int> query{};
    };

    template <typename FindImage> static void describeOffscreenPass(const Device::PassDesc& desc, const PassRules::Extent& extent, OpenPass& opened, const FindImage& findImage) {
        for (const Device::ColorAttachment& color : desc.colors) {
            for (int view = 0; view < extent.views; ++view) {
                opened.drawn[opened.drawnCount++] = {.image = color.image, .mipLevel = color.mipLevel, .layer = color.layer + view};
            }

            if (color.resolve.isValid()) {
                opened.drawn[opened.drawnCount++] = {.image = color.resolve, .mipLevel = color.resolveMipLevel, .layer = color.resolveLayer};
            }

            opened.targets.colors[opened.targets.colorCount++] = findImage(color.image).format;
        }

        if (desc.depthStencil) {
            const Device::DepthStencilAttachment& depthStencil = *desc.depthStencil;
            for (int view = 0; view < extent.views; ++view) {
                opened.drawn[opened.drawnCount++] = {.image = depthStencil.image, .mipLevel = depthStencil.mipLevel, .layer = depthStencil.layer + view};
            }

            if (depthStencil.resolve.isValid()) {
                opened.drawn[opened.drawnCount++] = {.image = depthStencil.resolve, .mipLevel = depthStencil.resolveMipLevel, .layer = depthStencil.resolveLayer};
            }

            opened.targets.depthStencil = findImage(depthStencil.image).format;
        }

        opened.targets.sampleCount = extent.sampleCount;
        opened.targets.views = extent.views;
    }

    // Throws `ContractError` of the rule `PassAttachments` for the hazard of two attachments or resolves of the pass at one mip level and layer of an image.
    template <typename FindImage> void checkDrawnOnce(const OpenPass& opened, const FindImage& findImage) const {
        for (std::size_t index = 0; index < opened.drawnCount; ++index) {
            const Subresource& drawn = opened.drawn[index];
            for (std::size_t earlier = 0; earlier < index; ++earlier) {
                const Subresource& other = opened.drawn[earlier];
                if (other.image == drawn.image && other.mipLevel == drawn.mipLevel && other.layer == drawn.layer) {
                    throw ContractError(ContractError::Rule::PassAttachments, ContractError::Hazard::WriteAfterWrite, passLabel, findImage(drawn.image).label);
                }
            }
        }
    }

    // Throws `ContractError` of the rule and the hazard, with the label of the pass that is open and the label of the resource.
    [[noreturn]] void raise(ContractError::Rule rule, ContractError::Hazard hazard, std::string_view resource) const;

    // Adds the id of a buffer or an image to the ones that the frame that records wrote, once.
    static void noteWritten(std::vector<std::uint64_t>& written, std::uint64_t id);
    void noteDispatchWrites();

    [[nodiscard]] static bool readsBlock(const ProgramSlots::Description& program, std::size_t slot) noexcept {
        return (program.blocks & (1U << slot)) != 0;
    }

    // The compute pass that is open, with how many debug groups were open when it began.
    struct OpenComputePass {
        std::size_t debugGroups = 0;
    };

    // Throws `ContractError` of the rule `Bindings` when the buffer of the writable storage slot is bound at a uniform block or at another storage slot of the program as well, which a device may not read or write while a dispatch writes it.
    void checkWrittenOnce(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, std::size_t written, const BufferRules::Description& buffer) const;

    // Throws `ContractError` of the rule `Bindings` when an earlier storage image slot of the program names the same mip level of the same image.
    void checkStorageImageOnce(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, std::size_t slot, const ImageRules::Description& image) const;

    // Throws `ContractError` of the rule `Bindings` when the texture samples the mip level of an image that a storage image slot of the program writes.
    void checkNotStored(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, Device::Image image, const ImageRules::Description& description) const;

    [[nodiscard]] const PipelineRules::Description& requireComputePipeline() const;
    void requireDispatch() const;
    [[nodiscard]] bool isInsidePass() const noexcept {
        return pass.has_value() || computePass.has_value();
    }
    [[nodiscard]] std::size_t getPassDebugGroups() const noexcept {
        return pass ? pass->debugGroups : computePass->debugGroups;
    }

    void beginSwapchainPass(const Device::PassDesc& desc, std::optional<int> surfaceSamples) const;
    void open(const OpenPass& opened, bool swapchain, int surface);
    [[nodiscard]] const PipelineRules::Description& requirePipeline() const;
    void requireDrawInputs(const PipelineRules::Description& applied) const;
    void checkVertexOffset(int offset, const BufferRules::Description& buffer) const;
    void checkIndexOffset(int offset, Device::IndexType type, const BufferRules::Description& buffer) const;
    void bindUniformBuffer(std::size_t slot, const BufferRules::Description& buffer, std::size_t offset);

    // Throws `ContractError` of the rule `Bundle` for a stream buffer that a bundle that records binds, whose bytes move from frame to frame.
    void checkBundled(const BufferRules::Description& buffer) const;
    void checkTexture(Device::Image image, const ImageRules::Description& description, const ProgramSlots::Texture& slot, const Device::Capabilities& capabilities) const;
    [[nodiscard]] bool drewSurface(int surface) const noexcept;

    // The pass that is open, the pipeline it applied last with the bytes of the buffers its bindings read from their offsets, and the uniform blocks that `applyUniforms` fed and that uniform buffers of the bindings feed.
    std::optional<OpenPass> pass;
    std::optional<PipelineRules::Description> pipeline;
    Device::Pipeline appliedPipeline{};
    bool bindingsApplied = false;
    std::array<std::size_t, Device::kMaxVertexBuffers> vertexBytes{};
    std::size_t indexBytes = 0;
    std::size_t indexOffset = 0;

    // The label of the pass or the compute pass that began last, and the labels of the buffers its last bindings read vertices and indices from, which the hazards of its draws name.
    std::string passLabel;
    std::array<std::string, Device::kMaxVertexBuffers> vertexLabels;
    std::string indexLabel;
    std::uint32_t appliedBlocks = 0;
    std::uint32_t bufferBlocks = 0;

    // The compute pass that is open with the compute pipeline it applied last and whether the bindings of that pipeline followed it.
    std::optional<OpenComputePass> computePass;
    std::optional<PipelineRules::Description> computePipeline;
    Device::Pipeline appliedComputePipeline{};
    bool computeBindingsApplied = false;
    // The buffers that the dispatches write at the writable storage slots of the last compute bindings, which no indirect dispatch reads its arguments from, and the images they write at the storage image slots.
    std::array<Device::Buffer, Device::kMaxStorageBuffers> writtenBuffers{};
    std::array<Device::Image, Device::kMaxStorageImages> storedImages{};

    std::optional<NativeScopeState> nativeScope;
    std::vector<Device::NativeUse> nativeUses;

    // The ids of the buffers and the images that the frame that records wrote, which no readback reads before the commit of the frame.
    std::vector<std::uint64_t> frameBuffers;
    std::vector<std::uint64_t> frameImages;

    // The regions of the writes of images, in storage that the check of the next frame reuses.
    RegionSweep sweep;

    // Whether each open debug group was pushed inside a pass or a compute pass, from the oldest.
    std::vector<bool> debugGroups;

    // The passes of the frame, the surfaces its swapchain passes drew into with the last of them, and whether the last pass was a swapchain pass.
    std::size_t passes = 0;

    // The number of the frame that records, which tells the queries that it ran already.
    std::uint64_t frame = 1;
    std::vector<int> swapchainSurfaces;
    int lastSwapchainSurface = 0;
    bool lastSwapchainColorOnly = false;
    bool lastPassSwapchain = false;

    // Whether a debug group was pushed or popped, or a copy recorded, between passes since the last pass began.
    bool interrupted = false;

    bool imagesWritten = false;
    bool mipmapsGenerated = false;
    bool capturing = false;
};

} // namespace haylen::gpu
