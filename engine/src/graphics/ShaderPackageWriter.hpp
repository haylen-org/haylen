#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "graphics/ShaderPackage.hpp"

namespace haylen::graphics {

// Writes shader packages in the format that `ShaderPackage` reads and the Haylen shader compiler writes, the same bytes for the same contents, and keeps the programs of a package that a filter accepts, as the content tool does for the features of 3D of an app, decoding only the chunks that hold their code. It belongs to the writing side of the tools and the tests, which apps never link.
class ShaderPackageWriter final {
  public:
    // The number of the target `dxil`.
    static constexpr std::uint8_t kDxilTarget = 4;
    // The level of zstd of the index and the chunks, as the shader compiler writes them.
    static constexpr int kCompressionLevel = 19;
    // The chunks of a target compress with its dictionary while its sources hold at least this many times the bytes of the dictionary, since the dictionaries of the engine pay for their own bytes from four to seven times.
    static constexpr std::size_t kDictionaryShare = 10;

    // The code of a source, with the library that follows it in its chunk, the Metal library of Metal code or the bytecode of HLSL.
    struct Source {
        std::uint8_t target = 0;
        std::vector<std::byte> code{};
        std::vector<std::byte> library{};
    };

    // The number of sources that one chunk of a target holds at most, as the shader compiler writes them, twice as many for `dxil`, whose containers share the most with each other.
    [[nodiscard]] static constexpr std::size_t chunkSourcesOf(std::uint8_t target) noexcept {
        return target == kDxilTarget ? 32 : 16;
    }

    // Everything a package holds, with the code of every source decoded, whose programs name their layouts, interfaces and sources by their places in the lists. The names of its items are views, into the package that `keep` read, into literals or into `names`, which holds the names that the contents make themselves and keeps them in place as it grows.
    struct Contents {
        std::string name{};
        std::deque<std::string> names{};
        std::vector<ShaderPackage::Feature> features{};
        std::vector<ShaderPackage::Property> properties{};
        std::uint64_t taken = 0;
        std::optional<std::vector<std::string_view>> graphFeatures{};
        std::vector<std::uint8_t> targets{};
        std::vector<Source> sources{};
        std::vector<ShaderPackage::Layout> layouts{};
        std::vector<ShaderPackage::Interface> interfaces{};
        std::vector<ShaderPackage::Program> programs{};
        // The dictionary of each target, which its chunks compress with while it spans more than one chunk and its sources hold at least `kDictionaryShare` times the bytes of the dictionary.
        std::map<std::uint8_t, std::vector<std::byte>> dictionaries{};
    };

    ShaderPackageWriter() = delete;

    // Throws `std::invalid_argument` for contents that the format cannot hold, such as a program that names a source, a layout or an interface it lacks, or a count past what the format counts.
    [[nodiscard]] static std::vector<std::uint8_t> write(const Contents& contents);

    // The programs of a package that the filter accepts, with the sources, layouts and interfaces that they use in their order, which decodes only the chunks that hold those sources. Throws `std::invalid_argument` when the filter keeps no program.
    [[nodiscard]] static Contents keep(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts);

    // Writes a package again with the programs that the filter accepts and the code of some of its targets, or of every one without a list. A chunk whose every source stays goes over as it is, still compressed, with the dictionary of its target, so leaving out targets alone takes as long as a copy and never makes a package larger. Only what stays of the other chunks decodes and compresses again. Throws `std::invalid_argument` when no program stays.
    [[nodiscard]] static std::vector<std::uint8_t> strip(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts, const std::optional<std::vector<std::uint8_t>>& targets);

  private:
    class Bytes;
    class Digest;
    class Table;
    class LayoutTables;

    // The code of a package after its index: the dictionaries and then the chunks, each compressed, with the bytes that each one takes once it decompresses, the dictionary of each chunk, counted from 1, and the place of each source.
    struct Area {
        std::vector<std::vector<std::uint8_t>> packed{};
        std::vector<std::size_t> lengths{};
        std::size_t dictionaryCount = 0;
        std::vector<std::uint8_t> chunkDictionaries{};
        std::vector<ShaderPackage::Source> sources{};
    };

    // Joins the sources of partly kept chunks into chunks of their own and copies the whole ones between them, in the order of the sources.
    class ChunkCopier;

    [[nodiscard]] static Area pack(const std::vector<Source>& sources, const std::map<std::uint8_t, std::vector<std::byte>>& dictionaries);
    [[nodiscard]] static std::vector<std::uint8_t> assemble(const Contents& contents, const Area& area);

    // The contents of a package without its sources, with the programs that stay and what they use, and which of the sources they use.
    [[nodiscard]] static std::pair<Contents, std::vector<bool>> select(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts, const std::optional<std::vector<std::uint8_t>>& targets);

    [[nodiscard]] static std::vector<std::uint8_t> compress(std::span<const std::uint8_t> bytes);
    [[nodiscard]] static std::vector<std::uint8_t> compress(std::span<const std::uint8_t> bytes, const Digest& digest);
    static void writeProgram(Bytes& index, const ShaderPackage::Program& program, const Contents& contents, std::size_t sourceCount);
    [[nodiscard]] static Bytes describeAttributes(const std::vector<ShaderPackage::Attribute>& attributes);
    [[nodiscard]] static Bytes describeBlock(const ShaderPackage::Block& block);
    [[nodiscard]] static Bytes describeStorageBuffer(const ShaderPackage::StorageBuffer& buffer);
    [[nodiscard]] static Bytes describeTextures(const std::vector<ShaderPackage::Texture>& textures);
    [[nodiscard]] static Bytes describeSamplers(const std::vector<ShaderPackage::Sampler>& samplers);
    [[nodiscard]] static Bytes describeImages(const std::vector<ShaderPackage::Image>& images);
    [[nodiscard]] static Bytes describeTileInputs(const std::vector<ShaderPackage::TileInput>& inputs);
    [[nodiscard]] static Bytes describeFrames(const std::vector<ShaderPackage::Frame>& frames);
    [[nodiscard]] static Bytes describePairs(const std::vector<ShaderPackage::Pair>& pairs);
    static void writeMembers(Bytes& index, const std::vector<ShaderPackage::Member>& members);
    static void writeInterface(Bytes& index, const ShaderPackage::Interface& interface);
    static void writeBindings(Bytes& index, const std::vector<ShaderPackage::Binding>& bindings);
    // Adds a source to a chunk of that number, its code followed by its library, and returns its place there.
    [[nodiscard]] static ShaderPackage::Source append(std::vector<std::uint8_t>& chunk, std::uint8_t target, std::size_t number, std::span<const std::byte> code, std::span<const std::byte> library);
    [[nodiscard]] static std::span<const std::uint8_t> toBytes(std::span<const std::byte> value) noexcept;
    [[nodiscard]] static std::uint32_t toWord(std::size_t value);
    [[nodiscard]] static std::vector<std::size_t> renumber(const std::vector<bool>& used);
};

} // namespace haylen::graphics
