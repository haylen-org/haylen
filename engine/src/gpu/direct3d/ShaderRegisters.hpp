#pragma once

#include <cstddef>
#include <span>

#include "gpu/ProgramSlots.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::direct3d {

// The check of the registers that the HLSL of a program binds its uniform blocks, storage buffers, textures and samplers to, which the devices of Direct3D 11 and 12 share. Beyond the slots that every device checks, no two bindings of one kind and one stage share a register, which Direct3D 11 would bind one over the other and Direct3D 12 would refuse in the root signature. Textures take the shader resource registers below `kFirstStorageRegister` and storage buffers, as raw buffers, the ones from it on.
class ShaderRegisters final {
  public:
    static constexpr int kFirstStorageRegister = static_cast<int>(Device::kMaxTextures);
    static constexpr std::size_t kShaderResources = Device::kMaxTextures + Device::kMaxStorageBuffers;

    ShaderRegisters() = delete;

    // Throws `ContractError` of the rule `Program` for the slots that `ProgramSlots` refuses, for two bindings of one kind and one stage at one register and for a texture or a storage buffer outside its registers, and returns the slots of the program.
    [[nodiscard]] static ProgramSlots::Description check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities);

  private:
    template <typename Binding> [[nodiscard]] static bool shareRegisters(std::span<const Binding> bindings) noexcept {
        for (std::size_t index = 0; index < bindings.size(); ++index) {
            for (std::size_t other = index + 1; other < bindings.size(); ++other) {
                if (bindings[index].stage == bindings[other].stage && bindings[index].binding == bindings[other].binding) {
                    return true;
                }
            }
        }

        return false;
    }
};

} // namespace haylen::gpu::direct3d
