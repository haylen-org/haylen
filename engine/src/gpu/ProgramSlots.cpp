#include "gpu/ProgramSlots.hpp"

#include <array>
#include <cstdint>

#include "gpu/BufferRules.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

ProgramSlots::Description ProgramSlots::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities) {
    for (const Device::BlockBinding& block : desc.blocks) {
        if (block.slot < 0 || block.slot >= static_cast<int>(Device::kMaxBlocks) || block.size == 0 || block.size > capabilities.maxUniformBlockSize || block.binding < 0) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    // A stage reads at most the storage buffers that the device gives it, and a buffer with an array without a size holds whole words in each element.
    std::array<int, 2> storageBuffers{};
    for (const Device::StorageBinding& buffer : desc.storageBuffers) {
        if (buffer.slot < 0 || buffer.slot >= static_cast<int>(Device::kMaxStorageBuffers) || buffer.binding < 0 || buffer.stride % 4 != 0 || (buffer.size == 0 && buffer.stride == 0)) {
            throw ContractError(ContractError::Rule::Program);
        }

        ++storageBuffers[static_cast<std::size_t>(buffer.stage)];
    }

    if (storageBuffers[0] > capabilities.maxVertexStorageBuffers || storageBuffers[1] > capabilities.maxFragmentStorageBuffers) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::TextureBinding& texture : desc.textures) {
        if (texture.slot < 0 || texture.slot >= static_cast<int>(Device::kMaxTextures) || texture.binding < 0) {
            throw ContractError(ContractError::Rule::Program);
        }

        const bool filtered = texture.sampleType == Device::SampleType::Float || texture.sampleType == Device::SampleType::Depth;
        if (texture.multisampled && (!capabilities.multisampledTextures || texture.type != Device::TextureType::Flat || filtered)) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    for (const Device::SamplerBinding& sampler : desc.samplers) {
        if (sampler.slot < 0 || sampler.slot >= static_cast<int>(Device::kMaxSamplers) || sampler.binding < 0) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    // A slot of a storage buffer names one buffer of the program, which one stage reads, as the bind groups and descriptor sets of the resources hold one entry for each slot.
    for (std::size_t index = 0; index < desc.storageBuffers.size(); ++index) {
        for (std::size_t other = index + 1; other < desc.storageBuffers.size(); ++other) {
            if (desc.storageBuffers[index].slot == desc.storageBuffers[other].slot) {
                throw ContractError(ContractError::Rule::Program);
            }
        }
    }

    if (shareSlots(desc.blocks) || shareSlots(desc.textures) || shareSlots(desc.samplers)) {
        throw ContractError(ContractError::Rule::Program);
    }

    return describe(desc);
}

// A block that both stages read at one slot takes the bytes of the first of them, as the uniforms of that slot feed both.
ProgramSlots::Description ProgramSlots::describe(const Device::ProgramDesc& desc) noexcept {
    Description description;
    for (const Device::BlockBinding& block : desc.blocks) {
        const std::uint32_t bit = 1U << static_cast<unsigned>(block.slot);
        if ((description.blocks & bit) == 0) {
            description.blocks |= bit;
            description.blockSizes[static_cast<std::size_t>(block.slot)] = block.size;
        }
    }

    for (const Device::StorageBinding& storage : desc.storageBuffers) {
        description.storageBuffers |= 1U << static_cast<unsigned>(storage.slot);
        description.storageMinimums[static_cast<std::size_t>(storage.slot)] = BufferRules::getStorageMinimum(storage);
    }

    for (const Device::TextureBinding& texture : desc.textures) {
        description.textures[description.textureCount++] = {.slot = static_cast<std::uint8_t>(texture.slot), .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled};
    }

    for (const Device::SamplerBinding& sampler : desc.samplers) {
        description.samplers[description.samplerCount++] = {.slot = static_cast<std::uint8_t>(sampler.slot), .type = sampler.type};
    }

    return description;
}

} // namespace haylen::gpu
