#include "gpu/ProgramSlots.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

#include "gpu/BufferRules.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

ProgramSlots::Description ProgramSlots::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Device::Language language) {
    checkCode(desc, language);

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

        if (texture.type == Device::TextureType::CubeArray && !capabilities.cubeArrays) {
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

    checkPairs(desc);
    return describe(desc);
}

// SPIR-V comes as the words of a module, the language of a port as the bytes its shader tool wrote, and every other language as text, whose blocks GLSL finds by their names.
void ProgramSlots::checkCode(const Device::ProgramDesc& desc, Device::Language language) {
    const Device::StageCode& vertex = desc.vertex;
    const Device::StageCode& fragment = desc.fragment;
    switch (language) {
    case Device::Language::None:
        return;
    case Device::Language::Spirv:
        if (vertex.bytecode.empty() || fragment.bytecode.empty() || vertex.bytecode.size() % 4 != 0 || fragment.bytecode.size() % 4 != 0) {
            throw ContractError(ContractError::Rule::Program);
        }

        return;
    case Device::Language::Port:
        if (vertex.bytecode.empty() || fragment.bytecode.empty()) {
            throw ContractError(ContractError::Rule::Program);
        }

        return;
    case Device::Language::Glsl430:
    case Device::Language::Glsl300es:
    case Device::Language::Glsl310es:
        if (std::ranges::any_of(desc.blocks, [](const Device::BlockBinding& block) { return block.glslName.empty(); })) {
            throw ContractError(ContractError::Rule::Program);
        }

        break;
    default:
        break;
    }

    if (vertex.source.empty() || fragment.source.empty()) {
        throw ContractError(ContractError::Rule::Program);
    }
}

// The texture units of GLSL take a texture of the program and a sampler slot each, at most as many as the texture slots.
void ProgramSlots::checkPairs(const Device::ProgramDesc& desc) {
    if (desc.pairs.size() > Device::kMaxTextures) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::TexturePair& pair : desc.pairs) {
        const bool texture = std::ranges::any_of(desc.textures, [&pair](const Device::TextureBinding& binding) { return binding.slot == pair.texture; });
        if (!texture || pair.sampler < 0 || pair.sampler >= static_cast<int>(Device::kMaxSamplers)) {
            throw ContractError(ContractError::Rule::Program);
        }
    }
}

void ProgramSlots::checkRegisters(const Device::ProgramDesc& desc, const Registers& registers) {
    checkRange(desc.blocks, registers.blocks);
    checkRange(desc.storageBuffers, registers.storageBuffers);
    checkRange(desc.textures, registers.textures);
    checkRange(desc.samplers, registers.samplers);
    if (registers.distinct && (shareNumbers(desc.blocks) || shareNumbers(desc.storageBuffers) || shareNumbers(desc.textures) || shareNumbers(desc.samplers))) {
        throw ContractError(ContractError::Rule::Program);
    }
}

ProgramSlots::Sets ProgramSlots::findSets(const Device::ProgramDesc& desc) {
    Sets sets;
    findSet(desc.blocks, sets.uniforms);
    findSet(desc.storageBuffers, sets.resources);
    findSet(desc.textures, sets.resources);
    findSet(desc.samplers, sets.resources);
    if (sets.uniforms && sets.uniforms == sets.resources) {
        throw ContractError(ContractError::Rule::Program);
    }

    return sets;
}

void ProgramSlots::checkSets(const Device::ProgramDesc& desc, const Sets& sets) {
    checkSet(desc.blocks, sets.uniforms);
    checkSet(desc.storageBuffers, sets.resources);
    checkSet(desc.textures, sets.resources);
    checkSet(desc.samplers, sets.resources);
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
