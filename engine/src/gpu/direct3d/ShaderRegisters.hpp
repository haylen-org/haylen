#pragma once

#include <cstddef>
#include <limits>

#include "gpu/ProgramSlots.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::gpu::direct3d {

// The check of the registers that the code of a program, HLSL or the DXIL made from it, binds its uniform blocks, storage buffers, storage images, textures and samplers to, which the devices of Direct3D 11 and 12 share. Beyond the slots that every device checks, no two bindings of one kind and one stage share a register, which Direct3D 11 would bind one over the other and Direct3D 12 would refuse in the root signature. Textures take the shader resource registers below `kFirstStorageRegister` and the storage buffers that a stage reads, as raw buffers, the ones from it on, while the storage buffers that a compute stage writes and its storage images share the unordered access registers below `kUnorderedRegisters`, the ones that a compute stage of feature level 11_0 binds.
class ShaderRegisters final {
  public:
    static constexpr int kFirstStorageRegister = static_cast<int>(Device::kMaxTextures);
    static constexpr std::size_t kShaderResources = Device::kMaxTextures + Device::kMaxStorageBuffers;
    static constexpr int kUnorderedRegisters = 8;

    // The registers of uniform blocks and of samplers that a device of Direct3D binds, past which a program binds nothing.
    struct Limits {
        int blocks = std::numeric_limits<int>::max();
        int samplers = std::numeric_limits<int>::max();
    };

    ShaderRegisters() = delete;

    // Throws `ContractError` of the rule `Program` for the slots that `ProgramSlots` refuses, for two bindings of one kind and one stage at one register and for a binding outside its registers, and returns the slots of the program.
    [[nodiscard]] static ProgramSlots::Description check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Language language, const Limits& limits = {});
};

} // namespace haylen::gpu::direct3d
