#include "gpu/ProgramSlots.hpp"

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

void ProgramSlots::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities) {
    for (const Device::BlockBinding& block : desc.blocks) {
        if (block.slot < 0 || block.slot >= static_cast<int>(Device::kMaxBlocks) || block.size == 0 || block.binding < 0) {
            throw ContractError(ContractError::Rule::Program);
        }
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

    if (shareSlots(desc.blocks) || shareSlots(desc.textures) || shareSlots(desc.samplers)) {
        throw ContractError(ContractError::Rule::Program);
    }
}

} // namespace haylen::gpu
