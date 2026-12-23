#include "gpu/direct3d/ShaderRegisters.hpp"

namespace haylen::gpu::direct3d {

ProgramSlots::Description ShaderRegisters::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Language language, const Limits& limits) {
    const ProgramSlots::Description slots = ProgramSlots::check(desc, capabilities, language);
    const ProgramSlots::Registers registers{
        .blocks = {.end = limits.blocks},
        .storageBuffers = {.first = kFirstStorageRegister, .end = static_cast<int>(kShaderResources)},
        .writableStorageBuffers = ProgramSlots::Range{.end = kUnorderedRegisters},
        .storageImages = {.end = kUnorderedRegisters},
        .textures = {.end = kFirstStorageRegister},
        .samplers = {.end = limits.samplers},
        .distinct = true,
        .sharedWrites = true,
    };
    ProgramSlots::checkRegisters(desc, registers);
    return slots;
}

} // namespace haylen::gpu::direct3d
