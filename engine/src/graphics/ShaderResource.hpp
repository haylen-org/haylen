#pragma once

#include <array>
#include <compare>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "graphics/ResourceGraveyard.hpp"
#include "graphics/ShaderLists.hpp"
#include "graphics/ShaderPackage.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::graphics {

// The contents of a shader package that the Haylen shader compiler writes: the reflections and interfaces that the programs share, each part of them read and checked once, whose names, like the names of the programs, are views into the index of `package`, which the resource holds for as long as it holds them, and every program with where its code lies for every shader language, the code that decodes on the queue of preparations the first time a program is asked for, and the GPU programs and pipelines made from it on the frame thread, which go to the device graveyard when the contents change or the last handle goes away.
struct ShaderResource {
    // A uniform block that the OpenGL languages find by its name.
    struct GlslBlock {
        int slot = 0;
        std::string_view name{};
    };

    // The binding number that a language gives a slot, and the descriptor set or bind group that holds it where the language has them.
    struct Binding {
        int slot = 0;
        int binding = 0;
        int set = 0;
    };

    // The bind slots of each kind of part, one bit for each slot.
    struct Slots {
        std::uint32_t blocks = 0;
        std::uint32_t storageBuffers = 0;
        std::uint32_t images = 0;
        std::uint32_t textures = 0;
        std::uint32_t samplers = 0;
    };

    // The entry points and the bindings of an interface of the package in one shader language, which the programs that share the interface share, and the slots that it binds, where the OpenGL languages bind a uniform block by its name.
    struct InterfaceInfo {
        std::string_view vertexEntry{};
        std::string_view vertexProfile{};
        std::string_view fragmentEntry{};
        std::string_view fragmentProfile{};
        std::string_view computeEntry{};
        std::string_view computeProfile{};
        std::vector<Binding> blockBindings{};
        std::vector<Binding> storageBindings{};
        std::vector<Binding> imageBindings{};
        std::vector<Binding> textureBindings{};
        std::vector<Binding> samplerBindings{};
        std::vector<GlslBlock> glslBlocks{};
        Slots slots{};
    };

    struct Block {
        std::string_view name{};
        gpu::Device::Stages stages{};
        int slot = 0;
        std::uint32_t size = 0;
    };

    // A storage buffer, which a compute program may write.
    struct StorageInfo {
        std::string_view name{};
        gpu::Device::Stage stage = gpu::Device::Stage::Vertex;
        int slot = 0;
        std::uint32_t size = 0;
        std::uint32_t stride = 0;
        bool writable = false;
    };

    // A storage image of a compute program, in a format that the GPU devices write or, for a format of integers or of signed normalized values, which no device of Haylen writes, none.
    struct ImageInfo {
        std::string_view name{};
        int slot = 0;
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        std::optional<gpu::Device::PixelFormat> format{};
        bool readable = false;
    };

    struct TextureInfo {
        std::string_view name{};
        gpu::Device::Stage stage = gpu::Device::Stage::Fragment;
        int slot = 0;
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        gpu::Device::SampleType sampleType = gpu::Device::SampleType::Float;
        bool multisampled = false;
    };

    struct SamplerInfo {
        std::string_view name{};
        gpu::Device::Stage stage = gpu::Device::Stage::Fragment;
        int slot = 0;
        gpu::Device::SamplerType type = gpu::Device::SamplerType::Filtering;
    };

    struct Pair {
        gpu::Device::Stage stage = gpu::Device::Stage::Fragment;
        int texture = 0;
        int sampler = 0;
        std::string_view name{};
    };

    struct Attribute {
        int location = 0;
        std::string_view name{};
    };

    // The reflection of the programs that share it: their vertex inputs, uniform blocks, storage buffers, storage images, textures, samplers, pairs, color outputs and the size of the workgroups of a compute program. Its lists are views into the lists of `Reflections`, which other reflections share.
    struct LayoutInfo {
        std::span<const Attribute> attributes{};
        std::span<const Block> blocks{};
        std::span<const StorageInfo> storageBuffers{};
        std::span<const ImageInfo> images{};
        std::span<const TextureInfo> textures{};
        std::span<const SamplerInfo> samplers{};
        std::span<const Pair> pairs{};
        std::span<const gpu::Device::FrameBinding> frames{};
        Slots slots{};
        std::uint32_t chromaTextures = 0;
        std::uint32_t conversionBlocks = 0;
        int outputs = 1;
        std::array<int, 3> workgroupSize{};

        // Whether a stage of a render program and the compute stage read anything of the reflection, which belongs to programs of one kind alone.
        bool render = false;
        bool compute = false;

        [[nodiscard]] const Attribute* findAttribute(std::string_view attribute) const noexcept;

        // Whether the device binds the texture or the block itself, as the chroma or the conversion of a stream frame, so no material or renderer binds it.
        [[nodiscard]] bool isChroma(int slot) const noexcept {
            return (chromaTextures & (1U << static_cast<unsigned>(slot))) != 0;
        }
        [[nodiscard]] bool isConversion(int slot) const noexcept {
            return (conversionBlocks & (1U << static_cast<unsigned>(slot))) != 0;
        }
    };

    // A binding of the shader library that a program declares by its name and slot: a uniform block with its size, a storage buffer with its size and stride, a texture with its type and sample type, or a sampler with its type.
    struct LibraryBinding {
        enum class Kind : std::uint8_t {
            Block,
            StorageBuffer,
            Texture,
            Sampler,
        };

        Kind kind = Kind::Block;
        std::string_view name{};
        int slot = 0;
        std::uint32_t size = 0;
        std::uint32_t stride = 0;
        int type = 0;
        int sampleType = 0;

        [[nodiscard]] friend auto operator<=>(const LibraryBinding&, const LibraryBinding&) = default;
    };

    // What a reflection takes from one of its lists: the slots of its items and whether a stage of a render program and the compute stage read them. A list of blocks also tells the slots of the blocks whose slot or size differs from the material block of their name, a list of pairs the slots of the textures and of the samplers that it pairs, and a list of frames the slots of their textures, of their chroma and of their conversion blocks.
    struct ListInfo {
        std::uint32_t slots = 0;
        std::uint32_t differing = 0;
        std::uint32_t samplers = 0;
        std::uint32_t chroma = 0;
        std::uint32_t conversions = 0;
        bool render = false;
        bool compute = false;

        void addStage(gpu::Device::Stage stage) noexcept {
            render = render || stage != gpu::Device::Stage::Compute;
            compute = compute || stage == gpu::Device::Stage::Compute;
        }
    };

    // Lists of one kind of part with what the reflections take from each one, by the numbers that the package gives them.
    template <typename Item> struct Lists {
        ShaderLists<Item> items{};
        std::vector<ListInfo> infos{};

        void finish(ListInfo info) {
            items.finish();
            infos.push_back(info);
        }
    };

    // The reflections and the interfaces of a package once they are checked, which never change, so a shader that reloads takes those of its new contents as they are.
    struct Reflections {
        Lists<Attribute> attributes{};
        Lists<Block> blocks{};
        Lists<StorageInfo> storageBuffers{};
        Lists<ImageInfo> images{};
        Lists<TextureInfo> textures{};
        Lists<SamplerInfo> samplers{};
        Lists<Pair> pairs{};
        Lists<gpu::Device::FrameBinding> frames{};
        std::vector<LayoutInfo> layouts{};
        std::vector<InterfaceInfo> interfaces{};
        // The place in `interfaces` of each interface of the package in each shader language, one row for each interface, or nothing in the languages that no code gives it.
        std::vector<std::array<std::optional<std::uint32_t>, ShaderPackage::kTargetCount + 1>> interfacePlaces{};
        // The bindings of the shader library that the programs declare, once each and in order, which tell the version of the library that the package was compiled with.
        std::vector<LibraryBinding> library{};

        [[nodiscard]] const InterfaceInfo& getInterface(const ShaderPackage::Code& code) const {
            return interfaces[interfacePlaces[code.interfaceIndex][static_cast<std::size_t>(getLanguage(code.target))].value()];
        }
    };

    // One program of the package: the program of the source it is a variant of, the features of its key, its number among the programs of the package and its code for each shader language it was compiled for, which the package holds.
    struct ProgramInfo {
        std::string_view program{};
        std::uint64_t key = 0;
        std::uint32_t number = 0;
        std::uint8_t requirements = 0;
        bool compute = false;
        std::span<const ShaderPackage::Code> codes{};

        // The code of the program in a language, or nothing for a language that the program has no code of.
        [[nodiscard]] const ShaderPackage::Code* findCode(gpu::Language language) const noexcept;
    };

    [[nodiscard]] static bool isEngineBlock(std::string_view block) noexcept;
    [[nodiscard]] static bool isEngineTexture(std::string_view texture) noexcept;

    // The uniform blocks and textures of the shader library, which the engine fills itself and materials never list: every block and texture whose name starts with the prefix, and the textures of the sprites of 2D.
    static constexpr std::string_view kEnginePrefix = "haylen_";
    static constexpr std::array<std::string_view, 8> kEngineTextures{"sprite_texture", "sprite_texture_1", "sprite_texture_2", "sprite_texture_3", "sprite_texture_4", "sprite_texture_5", "sprite_texture_6", "sprite_texture_7"};

    std::string name;
    std::vector<Shader::Block> blocks;
    std::vector<Shader::Uniform> uniforms;
    std::vector<Shader::TextureSlot> textures;
    std::vector<std::string> storageBuffers;
    std::vector<std::string> readUniforms;
    std::vector<Shader::Property> properties;
    // The values that the uniforms have until a material sets them, and zeros for the others.
    ShaderValues defaults;
    // Hashes the names of programs as views, so the frame thread finds a program by its name without building a string of it.
    struct NameHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }
    };

    std::shared_ptr<const ShaderPackage> package;
    std::shared_ptr<const Reflections> reflections;
    std::unordered_map<std::string_view, ProgramInfo, NameHash, std::equal_to<>> programs;
    // The bits of the features of `@constant`, which the key of a program sets as the values of its specialization constants.
    std::uint64_t constantFeatures = 0;
    std::uint32_t version = 1;

    // The decoded sources of the stages of a program, which keep the chunks that hold them.
    struct ProgramCode {
        ShaderPackage::SourceBytes vertex{};
        ShaderPackage::SourceBytes fragment{};
        ShaderPackage::SourceBytes compute{};
    };

    // How a decode on the queue of preparations ended: whether it finished, the code it hands to the frame thread and the failure, which `getProgram` throws.
    struct Outcome {
        std::mutex mutex;
        std::condition_variable finished;
        bool done = false;
        ProgramCode code;
        std::exception_ptr failure;
    };

    // A decode of the code of a program for a language on the queue of preparations, and what the device prepares from the code since `prepare` handed it over.
    struct Decode {
        gpu::Language language = gpu::Language::None;
        core::TaskHandle task{};
        std::shared_ptr<Outcome> outcome{};
        std::optional<gpu::Device::Preparation> preparation{};
    };

    // A pipeline that a renderer made from the programs, with the rounds of `agePipelines` that passed since a draw last asked for it.
    struct KeptPipeline {
        GpuObject<gpu::Device::Pipeline> pipeline;
        std::uint8_t idleRounds = 0;
    };

    // The decodes that the programs asked for, by program, which `getProgram` waits for and lets go of with their code once it made the program.
    std::unordered_map<std::string, Decode, NameHash, std::equal_to<>> decodes;
    std::unordered_map<std::string, Shader::Program, NameHash, std::equal_to<>> compiled;
    std::unordered_map<std::uint64_t, KeptPipeline> pipelines;
    std::weak_ptr<ResourceGraveyard> graveyard;

    // The rounds without a draw after which a pipeline is idle, the second of which began and ended without one.
    static constexpr std::uint8_t kIdleRounds = 2;

    ShaderResource() = default;
    ShaderResource(const ShaderResource&) = delete;
    ShaderResource& operator=(const ShaderResource&) = delete;

    // Reads and checks the index of a package against itself and the binding limits of every GPU device. Throws `ShaderPackageError` with the rule it breaks.
    void read(std::shared_ptr<const ShaderPackage> read);

    // Returns the GPU program, creating it on first use from the code that its decode on the queue of preparations gave, which it waits for without decoding on the frame thread, except on a platform without threads besides the frame thread, where the wait runs the decode. Throws `std::invalid_argument` when the package has no such program or no code of it for the language of the device, and `std::runtime_error` when the device rejects it.
    [[nodiscard]] const Shader::Program& getProgram(gpu::Device& device, core::SerialQueue& preparations, std::string_view program);

    // Whether `getProgram` returns without waiting for a decode or for a stage that the device prepares, both of which this starts when nothing did. A program whose code does not decode answers `true`, so making it throws why. Throws what `checkProgram` throws.
    [[nodiscard]] bool isProgramReady(gpu::Device& device, core::SerialQueue& preparations, std::string_view program);

    // Throws `std::runtime_error` for a program that needs what the device lacks, and `std::invalid_argument` for one that the package lacks, that has no code for the language of the device or that writes a storage image in a format that no texture holds.
    void checkProgram(const gpu::Device& device, std::string_view program) const;
    [[nodiscard]] const ProgramInfo& getInfo(std::string_view program) const;
    // The program, with its name, that is the variant of a program of the source with exactly the features in any order, or nothing when the package has none.
    [[nodiscard]] const std::pair<const std::string_view, ProgramInfo>* findVariant(std::string_view program, std::span<const std::string_view> features) const noexcept;
    // Throws `std::runtime_error` with a sentence for a program that requires what the device lacks, the subgroup functions or the view index of a pass of two views.
    void checkRequirements(const ProgramInfo& program, const gpu::Device& device, std::string_view label) const;
    [[nodiscard]] static bool hasRequirements(const ProgramInfo& program, const gpu::Device::Capabilities& capabilities) noexcept;
    // Whether the device draws the views of the program with what its fragment stage reads.
    [[nodiscard]] static bool drawsViews(const gpu::Device::ProgramDesc& desc, const gpu::Device& device) noexcept;

    // The reflection of a program on a device: the one of the code of its language, or for the device of the headless platform, which runs no language, the one of a code whose language reads storage buffers exactly when the device does. Throws `std::invalid_argument` when the package has no such code.
    [[nodiscard]] const LayoutInfo& getLayout(std::string_view program, const gpu::Device& device) const;

    // The bindings of the shader library that the reflection of a program on a device declares, by the same choice of code as `getLayout`. Throws `std::invalid_argument` when the package has no such code.
    [[nodiscard]] std::vector<LibraryBinding> getLibrary(std::string_view program, const gpu::Device& device) const;

    // Starts decoding the code of a program for the language of the device on the queue of preparations, once, and returns the decode. Throws `std::invalid_argument` for a program the package lacks.
    const Decode& request(gpu::Device& device, core::SerialQueue& preparations, std::string_view program);

    // Throws why the code of a program did not decode. A decode that found no memory leaves with it, so the next call that asks for the program decodes again, while damaged code stays refused.
    [[noreturn]] void throwFailure(std::string_view program, const std::exception_ptr& failure);

    // Hands a program whose code decoded for the language of the device to the device to prepare, once, so making it later waits less.
    void prepare(gpu::Device& device, core::SerialQueue& preparations, std::string_view program);

    // Makes every GPU program again on the device that replaces a lost one, under the handle it had, from code that decodes again, and adds the ids of their handles to the restored ones.
    void restore(gpu::Device& device, core::SerialQueue& preparations, std::unordered_set<std::uint64_t>& restored);

    // Counts one more round without a draw for every pipeline, and hands those that no draw asked for in as many rounds to the graveyard, by default those that no draw asked for since the round before the last one. A draw that asks for one later makes it again from its program, which stays.
    void agePipelines() noexcept;
    void releaseIdlePipelines(std::uint8_t rounds = kIdleRounds) noexcept;

    // Hands the GPU programs and pipelines to the graveyard, so the next draws create them again from code that decodes again.
    void release() noexcept;

    // The shader language of a target of a package, which the targets number from the first language after `None`.
    [[nodiscard]] static gpu::Language getLanguage(std::uint8_t target) noexcept;

    // The target of a package for a shader language, or nothing for the language of a device that runs none.
    [[nodiscard]] static std::optional<std::uint8_t> findTarget(gpu::Language language) noexcept;

  private:
    // The descriptions of a program for a device point into these, which live as long as the call that makes the program.
    struct Described {
        gpu::Device::ProgramDesc desc;
        std::vector<gpu::Device::Attribute> attributes;
        std::vector<gpu::Device::BlockBinding> blocks;
        std::vector<gpu::Device::StorageBinding> storageBuffers;
        std::vector<gpu::Device::StorageImageBinding> storageImages;
        std::vector<gpu::Device::TextureBinding> textures;
        std::vector<gpu::Device::SamplerBinding> samplers;
        std::vector<gpu::Device::TexturePair> pairs;
    };

    // Whether the code of the language comes as bytes, such as a SPIR-V module, rather than as source text.
    [[nodiscard]] static bool isBinary(gpu::Language language) noexcept;
    [[nodiscard]] static bool isGlsl(gpu::Language language) noexcept;
    [[nodiscard]] static gpu::Device::Stage readStage(std::uint8_t value);
    [[nodiscard]] static gpu::Device::Stages readStages(std::uint8_t bits);
    [[nodiscard]] static int readSlot(int value, std::size_t limit);
    [[nodiscard]] static std::uint32_t readBlockSize(std::uint32_t value);
    [[nodiscard]] static gpu::Device::TextureType readTextureType(std::uint8_t value);
    [[nodiscard]] static gpu::Device::TextureType readImageType(std::uint8_t value);
    [[nodiscard]] static std::optional<gpu::Device::PixelFormat> readImageFormat(std::uint8_t value) noexcept;
    [[nodiscard]] static gpu::Device::SampleType readSampleType(std::uint8_t value);
    [[nodiscard]] static gpu::Device::SamplerType readSamplerType(std::uint8_t value);
    [[nodiscard]] static Binding findBinding(const std::vector<Binding>& bindings, int slot) noexcept;
    static void addSlot(ListInfo& info, int slot);
    static void readAttributes(const ShaderPackage::Parts& parts, Reflections& made);
    void readBlocks(const ShaderPackage::Parts& parts, Reflections& made) const;
    static void readStorageBuffers(const ShaderPackage::Parts& parts, Reflections& made);
    static void readImages(const ShaderPackage::Parts& parts, Reflections& made);
    static void readTextures(const ShaderPackage::Parts& parts, Reflections& made);
    static void readSamplers(const ShaderPackage::Parts& parts, Reflections& made);
    static void readPairs(const ShaderPackage::Parts& parts, Reflections& made);
    static void readFrames(const ShaderPackage::Parts& parts, Reflections& made);
    [[nodiscard]] static LayoutInfo readLayout(const ShaderPackage::Reflection& reflection, const Reflections& made);
    [[nodiscard]] static std::vector<Binding> readBindings(const std::vector<ShaderPackage::Binding>& entries, gpu::Language language, std::uint32_t& slots);
    [[nodiscard]] static InterfaceInfo readInterface(const ShaderPackage::Interface& described, gpu::Language language);
    static void checkInterface(const InterfaceInfo& info, const LayoutInfo& layout, gpu::Language language);
    [[nodiscard]] static ProgramInfo readProgram(const ShaderPackage& read, const ShaderPackage::Program& program, Reflections& made);
    [[nodiscard]] static const ShaderPackage::Code* findCode(const ProgramInfo& program, const gpu::Device& device) noexcept;
    [[nodiscard]] const ShaderPackage::Code& getCode(std::string_view program, const gpu::Device& device) const;
    void readMaterialBlocks(const ShaderPackage::Parts& parts);
    void readUsedUniforms(const ShaderPackage::Parts& parts);
    void readRendererBuffers(const ShaderPackage::Parts& parts);
    [[nodiscard]] std::shared_ptr<Reflections> readReflections(const ShaderPackage& read);
    void readMaterialTextures(const LayoutInfo& layout);
    static void addLibraryBinding(const Block& block, std::vector<LibraryBinding>& library);
    static void addLibraryBinding(const StorageInfo& buffer, std::vector<LibraryBinding>& library);
    static void addLibraryBinding(const TextureInfo& texture, std::vector<LibraryBinding>& library);
    static void addLibraryBinding(const SamplerInfo& sampler, std::vector<LibraryBinding>& library);
    template <typename Item> static void addLibraryBindings(std::span<const Item> items, std::vector<LibraryBinding>& library);

    // Decodes the sources of the stages of a program, which checks that a SPIR-V module or the code of a port holds whole words.
    [[nodiscard]] static ProgramCode decode(const ShaderPackage& package, const ShaderPackage::Code& described, bool compute, gpu::Language language);
    static void wait(const Decode& decode);
    [[nodiscard]] static gpu::Device::StageCode describeStage(const ShaderPackage::SourceBytes& bytes, std::string_view entry, std::string_view profile, gpu::Language language);

    // Describes a program with its decoded code for a device, or for the device of the headless platform, which gives no code.
    void describe(const ProgramInfo& program, const ProgramCode& code, const gpu::Device& device, std::string_view label, Described& described) const;
};

} // namespace haylen::graphics
