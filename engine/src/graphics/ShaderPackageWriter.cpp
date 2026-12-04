#include "graphics/ShaderPackageWriter.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include <zstd.h>

namespace haylen::graphics {

// Appends the numbers of a package in little-endian order and its strings with their length in front, and refuses a count that its width does not hold.
class ShaderPackageWriter::Bytes final {
  public:
    void writeByte(std::uint8_t value) {
        bytes.push_back(value);
    }

    void writeCount(std::size_t count, std::size_t width) {
        const std::uint64_t limit = width == 8 ? ~std::uint64_t{0} : (std::uint64_t{1} << (8 * width)) - 1;
        if (count > limit) {
            throw std::invalid_argument(std::format("A shader package counts at most {} in {} bytes, and these contents hold {}.", limit, width, count));
        }

        for (std::size_t shift = 0; shift < width; ++shift) {
            bytes.push_back(static_cast<std::uint8_t>(static_cast<std::uint64_t>(count) >> (8 * shift)));
        }
    }

    void writeLong(std::uint64_t value) {
        for (std::size_t shift = 0; shift < 8; ++shift) {
            bytes.push_back(static_cast<std::uint8_t>(value >> (8 * shift)));
        }
    }

    void writeString(std::string_view value) {
        writeCount(value.size(), 2);
        bytes.insert(bytes.end(), value.begin(), value.end());
    }

    void writeBytes(std::span<const std::uint8_t> value) {
        bytes.insert(bytes.end(), value.begin(), value.end());
    }

    [[nodiscard]] std::vector<std::uint8_t>& get() noexcept {
        return bytes;
    }

  private:
    std::vector<std::uint8_t> bytes;
};

std::vector<std::uint8_t> ShaderPackageWriter::write(const Contents& contents) {
    // The sources split into chunks of consecutive sources of one target, at most `kChunkSources` each, and every chunk holds the code of its sources, each followed by its library.
    std::vector<std::vector<std::uint8_t>> chunks;
    std::vector<std::pair<std::size_t, std::size_t>> places;
    std::size_t inChunk = 0;
    for (std::size_t index = 0; index < contents.sources.size(); ++index) {
        const Source& source = contents.sources[index];
        if (chunks.empty() || inChunk == kChunkSources || contents.sources[index - 1].target != source.target) {
            chunks.emplace_back();
            inChunk = 0;
        }

        std::vector<std::uint8_t>& chunk = chunks.back();
        places.emplace_back(chunks.size() - 1, chunk.size());
        for (const std::vector<std::byte>* part : {&source.code, &source.library}) {
            for (const std::byte value : *part) {
                chunk.push_back(static_cast<std::uint8_t>(value));
            }
        }

        ++inChunk;
    }

    Bytes index;
    index.writeString(contents.name);
    index.writeCount(contents.features.size(), 1);
    for (const ShaderPackage::Feature& feature : contents.features) {
        index.writeString(feature.name);
        index.writeCount(feature.defines.size(), 1);
        for (const std::string& define : feature.defines) {
            index.writeString(define);
        }
    }

    index.writeCount(contents.targets.size(), 1);
    for (const std::uint8_t target : contents.targets) {
        index.writeByte(target);
    }

    std::vector<std::vector<std::uint8_t>> packed;
    std::size_t offset = 0;
    index.writeCount(chunks.size(), 4);
    for (const std::vector<std::uint8_t>& chunk : chunks) {
        packed.push_back(compress(chunk));
        index.writeCount(offset, 4);
        index.writeCount(packed.back().size(), 4);
        index.writeCount(chunk.size(), 4);
        offset += packed.back().size();
    }

    index.writeCount(contents.sources.size(), 4);
    for (std::size_t source = 0; source < contents.sources.size(); ++source) {
        index.writeByte(contents.sources[source].target);
        index.writeCount(places[source].first, 4);
        index.writeCount(places[source].second, 4);
        index.writeCount(contents.sources[source].code.size(), 4);
        index.writeCount(contents.sources[source].library.size(), 4);
    }

    index.writeCount(contents.programs.size(), 4);
    for (const ShaderPackage::Program& program : contents.programs) {
        if (program.codes.size() != contents.targets.size()) {
            throw std::invalid_argument(std::format("The program \"{}\" holds the code of {} targets, and the package names {}.", program.name, program.codes.size(), contents.targets.size()));
        }

        writeProgram(index, program, contents.sources.size());
    }

    const std::vector<std::uint8_t> packedIndex = compress(index.get());
    Bytes file;
    for (const char character : ShaderPackage::kMagic) {
        file.writeByte(static_cast<std::uint8_t>(character));
    }

    file.writeCount(ShaderPackage::kVersion, 4);
    file.writeCount(packedIndex.size(), 4);
    file.writeCount(index.get().size(), 4);
    file.writeBytes(packedIndex);
    for (const std::vector<std::uint8_t>& chunk : packed) {
        file.writeBytes(chunk);
    }

    return std::move(file.get());
}

void ShaderPackageWriter::writeProgram(Bytes& index, const ShaderPackage::Program& program, std::size_t sources) {
    index.writeString(program.name);
    index.writeString(program.program);
    index.writeLong(program.key);
    index.writeCount(program.attributes.size(), 1);
    for (const ShaderPackage::Attribute& attribute : program.attributes) {
        index.writeCount(static_cast<std::size_t>(attribute.location), 1);
        index.writeString(attribute.name);
        index.writeString(attribute.type);
    }

    index.writeCount(program.blocks.size(), 1);
    for (const ShaderPackage::Block& block : program.blocks) {
        index.writeString(block.name);
        index.writeByte(block.stage);
        index.writeCount(static_cast<std::size_t>(block.slot), 1);
        index.writeCount(block.size, 4);
        index.writeCount(block.members.size(), 2);
        for (const ShaderPackage::Member& member : block.members) {
            index.writeString(member.name);
            index.writeString(member.type);
            index.writeCount(member.count, 4);
            index.writeCount(member.offset, 4);
        }
    }

    index.writeCount(program.textures.size(), 1);
    for (const ShaderPackage::Texture& texture : program.textures) {
        index.writeString(texture.name);
        index.writeByte(texture.stage);
        index.writeCount(static_cast<std::size_t>(texture.slot), 1);
        index.writeByte(texture.type);
        index.writeByte(texture.sampleType);
    }

    index.writeCount(program.samplers.size(), 1);
    for (const ShaderPackage::Sampler& sampler : program.samplers) {
        index.writeString(sampler.name);
        index.writeByte(sampler.stage);
        index.writeCount(static_cast<std::size_t>(sampler.slot), 1);
        index.writeByte(sampler.type);
    }

    index.writeCount(program.pairs.size(), 1);
    for (const ShaderPackage::Pair& pair : program.pairs) {
        index.writeByte(pair.stage);
        index.writeCount(static_cast<std::size_t>(pair.texture), 1);
        index.writeCount(static_cast<std::size_t>(pair.sampler), 1);
        index.writeString(pair.name);
    }

    index.writeCount(static_cast<std::size_t>(program.outputs), 1);
    for (const ShaderPackage::Code& code : program.codes) {
        for (const ShaderPackage::Stage* stage : {&code.vertex, &code.fragment}) {
            if (stage->source >= sources) {
                throw std::invalid_argument(std::format("The program \"{}\" names the source {}, and the package holds {}.", program.name, stage->source, sources));
            }

            index.writeCount(stage->source, 4);
            index.writeString(stage->entry);
            index.writeString(stage->profile);
        }

        writeBindings(index, code.blocks);
        writeBindings(index, code.textures);
        writeBindings(index, code.samplers);
        index.writeCount(code.blockNames.size(), 1);
        for (const auto& [slot, blockName] : code.blockNames) {
            index.writeCount(static_cast<std::size_t>(slot), 1);
            index.writeString(blockName);
        }
    }
}

void ShaderPackageWriter::writeBindings(Bytes& index, const std::vector<ShaderPackage::Binding>& bindings) {
    index.writeCount(bindings.size(), 1);
    for (const ShaderPackage::Binding& binding : bindings) {
        index.writeCount(static_cast<std::size_t>(binding.slot), 1);
        index.writeCount(static_cast<std::size_t>(binding.set), 1);
        index.writeCount(static_cast<std::size_t>(binding.binding), 1);
    }
}

std::vector<std::uint8_t> ShaderPackageWriter::compress(std::span<const std::uint8_t> bytes) {
    std::vector<std::uint8_t> packed(ZSTD_compressBound(bytes.size()));
    const std::size_t size = ZSTD_compress(packed.data(), packed.size(), bytes.data(), bytes.size(), kCompressionLevel);
    if (ZSTD_isError(size) != 0) {
        throw std::runtime_error(std::format("A shader package cannot be compressed, and zstd reports \"{}\".", ZSTD_getErrorName(size)));
    }

    packed.resize(size);
    return packed;
}

ShaderPackageWriter::Contents ShaderPackageWriter::read(const ShaderPackage& package) {
    Contents contents{.name = package.getName(), .features = package.getFeatures(), .targets = package.getTargets(), .programs = package.getPrograms()};
    for (std::size_t index = 0; index < package.getSources().size(); ++index) {
        const ShaderPackage::SourceBytes bytes = package.getSource(index);
        contents.sources.push_back({.target = package.getSources()[index].target, .code = {bytes.code.begin(), bytes.code.end()}, .library = {bytes.library.begin(), bytes.library.end()}});
    }

    return contents;
}

ShaderPackageWriter::Contents ShaderPackageWriter::keep(Contents contents, const std::function<bool(const ShaderPackage::Program& program)>& accepts) {
    std::erase_if(contents.programs, [&accepts](const ShaderPackage::Program& program) { return !accepts(program); });
    if (contents.programs.empty()) {
        throw std::invalid_argument(std::format("The shader package \"{}\" keeps no program.", contents.name));
    }

    // The sources keep their order, so the codes of each target stay together and the chunks hold one target each.
    std::vector<bool> used(contents.sources.size());
    for (const ShaderPackage::Program& program : contents.programs) {
        for (const ShaderPackage::Code& code : program.codes) {
            used[code.vertex.source] = true;
            used[code.fragment.source] = true;
        }
    }

    std::vector<std::size_t> places(contents.sources.size());
    std::vector<Source> kept;
    for (std::size_t index = 0; index < contents.sources.size(); ++index) {
        if (used[index]) {
            places[index] = kept.size();
            kept.push_back(std::move(contents.sources[index]));
        }
    }

    contents.sources = std::move(kept);
    for (ShaderPackage::Program& program : contents.programs) {
        for (ShaderPackage::Code& code : program.codes) {
            code.vertex.source = places[code.vertex.source];
            code.fragment.source = places[code.fragment.source];
        }
    }

    return contents;
}

} // namespace haylen::graphics
