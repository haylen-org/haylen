#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

// A shader package of the format that the Haylen shader compiler writes, with every count, offset and size of its bytes checked: it reads its header and its index by range from the reader of its file, with each reflection and interface once, and reads and decodes its chunks of code one at a time, the first time a source they hold is asked for, so it never holds the whole file. Every name of its items is a view into its decompressed index, which the package owns, so a name lives as long as the package, and whatever keeps a name longer copies it. The bytes of a package are hostile until they pass these checks. Every method may run on any thread.
class ShaderPackage final {
  public:
    static constexpr std::array<char, 8> kMagic{'h', 'a', 'y', 'l', 'e', 'n', 's', 'h'};
    static constexpr std::uint32_t kVersion = 10;
    static constexpr std::size_t kHeaderSize = 20;

    // The targets in the order the format numbers them, the last one written by the shader tool of a port.
    static constexpr std::array<std::string_view, 10> kTargetNames{"msl-macos", "msl-ios", "msl-ios-simulator", "hlsl5", "glsl430", "glsl300es", "glsl310es", "wgsl", "spirv", "port"};
    static constexpr std::size_t kMaxFeatures = 64;

    // The largest index and chunk a package declares, past which the reader refuses it before it allocates their bytes.
    static constexpr std::size_t kMaxIndexLength = std::size_t{64} << 20;
    static constexpr std::size_t kMaxChunkLength = std::size_t{64} << 20;

    struct Feature {
        std::string_view name{};
        std::vector<std::string_view> defines{};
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

    struct Block {
        std::string_view name{};
        std::uint8_t stage = 0;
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

    // The reflection of a program for a target, which the variants of a program and the targets share: its vertex inputs, uniform blocks, storage buffers, textures, samplers, pairs and color outputs.
    struct Layout {
        std::vector<Attribute> attributes{};
        std::vector<Block> blocks{};
        std::vector<StorageBuffer> storageBuffers{};
        std::vector<Texture> textures{};
        std::vector<Sampler> samplers{};
        std::vector<Pair> pairs{};
        int outputs = 0;
    };

    struct Stage {
        std::string_view entry{};
        std::string_view profile{};
    };

    // The entry points of a program for one target and the bindings of its slots, or for the GLSL targets the names of its uniform blocks.
    struct Interface {
        Stage vertex{};
        Stage fragment{};
        std::vector<Binding> blocks{};
        std::vector<Binding> storageBuffers{};
        std::vector<Binding> textures{};
        std::vector<Binding> samplers{};
        std::vector<std::pair<int, std::string_view>> blockNames{};
    };

    // The code of a program for one target: the sources of its stages, its reflection and its interface.
    struct Code {
        std::uint8_t target = 0;
        std::size_t vertex = 0;
        std::size_t fragment = 0;
        std::size_t layout = 0;
        std::size_t interface = 0;
    };

    struct Program {
        std::string_view name{};
        std::string_view program{};
        std::uint64_t key = 0;
        std::vector<Code> codes{};
    };

    struct Chunk {
        std::uint32_t offset = 0;
        std::uint32_t size = 0;
        std::uint32_t length = 0;
    };

    struct Source {
        std::uint8_t target = 0;
        std::uint32_t chunk = 0;
        std::uint32_t offset = 0;
        std::uint32_t size = 0;
        std::uint32_t librarySize = 0;
    };

    // The decoded bytes of a source, which live as long as the package: its code and the Metal library that follows it, empty for a source without one.
    struct SourceBytes {
        std::span<const std::byte> code;
        std::span<const std::byte> library;
    };

    // Reads the header and the index of a package through the reader of its file, which the package keeps to read its chunks, and checks them against themselves. Throws `ShaderPackageError`.
    [[nodiscard]] static std::shared_ptr<const ShaderPackage> open(std::unique_ptr<io::PackageReader> file);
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
    [[nodiscard]] const std::vector<std::uint8_t>& getTargets() const noexcept {
        return targets;
    }
    [[nodiscard]] const std::vector<Layout>& getLayouts() const noexcept {
        return layouts;
    }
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

    // Reads and decodes the chunk of the source the first time one of its sources is asked for. Throws `ShaderPackageError` for a chunk that does not decompress to the size it declares.
    [[nodiscard]] SourceBytes getSource(std::size_t index) const;

    // The number of chunks decoded so far.
    [[nodiscard]] std::size_t getDecodedChunkCount() const;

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

    ShaderPackage() = default;

    [[nodiscard]] static std::vector<std::byte> decompress(std::span<const std::uint8_t> packed, std::size_t length, std::size_t limit);
    [[nodiscard]] std::vector<std::uint8_t> readRange(std::uint64_t offset, std::size_t size) const;
    [[nodiscard]] static std::vector<Binding> readBindings(Cursor& index);
    [[nodiscard]] static std::vector<Member> readMembers(Cursor& index);
    [[nodiscard]] static Layout readLayout(Cursor& index);
    [[nodiscard]] static Interface readInterface(Cursor& index);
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
    std::vector<std::uint8_t> targets;
    std::vector<Chunk> chunks;
    std::vector<Source> sources;
    std::vector<Layout> layouts;
    std::vector<Interface> interfaces;
    std::vector<Program> programs;

    mutable std::mutex decoding;
    mutable std::vector<std::shared_ptr<const std::vector<std::byte>>> decoded;
};

} // namespace haylen::graphics
