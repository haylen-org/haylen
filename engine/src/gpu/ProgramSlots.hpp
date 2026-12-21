#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The check of the code of a program and of the slots that it binds its uniform blocks, storage buffers, textures and samplers at, which every device runs the same way before it reads them. The code comes in the form of the language of the device, each binding names a slot of the contract and a binding number at zero or above, a block holds bytes and at least one stage reads it, a storage buffer holds bytes or an array of whole words and each stage reads at most the storage buffers of the device, a texture slot of cube arrays needs a device with them, a multisampled texture slot is flat and reads no filtered floats on a device with multisampled textures, a pair of a texture and a sampler names slots of the program, no two uniform blocks or storage buffers of the program share a slot, and no two textures or samplers of one stage share a slot. The binding numbers that the code of a graphics API takes and the sets that its bindings lie in are checks of their own, which the device of that API runs.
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

    // The binding numbers that the code of a graphics API gives one kind of binding, from `first` to the one before `end`.
    struct Range {
        int first = 0;
        int end = std::numeric_limits<int>::max();
    };

    // The binding numbers of each kind of binding that the code of a graphics API takes, and whether two bindings of one kind and one stage need numbers of their own.
    struct Registers {
        Range blocks{};
        Range storageBuffers{};
        Range textures{};
        Range samplers{};
        bool distinct = false;
    };

    // The descriptor set or bind group of the uniform blocks of a program and the one of its storage buffers, textures and samplers, none where it has no binding of that kind.
    struct Sets {
        std::optional<int> uniforms;
        std::optional<int> resources;
    };

    ProgramSlots() = delete;

    // Throws `ContractError` of the rule `Program` for code that is not in the form of the language, which is SPIR-V words, the bytes of the shader tool of a port or text, for GLSL without the name of a block, for a binding outside the slots of the contract, a binding number below zero, a block without bytes or larger than the device takes, a storage buffer without bytes or with elements of part of a word, more storage buffers in a stage than the device reads, a texture slot of cube arrays on a device without them, a multisampled texture slot that the device or the contract does not take, a pair of a texture and a sampler that names a slot the program lacks, two storage buffers at one slot, or two other bindings of one kind and one stage at one slot, and returns what a device keeps of the slots. A device that runs no language checks no code.
    [[nodiscard]] static Description check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Device::Language language);

    // Throws `ContractError` of the rule `Program` for a binding number outside the range of its kind, and for two bindings of one kind and one stage at one number where the registers are distinct.
    static void checkRegisters(const Device::ProgramDesc& desc, const Registers& registers);

    // Throws `ContractError` of the rule `Program` for uniform blocks in several sets, resources in several sets or blocks and resources in one set, and returns the sets.
    [[nodiscard]] static Sets findSets(const Device::ProgramDesc& desc);

    // Throws `ContractError` of the rule `Program` for a binding outside the set of its kind.
    static void checkSets(const Device::ProgramDesc& desc, const Sets& sets);

  private:
    [[nodiscard]] static Description describe(const Device::ProgramDesc& desc) noexcept;

    static void checkCode(const Device::ProgramDesc& desc, Device::Language language);
    static void checkPairs(const Device::ProgramDesc& desc);

    template <typename Binding> static void checkRange(std::span<const Binding> bindings, const Range& range) {
        for (const Binding& binding : bindings) {
            if (binding.binding < range.first || binding.binding >= range.end) {
                throw ContractError(ContractError::Rule::Program);
            }
        }
    }

    // Whether two bindings of one kind lie in a stage that both reach, which a uniform block does in every stage of its set.
    [[nodiscard]] static bool shareStage(const Device::BlockBinding& binding, const Device::BlockBinding& other) noexcept {
        return (binding.stages.vertex && other.stages.vertex) || (binding.stages.fragment && other.stages.fragment);
    }
    template <typename Binding> [[nodiscard]] static bool shareStage(const Binding& binding, const Binding& other) noexcept {
        return binding.stage == other.stage;
    }

    template <typename Binding> [[nodiscard]] static bool shareNumbers(std::span<const Binding> bindings) noexcept {
        for (std::size_t index = 0; index < bindings.size(); ++index) {
            for (std::size_t other = index + 1; other < bindings.size(); ++other) {
                if (shareStage(bindings[index], bindings[other]) && bindings[index].binding == bindings[other].binding) {
                    return true;
                }
            }
        }

        return false;
    }

    // Folds the set of each binding into the one set of its kind, which every binding of that kind shares.
    template <typename Binding> static void findSet(std::span<const Binding> bindings, std::optional<int>& set) {
        for (const Binding& binding : bindings) {
            if (set && *set != binding.set) {
                throw ContractError(ContractError::Rule::Program);
            }

            set = binding.set;
        }
    }

    template <typename Binding> static void checkSet(std::span<const Binding> bindings, const std::optional<int>& set) {
        for (const Binding& binding : bindings) {
            if (set != binding.set) {
                throw ContractError(ContractError::Rule::Program);
            }
        }
    }

    template <typename Binding> [[nodiscard]] static bool holdSlotTwice(std::span<const Binding> bindings) noexcept {
        for (std::size_t index = 0; index < bindings.size(); ++index) {
            for (std::size_t other = index + 1; other < bindings.size(); ++other) {
                if (bindings[index].slot == bindings[other].slot) {
                    return true;
                }
            }
        }

        return false;
    }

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
