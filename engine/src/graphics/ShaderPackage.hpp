#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "graphics/ShaderLists.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

// A shader package of the format that the Haylen shader compiler writes, with every count, offset and size of its bytes checked: it reads its header and its index by range from the reader of its file, with each reflection, each part that the reflections share and each interface once, and reads and decodes its chunks of code one at a time, when a source they hold is asked for, and keeps the ones used last within `kMaxKeptBytes` and the dictionaries they decompress with until `letGo`, so it never holds the whole file. Every name of its items is a view into its decompressed index, which the package owns, so a name lives as long as the package, and whatever keeps a name longer copies it. The bytes of a package are hostile until they pass these checks. Every method may run on any thread.
class ShaderPackage final {
  public:
    static constexpr std::array<char, 8> kMagic{'h', 'a', 'y', 'l', 'e', 'n', 's', 'h'};
    static constexpr std::uint32_t kVersion = 18;
    static constexpr std::size_t kHeaderSize = 20;

    // The count of the targets that the format numbers, `msl-macos`, `msl-ios`, `msl-ios-simulator`, `hlsl5`, `dxil`, `glsl430`, `glsl300es`, `glsl310es`, `wgsl`, `spirv` and `port`, the last one written by the shader tool of a port.
    static constexpr std::size_t kTargetCount = 11;
    static constexpr std::size_t kMaxFeatures = 64;

    // The bytes of the decoded chunks that a package keeps once nothing else holds them, room for the chunks of a few programs, so programs made one after the other share them.
    static constexpr std::size_t kMaxKeptBytes = std::size_t{8} * 1024 * 1024;

    // The numbers of the stages and of the kinds of programs, a render program of a vertex and a fragment stage or a compute program of a compute stage.
    static constexpr std::uint8_t kVertexStage = 0;
    static constexpr std::uint8_t kFragmentStage = 1;
    static constexpr std::uint8_t kComputeStage = 2;
    static constexpr std::uint8_t kRenderKind = 0;
    static constexpr std::uint8_t kComputeKind = 1;

    // The bits of the stages that read a uniform block, and of the requirements of a program, the subgroup functions, the view index of a pass of two views and the colors of the pass that a fragment stage reads.
    static constexpr std::uint8_t kVertexStageBit = 1;
    static constexpr std::uint8_t kFragmentStageBit = 2;
    static constexpr std::uint8_t kComputeStageBit = 4;
    static constexpr std::uint8_t kSubgroupsRequirement = 1;
    static constexpr std::uint8_t kMultiviewRequirement = 2;
    static constexpr std::uint8_t kTileReadRequirement = 4;

    // The highest numbers of how a stage uses a storage buffer or a storage image, read, write and read and write, and of the formats of storage images.
    static constexpr std::uint8_t kMaxAccess = 2;
    static constexpr std::uint8_t kMaxImageFormat = 12;

    // The numbers of the sample types of a tile input, floats and signed and unsigned integers.
    static constexpr std::uint8_t kFloatSamples = 0;
    static constexpr std::uint8_t kSignedSamples = 3;
    static constexpr std::uint8_t kUnsignedSamples = 4;

    // The largest index, dictionary and chunk a package declares, past which the reader refuses it before it allocates their bytes.
    static constexpr std::size_t kMaxIndexLength = std::size_t{64} << 20;
    static constexpr std::size_t kMaxDictionaryLength = std::size_t{8} << 20;
    static constexpr std::size_t kMaxChunkLength = std::size_t{64} << 20;

    // A feature of the variants, with the defines it compiles with, or with the boolean constant of a feature of `@constant`, which the code of the targets that specialize constants keeps at the id of the place of the feature.
    struct Feature {
        std::string_view name{};
        std::vector<std::string_view> defines{};
        std::string_view constant{};
    };

    // What the source says about a member of a uniform block or a texture for the inspectors of materials, with the bits of its flags that the format gives a color and a range.
    struct Property {
        static constexpr std::uint8_t kColorFlag = 1;
        static constexpr std::uint8_t kRangeFlag = 2;

        std::string_view name{};
        bool color = false;
        bool ranged = false;
        float minimum = 0.0F;
        float maximum = 0.0F;
        std::vector<std::string_view> options{};
        std::string_view unit{};
        std::string_view group{};
    };

    struct Attribute {
        int location = 0;
        std::string_view name{};
        std::string_view type{};
    };

    // A member of a uniform block or a storage buffer, and whether its stage reads it once the compiler left out the code that changes no output of the stage.
    struct Member {
        std::string_view name{};
        std::string_view type{};
        std::uint32_t count = 1;
        std::uint32_t offset = 0;
        std::uint32_t stride = 0;
        bool read = false;
    };

    // A uniform block with the bits of the stages that read it, both stages of a render program where both declare it the same way.
    struct Block {
        std::string_view name{};
        std::uint8_t stages = 0;
        int slot = 0;
        std::uint32_t size = 0;
        std::vector<Member> members{};
    };

    struct StorageBuffer {
        std::string_view name{};
        std::uint8_t stage = 0;
        int slot = 0;
        std::uint32_t size = 0;
        std::uint32_t stride = 0;
        std::uint8_t access = 0;
        std::vector<Member> members{};
    };

    struct Texture {
        std::string_view name{};
        std::uint8_t stage = 0;
        int slot = 0;
        std::uint8_t type = 0;
        std::uint8_t sampleType = 0;
    };

    struct Sampler {
        std::string_view name{};
        std::uint8_t stage = 0;
        int slot = 0;
        std::uint8_t type = 0;
    };

    // A storage image of a compute stage, which the stage writes, or reads and writes.
    struct Image {
        std::string_view name{};
        std::uint8_t stage = 0;
        int slot = 0;
        std::uint8_t type = 0;
        std::uint8_t format = 0;
        std::uint8_t access = 0;
    };

    // A color attachment of the pass that the fragment stage reads at the pixel it draws, by the place of the attachment in the pass, whose sample type is one of floats or of integers, and whether the stage reads it sample by sample.
    struct TileInput {
        std::string_view name{};
        int slot = 0;
        int attachment = 0;
        std::uint8_t sampleType = 0;
        bool multisampled = false;
    };

    // A stream frame that a stage samples, by the slot of its texture, with the slots of the texture of its chroma and of its conversion block on the targets that read its planes apart, while SPIR-V reads a combined image sampler and WGSL an external texture at the slot of its texture.
    struct Frame {
        struct Planes {
            int chroma = 0;
            int conversion = 0;
        };

        std::string_view name{};
        std::uint8_t stage = 0;
        int texture = 0;
        std::optional<Planes> planes{};
    };

    struct Pair {
        std::uint8_t stage = 0;
        int texture = 0;
        int sampler = 0;
        std::string_view name{};
    };

    struct Binding {
        int slot = 0;
        int set = 0;
        int binding = 0;
    };

    // The reflection of a program for a target with its parts in place, as tools change and write it: its vertex inputs, uniform blocks, storage buffers, textures, samplers, storage images, tile inputs, stream frames, pairs, color outputs and the size of the workgroups of a compute program.
    struct Layout {
        std::vector<Attribute> attributes{};
        std::vector<Block> blocks{};
        std::vector<StorageBuffer> storageBuffers{};
        std::vector<Texture> textures{};
        std::vector<Sampler> samplers{};
        std::vector<Image> images{};
        std::vector<TileInput> tileInputs{};
        std::vector<Frame> frames{};
        std::vector<Pair> pairs{};
        int outputs = 0;
        std::array<std::uint16_t, 3> workgroupSize{};
    };

    // The parts that the reflections share, each distinct one once, since the variants of a program differ in few of them: the uniform blocks, the storage buffers and the lists of each kind of part, where the lists of blocks and of storage buffers hold the numbers of their items.
    struct Parts {
        std::vector<Block> blocks{};
        std::vector<StorageBuffer> storageBuffers{};
        ShaderLists<Attribute> attributeLists{};
        ShaderLists<std::uint32_t> blockLists{};
        ShaderLists<std::uint32_t> storageBufferLists{};
        ShaderLists<Texture> textureLists{};
        ShaderLists<Sampler> samplerLists{};
        ShaderLists<Image> imageLists{};
        ShaderLists<TileInput> tileInputLists{};
        ShaderLists<Frame> frameLists{};
        ShaderLists<Pair> pairLists{};
    };

    // The reflection of a program for a target, which the variants of a program and the targets share, as the package holds it: the numbers of its lists in `Parts`, its color outputs and the size of the workgroups of a compute program.
    struct Reflection {
        std::uint32_t attributes = 0;
        std::uint32_t blocks = 0;
        std::uint32_t storageBuffers = 0;
        std::uint32_t textures = 0;
        std::uint32_t samplers = 0;
        std::uint32_t images = 0;
        std::uint32_t tileInputs = 0;
        std::uint32_t frames = 0;
        std::uint32_t pairs = 0;
        int outputs = 0;
        std::array<std::uint16_t, 3> workgroupSize{};
    };

    struct Stage {
        std::string_view entry{};
        std::string_view profile{};
    };

    // The entry points of a program for one target, an empty entry for each stage that the program lacks, and the bindings of its slots, or for the GLSL targets the names of its uniform blocks.
    struct Interface {
        Stage vertex{};
        Stage fragment{};
        Stage compute{};
        std::vector<Binding> blocks{};
        std::vector<Binding> storageBuffers{};
        std::vector<Binding> textures{};
        std::vector<Binding> samplers{};
        std::vector<Binding> images{};
        std::vector<Binding> tileInputs{};
        std::vector<std::pair<int, std::string_view>> blockNames{};
    };

    // The code of a program for one target: the sources of its stages, the vertex and the fragment source of a render program or the compute source of a compute program, its reflection and its interface.
    struct Code {
        std::uint8_t target = 0;
        std::size_t vertex = 0;
        std::size_t fragment = 0;
        std::size_t compute = 0;
        std::size_t layout = 0;
        std::size_t interfaceIndex = 0;
    };

    // A program holds the code of the targets that run its kind and have its requirements, in the order of the targets of the package.
    struct Program {
        std::string_view name{};
        std::string_view program{};
        std::uint64_t key = 0;
        std::uint8_t kind = kRenderKind;
        std::uint8_t requirements = 0;
        std::vector<Code> codes{};
    };

    // Where a compressed part lies after the index, and its size before and after it decompresses.
    struct Part {
        std::uint32_t offset = 0;
        std::uint32_t size = 0;
        std::uint32_t length = 0;
    };

    // A chunk of code and the dictionary it compresses with, counted from 1, or 0 for a chunk without one.
    struct Chunk {
        Part part{};
        std::uint8_t dictionary = 0;
    };

    struct Source {
        std::uint8_t target = 0;
        std::uint32_t chunk = 0;
        std::uint32_t offset = 0;
        std::uint32_t size = 0;
        std::uint32_t librarySize = 0;
    };

    // The decoded bytes of a source: its code and the library that follows it, the Metal library of Metal code or the bytecode of HLSL, empty for a source without one, which live as long as `chunk`, the decoded chunk that holds them.
    struct SourceBytes {
        std::shared_ptr<const std::vector<std::byte>> chunk;
        std::span<const std::byte> code;
        std::span<const std::byte> library;
    };

    // Reads the header and the index of a package through the reader of its file, which the package keeps to read its chunks, and checks them against themselves. Throws `ShaderPackageError`.
    [[nodiscard]] static std::shared_ptr<const ShaderPackage> open(std::unique_ptr<io::PackageReader> file);
    // Reads a package with the code of one target, or of every target without one, into memory and lets go of its file. It never reads the code of another target, which a device that runs one shader language may lack. Throws `io::PackageReader::Waiting` while some of what it reads is still on its way, after it asked for all of it.
    [[nodiscard]] static std::shared_ptr<const ShaderPackage> load(io::PackageReader& file, std::optional<std::uint8_t> target);
    // Reads a package from bytes in memory, which it keeps.
    [[nodiscard]] static std::shared_ptr<const ShaderPackage> read(std::vector<std::uint8_t> bytes);

    [[nodiscard]] std::string_view getName() const noexcept {
        return name;
    }
    [[nodiscard]] const std::vector<Feature>& getFeatures() const noexcept {
        return features;
    }
    [[nodiscard]] const std::vector<Property>& getProperties() const noexcept {
        return properties;
    }
    // The bits of the features that the variants of the source take by its own lines, also of those that the build left out, with the attributes that its code reads while no variant takes them.
    [[nodiscard]] std::uint64_t getTaken() const noexcept {
        return taken;
    }
    // The features of 3D that the material graph of the package names, or nothing for a graph without the list and for any other source.
    [[nodiscard]] const std::optional<std::vector<std::string_view>>& getGraphFeatures() const noexcept {
        return graphFeatures;
    }
    [[nodiscard]] const std::vector<std::uint8_t>& getTargets() const noexcept {
        return targets;
    }
    [[nodiscard]] const Parts& getParts() const noexcept {
        return parts;
    }
    [[nodiscard]] const std::vector<Reflection>& getReflections() const noexcept {
        return reflections;
    }
    // A reflection with a copy of its parts, for the tools that change and write packages.
    [[nodiscard]] Layout getLayout(std::size_t index) const;
    [[nodiscard]] const std::vector<Interface>& getInterfaces() const noexcept {
        return interfaces;
    }
    [[nodiscard]] const std::vector<Program>& getPrograms() const noexcept {
        return programs;
    }
    [[nodiscard]] const std::vector<Source>& getSources() const noexcept {
        return sources;
    }
    [[nodiscard]] std::size_t getChunkCount() const noexcept {
        return chunks.size();
    }
    [[nodiscard]] const std::vector<Chunk>& getChunks() const noexcept {
        return chunks;
    }
    [[nodiscard]] const std::vector<Part>& getDictionaries() const noexcept {
        return dictionaries;
    }

    // Reads a chunk or a dictionary as the file holds it, still compressed, for the tools that copy it into another package.
    [[nodiscard]] std::vector<std::uint8_t> readPacked(const Part& part) const {
        return readRange(chunkArea + part.offset, part.size);
    }

    // Reads and decodes the chunk of the source the first time one of its sources is asked for. Throws `ShaderPackageError` for a chunk that does not decompress to the size it declares.
    [[nodiscard]] SourceBytes getSource(std::size_t index) const;

    // The number of chunks decoded so far, which counts a chunk again each time it decodes after the package let go of it.
    [[nodiscard]] std::size_t getDecodedChunkCount() const;

    // Reads and decodes the dictionary that the chunk of a source compresses with the first time it is asked for, and returns it, empty for a chunk without one. The package keeps it apart from the chunks, since every chunk of its target decompresses with it. Throws `ShaderPackageError` for a dictionary that does not decompress to the size it declares.
    [[nodiscard]] std::shared_ptr<const std::vector<std::byte>> getSourceDictionary(std::size_t index) const;

    // Lets go of every decoded chunk and dictionary, once the programs that need them were made, which decode again when a source asks for them.
    void letGo() const noexcept;

    // Bytes of the file that follow each other and that only the code of one target needs, or no target for those that several need, such as the header with the index.
    struct Range {
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
        std::optional<std::uint8_t> target{};
    };

    // The whole file as ranges in their order, so a package that travels in parts carries each target apart.
    [[nodiscard]] const std::vector<Range>& getRanges() const;

    // Whether the chunks of code of the target, or of every target without one, are still on their way, such as those of a file of the network, and starts bringing them. The chunks of a file whose bytes are always there never are.
    [[nodiscard]] bool isWaiting(std::optional<std::uint8_t> target = std::nullopt) const;

    // Reads the start of the code of the target, or of the chunks without one, which throws the reason when they could not come.
    void checkCode(std::optional<std::uint8_t> target = std::nullopt) const;

    // The names of the features that a key holds, in the order of the features.
    [[nodiscard]] std::vector<std::string_view> getFeatureNames(std::uint64_t key) const;

    ShaderPackage(const ShaderPackage&) = delete;
    ShaderPackage& operator=(const ShaderPackage&) = delete;

  private:
    // Reads the numbers and strings of the index, and throws `ShaderPackageError` for a read past its end.
    class Cursor final {
      public:
        explicit Cursor(std::span<const std::uint8_t> value) noexcept : bytes(value) {}

        [[nodiscard]] std::uint8_t readByte();
        [[nodiscard]] std::uint16_t readShort();
        [[nodiscard]] std::uint32_t readWord();
        [[nodiscard]] std::uint64_t readLong();
        [[nodiscard]] std::string_view readString();
        [[nodiscard]] std::span<const std::uint8_t> readBytes(std::size_t count);

        [[nodiscard]] bool isAtEnd() const noexcept {
            return position == bytes.size();
        }
        [[nodiscard]] std::size_t getRemaining() const noexcept {
            return bytes.size() - position;
        }

      private:
        std::span<const std::uint8_t> bytes;
        std::size_t position = 0;
    };

    // The fewest bytes that a member of a block takes in the index: its name and type as empty strings, its count, offset and stride and whether its stage reads it.
    static constexpr std::size_t kMemberSize = 17;
    // The fewest bytes of a uniform block and of a storage buffer, each with an empty name and no members, and of a list, its count alone.
    static constexpr std::size_t kBlockSize = 10;
    static constexpr std::size_t kStorageBufferSize = 15;
    static constexpr std::size_t kListSize = 1;
    // The bytes of a reflection, the numbers of its lists, its outputs and the size of its workgroups, and the fewest bytes of an interface, its counts, and of a program, its names as empty strings, its key, its kind, its requirements and the count of its codes.
    static constexpr std::size_t kReflectionSize = 43;
    static constexpr std::size_t kInterfaceSize = 8;
    static constexpr std::size_t kProgramSize = 15;

    // A chunk that the package keeps decoded.
    struct Decoded {
        const Part* part = nullptr;
        std::shared_ptr<const std::vector<std::byte>> bytes;
    };

    ShaderPackage() = default;

    [[nodiscard]] static std::vector<std::byte> decompress(std::span<const std::uint8_t> packed, std::size_t length, std::size_t limit, std::span<const std::byte> dictionary);
    [[nodiscard]] std::shared_ptr<const std::vector<std::byte>> decode(const Part& part, std::size_t limit, std::span<const std::byte> dictionary) const;
    [[nodiscard]] std::shared_ptr<const std::vector<std::byte>> findChunk(const Part& part) const;
    [[nodiscard]] std::shared_ptr<const std::vector<std::byte>> keepChunk(const Part& part, std::shared_ptr<const std::vector<std::byte>> bytes) const;
    [[nodiscard]] static Part readPart(Cursor& index, std::uint64_t area, std::size_t limit);
    [[nodiscard]] std::vector<std::uint8_t> readRange(std::uint64_t offset, std::size_t size) const;
    [[nodiscard]] std::vector<Range> findRanges(std::uint64_t fileSize) const;
    [[nodiscard]] static std::vector<std::uint8_t> readOrWait(io::PackageReader& file, std::uint64_t offset, std::size_t size);
    // Reads the header and the index of the package from its file.
    void readHead(io::PackageReader& file);
    [[nodiscard]] static std::vector<Binding> readBindings(Cursor& index);
    [[nodiscard]] static std::vector<Member> readMembers(Cursor& index);
    [[nodiscard]] static std::uint32_t readCount(Cursor& index, std::size_t entrySize);
    [[nodiscard]] static std::uint32_t readNumber(Cursor& index, std::size_t count);
    [[nodiscard]] static Block readBlock(Cursor& index);
    [[nodiscard]] static StorageBuffer readStorageBuffer(Cursor& index);
    [[nodiscard]] static Attribute readAttribute(Cursor& index);
    [[nodiscard]] static Texture readTexture(Cursor& index);
    [[nodiscard]] static Sampler readSampler(Cursor& index);
    [[nodiscard]] static Image readImage(Cursor& index);
    [[nodiscard]] static TileInput readTileInput(Cursor& index);
    [[nodiscard]] static Frame readFrame(Cursor& index);
    [[nodiscard]] static Pair readPair(Cursor& index);
    template <typename Item> [[nodiscard]] static ShaderLists<Item> readLists(Cursor& index, Item (*readItem)(Cursor& index));
    [[nodiscard]] static ShaderLists<std::uint32_t> readNumberLists(Cursor& index, std::size_t count);
    void readParts(Cursor& index);
    [[nodiscard]] Reflection readReflection(Cursor& index) const;
    [[nodiscard]] static Interface readInterface(Cursor& index);
    [[nodiscard]] static bool hasStagesOf(const Interface& described, std::uint8_t kind) noexcept;
    [[nodiscard]] static Property readProperty(Cursor& index);
    [[nodiscard]] Program readProgram(Cursor& index) const;
    [[nodiscard]] std::size_t readSource(Cursor& index, std::uint8_t target) const;
    void readIndex(std::uint64_t area);

    std::unique_ptr<io::PackageReader> reader;
    std::uint64_t chunkArea = 0;
    // The decompressed index, which every name of the package views, so the names live exactly as long as the package and no name is copied when it opens.
    std::vector<std::byte> indexBytes;
    std::string_view name;
    std::vector<Feature> features;
    std::vector<Property> properties;
    std::uint64_t taken = 0;
    std::optional<std::vector<std::string_view>> graphFeatures;
    std::vector<std::uint8_t> targets;
    std::vector<Part> dictionaries;
    std::vector<Chunk> chunks;
    std::vector<Source> sources;
    Parts parts;
    std::vector<Reflection> reflections;
    std::vector<Interface> interfaces;
    std::vector<Program> programs;

    // The decoded dictionaries by their place, empty for one that no chunk needed yet, and the decoded chunks used last, the last one at the end, with the bytes they hold together.
    mutable std::mutex decoding;
    mutable std::vector<std::shared_ptr<const std::vector<std::byte>>> decodedDictionaries;
    mutable std::vector<Decoded> decoded;
    mutable std::size_t decodedBytes = 0;
    mutable std::size_t decodedChunks = 0;

    // The ranges of the file, empty until something asks for them.
    mutable std::vector<Range> ranges;
};

} // namespace haylen::graphics
