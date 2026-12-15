#pragma once

#include <cstddef>
#include <span>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The check of the slots that a program binds its uniform blocks, storage buffers, textures and samplers at, which every device runs the same way before it reads them. Each binding names a slot of the contract and a binding number at zero or above, a block holds bytes, a storage buffer holds bytes or an array of whole words and each stage reads at most the storage buffers of the device, a multisampled texture slot is flat and reads no filtered floats on a device with multisampled textures, no two storage buffers of the program share a slot, and no two other bindings of one kind and one stage share a slot.
class ProgramSlots final {
  public:
    ProgramSlots() = delete;

    // Throws `ContractError` of the rule `Program` for a binding outside the slots of the contract, a binding number below zero, a block without bytes, a storage buffer without bytes or with elements of part of a word, more storage buffers in a stage than the device reads, a multisampled texture slot that the device or the contract does not take, two storage buffers at one slot, or two other bindings of one kind and one stage at one slot.
    static void check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities);

  private:
    template <typename Binding> [[nodiscard]] static bool shareSlots(std::span<const Binding> bindings) noexcept {
        for (std::size_t index = 0; index < bindings.size(); ++index) {
            for (std::size_t other = index + 1; other < bindings.size(); ++other) {
                if (bindings[index].stage == bindings[other].stage && bindings[index].slot == bindings[other].slot) {
                    return true;
                }
            }
        }

        return false;
    }
};

} // namespace haylen::gpu
