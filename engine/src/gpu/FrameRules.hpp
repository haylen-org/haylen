#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/SamplerRules.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::gpu {

// The order of the calls of a frame against the contract of `Device`, which every device follows the same way by calling it first in each of its entries: passes open and close in turn, the swapchain passes into one surface follow one another and keep what a multisampled window drew only right after it, draws happen inside a pass with a pipeline of the attachments of the pass, the bindings its draws read and every uniform block of its program fed once, a draw reads only the indices and the instances that its buffers hold, no draw samples what its pass draws into, debug groups balance inside a pass and between passes, writes, copies, mipmaps and readbacks happen between passes, the images of a frame are written once before its passes, and captures begin and end in turn. A broken call throws `ContractError`, and nothing the rules keep allocates once a frame repeats the one before it.
class FrameRules final {
  public:
    // Throws `ContractError` of the rule `PassOrder` for a pass that is open, of the rule `Surface` for a swapchain pass into a surface that does not exist, whose samples are none, into a surface that a pass into another surface left in the frame, or that keeps what a multisampled window drew without following its swapchain pass directly, and for an offscreen pass that names a surface, and of the rule `PassAttachments` for attachments that `PassRules` refuses. Returns the size and the sample count of an offscreen pass, or nothing for a swapchain pass. The function `findImage` takes an image and returns its description, or null for an image that does not exist.
    template <typename FindImage> PassRules::Extent beginPass(const Device::PassDesc& desc, const Device::Capabilities& capabilities, std::optional<int> surfaceSamples, const FindImage& findImage) {
        requireNoPass();

        OpenPass opened{.debugGroups = debugGroups.size()};
        PassRules::Extent extent;
        if (desc.colors.empty() && !desc.depthStencil) {
            beginSwapchainPass(desc, surfaceSamples);
            opened.targets.swapchain = true;
        } else {
            if (desc.surface != 0) {
                throw ContractError(ContractError::Rule::Surface);
            }

            extent = PassRules::check(desc, capabilities, [&findImage](Device::Image image) -> const ImageRules::Description& { return require(findImage(image)); });
            describeOffscreenPass(desc, extent, opened, [&findImage](Device::Image image) -> const ImageRules::Description& { return require(findImage(image)); });
        }

        open(opened, desc.colors.empty() && !desc.depthStencil, desc.surface);
        return extent;
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, and of the rule `DebugGroup` when a debug group pushed in the pass is still open.
    void endPass();

    // Closes the pass that a device failed to record after its rules opened it, so the frame goes on between passes.
    void abandonPass() noexcept {
        pass.reset();
        pipeline.reset();
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, or with one when the rule is given, for the calls that only a pass or only the time between passes takes.
    void requirePass() const;
    void requireNoPass(ContractError::Rule broken = ContractError::Rule::PassOrder) const;

    [[nodiscard]] bool isPassOpen() const noexcept {
        return pass.has_value();
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass and of the rule `Draw` for a rectangle of a negative size.
    void applyRectangle(const math::Rect& pixels) const;

    // Throws `ContractError` of the rule `PassOrder` without a pass and of the rule `PassAttachments` for a pipeline that draws into other attachments than the pass.
    void applyPipeline(Device::Pipeline handle, const PipelineRules::Description& pipeline);

    // Leaves the pass without a pipeline when the pipeline that it applied goes, so the draws after it break the rule `PipelineState`.
    void destroy(Device::Pipeline handle) noexcept;

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, of the rule `MissingObject` for a vertex, index, uniform buffer or texture that does not exist, of the rule `Uniforms` for a uniform buffer at the slot of a block that `applyUniforms` fed since the pipeline, and of the rule `Bindings` for a buffer, a texture or a sampler that its slot does not take, a missing storage buffer or sampler, an offset outside a vertex buffer or below zero for the indices, and a texture that the pass draws or resolves into. The function `bindBuffer` takes a buffer that the bindings bind and returns its description, or null for a buffer that does not exist, `findImage` does the same for an image and `findSampler` for a sampler.
    template <typename BindBuffer, typename FindImage, typename FindSampler> void applyBindings(const Device::Bindings& bindings, const Device::Capabilities& capabilities, const BindBuffer& bindBuffer, const FindImage& findImage, const FindSampler& findSampler) {
        const PipelineRules::Description& applied = requirePipeline();
        for (std::size_t index = 0; index < applied.bufferCount; ++index) {
            const BufferRules::Description& buffer = require(bindBuffer(bindings.vertexBuffers[index]));
            BufferRules::checkVertex(buffer);
            checkVertexOffset(bindings.vertexOffsets[index], buffer.size);
            vertexBytes[index] = buffer.size - static_cast<std::size_t>(bindings.vertexOffsets[index]);
        }

        if (applied.indexType != Device::IndexType::None) {
            const BufferRules::Description& buffer = require(bindBuffer(bindings.indexBuffer));
            BufferRules::checkIndex(buffer);
            checkIndexOffset(bindings.indexOffset);
            indexBytes = buffer.size;
            indexOffset = static_cast<std::size_t>(bindings.indexOffset);
        }

        bufferBlocks = 0;
        for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
            const Device::BufferRange& range = bindings.uniformBuffers[slot];
            if (!readsBlock(applied.program, slot) || !range.buffer.isValid()) {
                continue;
            }

            bindUniformBuffer(slot, require(bindBuffer(range.buffer)), range.offset);
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
            if ((applied.program.storageBuffers & (1U << slot)) != 0) {
                BufferRules::checkStorage(requireBound(bindBuffer(bindings.storageBuffers[slot])), applied.program.storageMinimums[slot]);
            }
        }

        for (std::size_t index = 0; index < applied.program.textureCount; ++index) {
            const ProgramSlots::Texture& slot = applied.program.textures[index];
            const Device::Image image = bindings.textures[slot.slot];
            checkTexture(image, require(findImage(image)), slot, capabilities);
        }

        for (std::size_t index = 0; index < applied.program.samplerCount; ++index) {
            const ProgramSlots::Sampler& slot = applied.program.samplers[index];
            SamplerRules::checkBound(requireBound(findSampler(bindings.samplers[slot.slot])), slot.type);
        }

        bindingsApplied = true;
    }

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, and of the rule `Uniforms` for a slot that holds no block of the program, bytes of another size than the block, or a block that a uniform buffer of the bindings feeds.
    void applyUniforms(int slot, std::size_t size);

    // Throws `ContractError` of the rule `PassOrder` without a pass, of the rule `PipelineState` without a pipeline, without the bindings that its draws read or without a uniform block of its program fed, and of the rule `Draw` for a negative first vertex, count or number of instances, or for indices or instances past the end of their buffers.
    void draw(int first, int count, int instances) const;

    // Throws `ContractError` of the rule `DebugGroup` for a group without a name, for a pop without a group, and for a pop of a group that was pushed inside the pass when no pass is open or outside it when one is.
    void pushDebugGroup(std::string_view name);
    void popDebugGroup();

    // Throws `ContractError` of the rule `BufferWrite` inside a pass. A write into a dynamic buffer and a copy are recorded between the passes around them, as `Device::PassDesc` describes.
    void writeBuffer(Device::BufferUpdate update);
    void copyBuffer();

    // Throws `ContractError` of the rule `ImageWrite` for a write of images after a pass of the frame, after mipmaps of the frame or a second time in a frame.
    void writeImages();

    // Throws `ContractError` of the rule `Mipmaps` inside a pass.
    void generateMipmaps();

    // Throws `ContractError` of the rule `PassOrder` for a read of an image inside a pass and of the rule `Readback` for a read of a buffer inside a pass.
    void readImage() const;
    void readBuffer() const;

    // Throws `ContractError` of the rule `PassOrder` inside a pass and of the rule `DebugGroup` while a debug group is open, and begins the next frame.
    void commit();

    // Ends the frame of a lost device wherever it stood, inside a pass or a debug group as well, since a lost device records nothing more.
    void abandonFrame() noexcept;

    // Throws `ContractError` of the rule `PassOrder` inside a pass and of the rule `Capture` for a capture that begins while one records or ends while none does.
    void beginCapture();
    void endCapture();

  private:
    // A mip level and a layer of an image that a pass draws or resolves into.
    struct Subresource {
        Device::Image image{};
        int mipLevel = 0;
        int layer = 0;
    };

    // The pass that is open, with the attachments that its pipelines draw into, the mip levels and layers it draws or resolves into and how many debug groups were open when it began.
    struct OpenPass {
        PipelineRules::Targets targets{};
        std::array<Subresource, (Device::kMaxColorTargets * 2) + 2> drawn{};
        std::size_t drawnCount = 0;
        std::size_t debugGroups = 0;
    };

    template <typename Description> [[nodiscard]] static const Description& require(const Description* description) {
        if (description == nullptr) {
            throw ContractError(ContractError::Rule::MissingObject);
        }

        return *description;
    }

    template <typename Description> [[nodiscard]] static const Description& requireBound(const Description* description) {
        if (description == nullptr) {
            throw ContractError(ContractError::Rule::Bindings);
        }

        return *description;
    }

    template <typename FindImage> static void describeOffscreenPass(const Device::PassDesc& desc, const PassRules::Extent& extent, OpenPass& opened, const FindImage& findImage) {
        for (const Device::ColorAttachment& color : desc.colors) {
            opened.drawn[opened.drawnCount++] = {.image = color.image, .mipLevel = color.mipLevel, .layer = color.layer};
            if (color.resolve.isValid()) {
                opened.drawn[opened.drawnCount++] = {.image = color.resolve, .mipLevel = color.resolveMipLevel, .layer = color.resolveLayer};
            }

            opened.targets.colors[opened.targets.colorCount++] = findImage(color.image).format;
        }

        if (desc.depthStencil) {
            const Device::DepthStencilAttachment& depthStencil = *desc.depthStencil;
            opened.drawn[opened.drawnCount++] = {.image = depthStencil.image, .mipLevel = depthStencil.mipLevel, .layer = depthStencil.layer};
            if (depthStencil.resolve.isValid()) {
                opened.drawn[opened.drawnCount++] = {.image = depthStencil.resolve, .mipLevel = depthStencil.resolveMipLevel, .layer = depthStencil.resolveLayer};
            }

            opened.targets.depthStencil = findImage(depthStencil.image).format;
        }

        opened.targets.sampleCount = extent.sampleCount;
    }

    [[nodiscard]] static bool readsBlock(const ProgramSlots::Description& program, std::size_t slot) noexcept {
        return (program.blocks & (1U << slot)) != 0;
    }

    void beginSwapchainPass(const Device::PassDesc& desc, std::optional<int> surfaceSamples) const;
    void open(const OpenPass& opened, bool swapchain, int surface);
    [[nodiscard]] const PipelineRules::Description& requirePipeline() const;
    static void checkVertexOffset(int offset, std::size_t size);
    static void checkIndexOffset(int offset);
    void bindUniformBuffer(std::size_t slot, const BufferRules::Description& buffer, std::size_t offset);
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
    std::uint32_t appliedBlocks = 0;
    std::uint32_t bufferBlocks = 0;

    // Whether each open debug group was pushed inside a pass, from the oldest.
    std::vector<bool> debugGroups;

    // The passes of the frame, the surfaces its swapchain passes drew into with the last of them, and whether the last pass was a swapchain pass.
    std::size_t passes = 0;
    std::vector<int> swapchainSurfaces;
    int lastSwapchainSurface = 0;
    bool lastPassSwapchain = false;

    // Whether a debug group was pushed or popped, or a copy recorded, between passes since the last pass began.
    bool interrupted = false;

    bool imagesWritten = false;
    bool mipmapsGenerated = false;
    bool capturing = false;
};

} // namespace haylen::gpu
