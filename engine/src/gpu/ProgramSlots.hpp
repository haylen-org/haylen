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

// The check of the code of a program and of the slots that it binds its uniform blocks, storage buffers, storage images, textures and samplers at, which every device runs the same way before it reads them. The code comes in the form of the language of the device, each binding names a slot of the contract and a binding number at zero or above, a block holds bytes and at least one stage reads it, a storage buffer holds bytes or an array of whole words and each stage reads at most the storage buffers of the device, a texture slot of cube arrays needs a device with them, a multisampled texture slot is flat and reads no filtered floats on a device with multisampled textures, a pair of a texture and a sampler names slots of the program, no two uniform blocks or storage buffers of the program share a slot, and no two textures or samplers of one stage share a slot. The binding numbers that the code of a graphics API takes and the sets that its bindings lie in are checks of their own, which the device of that API runs.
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

    // The type and the format of a storage image slot of a compute program.
    struct StorageImage {
        Device::TextureType type = Device::TextureType::Flat;
        Device::PixelFormat format = Device::PixelFormat::Rgba8;
    };

    // What a device keeps of the slots of a program to check the draws and dispatches that read them: whether it is a compute program, the slots of its uniform blocks with the bytes of each, the slots of its storage buffers with the fewest bytes that each reads and those it writes, the slots of its storage images with what each takes, the texture and sampler slots of each stage, and the texture slots of its stream frames with the texture slots of their chroma and the slots of their conversion blocks, which the device binds itself and which the blocks and textures of the bindings leave out.
    struct Description {
        bool compute = false;
        int views = 1;
        std::uint32_t blocks = 0;
        std::array<std::uint32_t, Device::kMaxBlocks> blockSizes{};
        std::uint32_t storageBuffers = 0;
        std::array<std::uint32_t, Device::kMaxStorageBuffers> storageMinimums{};
        std::uint32_t writableStorage = 0;
        std::uint32_t storageImages = 0;
        std::array<StorageImage, Device::kMaxStorageImages> storageImageSlots{};
        std::array<Texture, Device::kMaxTextures * 2> textures{};
        std::uint8_t textureCount = 0;
        std::array<Sampler, Device::kMaxSamplers * 2> samplers{};
        std::uint8_t samplerCount = 0;
        std::uint32_t frameTextures = 0;
        std::uint32_t chromaTextures = 0;
        std::uint32_t conversionBlocks = 0;

        // Whether the draws of the program read a storage buffer, a texture or a sampler of the bindings.
        [[nodiscard]] bool readsResources() const noexcept {
            return storageBuffers != 0 || storageImages != 0 || textureCount != 0 || samplerCount != 0;
        }
    };

    // The binding numbers that the code of a graphics API gives one kind of binding, from `first` to the one before `end`.
    struct Range {
        int first = 0;
        int end = std::numeric_limits<int>::max();
    };

    // The binding numbers of each kind of binding that the code of a graphics API takes, and whether two bindings of one kind and one stage need numbers of their own. The storage buffers that a compute stage writes take the numbers of `writableStorageBuffers` where the code gives them registers of another kind than the ones it reads, as HLSL does, and of `storageBuffers` otherwise. Where they share their kind of register with the storage images, as the `u` registers of HLSL, no storage image of a program takes the number of such a buffer.
    struct Registers {
        Range blocks{};
        Range storageBuffers{};
        std::optional<Range> writableStorageBuffers{};
        Range storageImages{};
        Range textures{};
        Range samplers{};
        bool distinct = false;
        bool sharedWrites = false;
    };

    // The descriptor set or bind group of the uniform blocks of a program and the one of its storage buffers, textures and samplers, none where it has no binding of that kind.
    struct Sets {
        std::optional<int> uniforms;
        std::optional<int> resources;
    };

    ProgramSlots() = delete;

    // The bytes of the conversion block of a stream frame, the three rows of four floats and the count of its planes, without and with the padding of the languages that round a block up to whole rows.
    static constexpr std::uint32_t kConversionSize = 52;
    static constexpr std::uint32_t kPaddedConversionSize = 64;

    // Throws `ContractError` of the rule `Program` for a compute program that `checkCompute` refuses, stream frames that `checkFrames` refuses, storage images of a render program, a program of other views than one, or than `Device::kMultiviewViews` for a render program on a device with `Capabilities::multiview`, a program of several views that `readsFace` on a device without `Capabilities::multiviewFaces`, a binding of a stage that the kind of the program lacks, a writable storage buffer of a render program, for code that is not in the form of the language, which is SPIR-V words, the bytes of DXIL or of the shader tool of a port or text, for GLSL without the name of a block, for a binding outside the slots of the contract, a binding number below zero, a block without bytes or larger than the device takes, a storage buffer without bytes or with elements of part of a word, more storage buffers in a stage than the device reads, a texture slot of cube arrays on a device without them, a multisampled texture slot that the device or the contract does not take, a pair of a texture and a sampler that names a slot the program lacks, two storage buffers at one slot, or two other bindings of one kind and one stage at one slot, and returns what a device keeps of the slots. A device that runs no language checks no code.
    [[nodiscard]] static Description check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Language language);

    // Whether a fragment stage reads which face of a triangle it shades. The one device of passes of two views that refuses such a stage runs DXIL, whose code holds the names of the inputs that the stage declares, so the code of every other language answers false.
    [[nodiscard]] static bool readsFace(const Device::StageCode& fragment, Language language) noexcept;

    // Throws `ContractError` of the rule `Program` for a binding number outside the range of its kind, and for two bindings of one kind and one stage at one number where the registers are distinct.
    static void checkRegisters(const Device::ProgramDesc& desc, const Registers& registers);

    // Throws `ContractError` of the rule `Program` for uniform blocks in several sets, resources in several sets or blocks and resources in one set, and returns the sets.
    [[nodiscard]] static Sets findSets(const Device::ProgramDesc& desc);

    // Throws `ContractError` of the rule `Program` for a binding outside the set of its kind.
    static void checkSets(const Device::ProgramDesc& desc, const Sets& sets);

  private:
    [[nodiscard]] static Description describe(const Device::ProgramDesc& desc) noexcept;

    static void checkCode(const Device::ProgramDesc& desc, Language language);

    // Throws `ContractError` of the rule `Program` for a compute program on a device without compute, with the code of another stage or vertex inputs, a workgroup of a size that the device does not run, more storage images than the device binds, or a storage image at a slot outside the contract, at a binding number below zero, of a cube type, of a format that the device does not write or readable on a device without `Capabilities::readableStorageImages` or in another format than `R32Float`.
    static void checkCompute(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities);
    static void checkPairs(const Device::ProgramDesc& desc);

    // Throws `ContractError` of the rule `Program` for a stream frame of a compute program, at a texture slot that its stage lacks or that is no flat slot of filtered floats, with planes in SPIR-V or WGSL, which read a frame at one slot, or without them in the other languages but the one of a port, whose shader tool chooses, and none, which runs no code, with a chroma that is no flat slot of filtered floats of its stage or that is the slot of its texture, with a conversion block that its stage does not read or of another size than its rows and the count of its planes, and for two frames at one slot.
    static void checkFrames(const Device::ProgramDesc& desc, Language language);

    // Whether a texture of the stage at the slot is a flat slot of one sample of filtered floats.
    [[nodiscard]] static bool readsFilteredFloats(const Device::ProgramDesc& desc, Device::Stage stage, int slot) noexcept;

    template <typename Binding> static void checkRange(std::span<const Binding> bindings, const Range& range) {
        for (const Binding& binding : bindings) {
            if (binding.binding < range.first || binding.binding >= range.end) {
                throw ContractError(ContractError::Rule::Program);
            }
        }
    }

    static void checkStorageRanges(std::span<const Device::StorageBinding> storageBuffers, const Registers& registers);
    [[nodiscard]] static bool shareWriteNumbers(const Device::ProgramDesc& desc) noexcept;

    // Whether two bindings of one kind lie in a stage that both reach, which a uniform block does in every stage of its set.
    [[nodiscard]] static bool shareStage(const Device::BlockBinding& binding, const Device::BlockBinding& other) noexcept {
        return (binding.stages.vertex && other.stages.vertex) || (binding.stages.fragment && other.stages.fragment) || (binding.stages.compute && other.stages.compute);
    }
    [[nodiscard]] static bool shareStage(const Device::StorageImageBinding&, const Device::StorageImageBinding&) noexcept {
        return true;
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
