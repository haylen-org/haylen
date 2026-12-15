#include "gpu/ProgramSlots.hpp"

#include <array>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

void ProgramSlots::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities) {
    for (const Device::BlockBinding& block : desc.blocks) {
        if (block.slot < 0 || block.slot >= static_cast<int>(Device::kMaxBlocks) || block.size == 0 || block.binding < 0) {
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
}

} // namespace haylen::gpu
