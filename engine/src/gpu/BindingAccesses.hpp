#pragma once

#include <cstddef>
#include <cstdint>

#include "gpu/Accesses.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The accesses that a draw or a dispatch makes through its bindings, which every device that keeps the state of its resources asks the same way. A draw reads its vertex and index buffers, its uniform buffers, its storage buffers and the mip levels its textures sample. A dispatch reads its uniform buffers and the storage buffers that the program reads, writes the storage buffers that it writes and one mip level for each storage image slot, and reads the mip levels its textures sample.
class BindingAccesses final {
  public:
    BindingAccesses() = delete;

    // Calls `visitBuffer(buffer, access)` for each buffer and `visitImage(image, -1, access)` for each texture, for every mip level of the image or the view.
    template <typename VisitBuffer, typename VisitImage> static void forDraw(const Device::Bindings& bindings, const PipelineRules::Description& pipeline, const VisitBuffer& visitBuffer, const VisitImage& visitImage) {
        const ProgramSlots::Description& program = pipeline.program;
        for (std::size_t index = 0; index < pipeline.bufferCount; ++index) {
            visitBuffer(bindings.vertexBuffers[index], Accesses::of(Accesses::Kind::VertexInput));
        }

        if (pipeline.indexType != Device::IndexType::None) {
            visitBuffer(bindings.indexBuffer, Accesses::of(Accesses::Kind::VertexInput));
        }

        for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
            const Device::Buffer uniforms = bindings.uniformBuffers[slot].buffer;
            if ((program.blocks & (1U << slot)) != 0 && uniforms.isValid()) {
                visitBuffer(uniforms, Accesses::of(Accesses::Kind::Uniform));
            }
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
            if ((program.storageBuffers & (1U << slot)) != 0) {
                visitBuffer(bindings.storageBuffers[slot], Accesses::of(Accesses::Kind::ShaderRead));
            }
        }

        for (std::size_t index = 0; index < program.textureCount; ++index) {
            visitImage(bindings.textures[program.textures[index].slot], -1, Accesses::of(Accesses::Kind::ShaderRead));
        }
    }

    // Calls `visitBuffer(buffer, access)` for each buffer and `visitImage(image, mipLevel, access)` for each storage image slot, with the mip level it writes, and for each texture, with a mip level of -1 for every level of the image or the view.
    template <typename VisitBuffer, typename VisitImage> static void forDispatch(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, const VisitBuffer& visitBuffer, const VisitImage& visitImage) {
        const Accesses read = Accesses::of(Accesses::Kind::ComputeRead);
        const Accesses written = Accesses::of(Accesses::Kind::ComputeWrite);
        for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
            const Device::Buffer uniforms = bindings.uniformBuffers[slot].buffer;
            if ((program.blocks & (1U << slot)) != 0 && uniforms.isValid()) {
                visitBuffer(uniforms, read);
            }
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
            const std::uint32_t bit = 1U << slot;
            if ((program.storageBuffers & bit) != 0) {
                visitBuffer(bindings.storageBuffers[slot], (program.writableStorage & bit) != 0 ? written : read);
            }
        }

        for (std::size_t slot = 0; slot < Device::kMaxStorageImages; ++slot) {
            if ((program.storageImages & (1U << slot)) != 0) {
                const Device::StorageImage& level = bindings.storageImages[slot];
                visitImage(level.image, level.mipLevel, written);
            }
        }

        for (std::size_t index = 0; index < program.textureCount; ++index) {
            visitImage(bindings.textures[program.textures[index].slot], -1, read);
        }
    }
};

} // namespace haylen::gpu
