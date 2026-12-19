#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The check of the slots that a program binds its uniform blocks, storage buffers, textures and samplers at, which every device runs the same way before it reads them. Each binding names a slot of the contract and a binding number at zero or above, a block holds bytes, a storage buffer holds bytes or an array of whole words and each stage reads at most the storage buffers of the device, a multisampled texture slot is flat and reads no filtered floats on a device with multisampled textures, no two storage buffers of the program share a slot, and no two other bindings of one kind and one stage share a slot.
class ProgramSlots final {
  public:
    // A texture slot of a stage of a program with what it reads.
    struct Texture {
        std::uint8_t slot = 0;
        Device::TextureType type = Device::TextureType::Flat;
        Device::SampleType sampleType = Device::SampleType::Float;
        bool multisampled = false;
    };

    // A sampler slot of a stage of a program with the samplers it takes.
    struct Sampler {
        std::uint8_t slot = 0;
        Device::SamplerType type = Device::SamplerType::Filtering;
    };

    // What a device keeps of the slots of a program to check the draws that read them: the slots of its uniform blocks with the bytes of each, the slots of its storage buffers with the fewest bytes that each reads, and the texture and sampler slots of each stage.
    struct Description {
        std::uint32_t blocks = 0;
        std::array<std::uint32_t, Device::kMaxBlocks> blockSizes{};
        std::uint32_t storageBuffers = 0;
        std::array<std::uint32_t, Device::kMaxStorageBuffers> storageMinimums{};
        std::array<Texture, Device::kMaxTextures * 2> textures{};
        std::uint8_t textureCount = 0;
        std::array<Sampler, Device::kMaxSamplers * 2> samplers{};
        std::uint8_t samplerCount = 0;

        // Whether the draws of the program read a storage buffer, a texture or a sampler of the bindings.
        [[nodiscard]] bool readsResources() const noexcept {
            return storageBuffers != 0 || textureCount != 0 || samplerCount != 0;
        }
    };

    ProgramSlots() = delete;

    // Throws `ContractError` of the rule `Program` for a binding outside the slots of the contract, a binding number below zero, a block without bytes or larger than the device takes, a storage buffer without bytes or with elements of part of a word, more storage buffers in a stage than the device reads, a multisampled texture slot that the device or the contract does not take, two storage buffers at one slot, or two other bindings of one kind and one stage at one slot, and returns what a device keeps of the slots.
    [[nodiscard]] static Description check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities);

  private:
    [[nodiscard]] static Description describe(const Device::ProgramDesc& desc) noexcept;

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
