#include "gpu/direct3d/ShaderRegisters.hpp"

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu::direct3d {

ProgramSlots::Description ShaderRegisters::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities) {
    const ProgramSlots::Description slots = ProgramSlots::check(desc, capabilities);

    if (shareRegisters(desc.blocks) || shareRegisters(desc.storageBuffers) || shareRegisters(desc.textures) || shareRegisters(desc.samplers)) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::TextureBinding& texture : desc.textures) {
        if (texture.binding >= kFirstStorageRegister) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    for (const Device::StorageBinding& storage : desc.storageBuffers) {
        if (storage.binding < kFirstStorageRegister || storage.binding >= static_cast<int>(kShaderResources)) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    return slots;
}

} // namespace haylen::gpu::direct3d
