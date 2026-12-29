#include "graphics/ShaderPackageWriter.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <format>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <set>
#include <stdexcept>
#include <unordered_map>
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

// The digest that zstd makes of a dictionary once, which compresses every chunk that the dictionary serves.
class ShaderPackageWriter::Digest final {
  public:
    explicit Digest(std::span<const std::uint8_t> dictionary) : digest(ZSTD_createCDict(dictionary.data(), dictionary.size(), kCompressionLevel), &ZSTD_freeCDict) {
        if (!digest) {
            throw std::bad_alloc();
        }
    }

    [[nodiscard]] const ZSTD_CDict* get() const noexcept {
        return digest.get();
    }

  private:
    std::unique_ptr<ZSTD_CDict, decltype(&ZSTD_freeCDict)> digest;
};

class ShaderPackageWriter::ChunkCopier final {
  public:
    ChunkCopier(const ShaderPackage& read, const std::vector<bool>& used) : package(read), usedSources(used), whole(read.getChunks().size(), true) {
        for (std::size_t index = 0; index < usedSources.size(); ++index) {
            if (!usedSources[index]) {
                whole[package.getSources()[index].chunk] = false;
            }
        }
    }

    [[nodiscard]] Area copy() {
        keepDictionaries();
        for (std::size_t index = 0; index < usedSources.size(); ++index) {
            if (!usedSources[index]) {
                continue;
            }

            ShaderPackage::Source source = package.getSources()[index];
            if (!whole[source.chunk]) {
                join(index, source.target);
                continue;
            }

            endJoined();
            const auto [place, added] = copied.try_emplace(source.chunk, area.chunkDictionaries.size());
            if (added) {
                const ShaderPackage::Chunk& chunk = package.getChunks()[source.chunk];
                addChunk(package.readPacked(chunk.part), chunk.part.length, chunk.dictionary == 0 ? std::uint8_t{0} : dictionaries.at(chunk.dictionary));
            }

            source.chunk = toWord(place->second);
            area.sources.push_back(source);
        }

        endJoined();
        return std::move(area);
    }

  private:
    // What stays of the partly kept chunks of a target.
    struct Joined {
        std::uint8_t dictionary = 0;
        std::size_t sources = 0;
        std::size_t bytes = 0;
    };

    // A dictionary stays while a whole chunk needs it. Without such a chunk it stays while the joined sources of its target span more than one chunk and hold enough bytes for it, as the dictionary of every package does.
    void keepDictionaries() {
        std::set<std::uint8_t> needed;
        std::map<std::uint8_t, Joined> joinedSources;
        for (std::size_t index = 0; index < usedSources.size(); ++index) {
            const ShaderPackage::Source& source = package.getSources()[index];
            const std::uint8_t dictionary = package.getChunks()[source.chunk].dictionary;
            if (!usedSources[index] || dictionary == 0) {
                continue;
            }

            if (whole[source.chunk]) {
                needed.insert(dictionary);
                continue;
            }

            Joined& target = joinedSources[source.target];
            target.dictionary = dictionary;
            ++target.sources;
            target.bytes += std::size_t{source.size} + source.librarySize;
        }

        for (const auto& [target, sources] : joinedSources) {
            if (sources.sources > chunkSourcesOf(target) && sources.bytes >= kDictionaryShare * package.getDictionaries()[sources.dictionary - 1U].length) {
                needed.insert(sources.dictionary);
            }
        }

        for (const std::uint8_t dictionary : needed) {
            const ShaderPackage::Part& part = package.getDictionaries()[dictionary - 1U];
            area.packed.push_back(package.readPacked(part));
            area.lengths.push_back(part.length);
            dictionaries.emplace(dictionary, static_cast<std::uint8_t>(++area.dictionaryCount));
        }
    }

    void join(std::size_t index, std::uint8_t target) {
        if (joinedCount > 0 && (joinedTarget != target || joinedCount == chunkSourcesOf(target))) {
            endJoined();
        }

        const std::uint8_t dictionary = package.getChunks()[package.getSources()[index].chunk].dictionary;
        if (const auto kept = dictionaries.find(dictionary); kept != dictionaries.end()) {
            joinedDictionary = kept->second;
            if (!digests.contains(joinedDictionary)) {
                digests.emplace(joinedDictionary, Digest(toBytes(*package.getSourceDictionary(index))));
            }
        }

        const ShaderPackage::SourceBytes bytes = package.getSource(index);
        area.sources.push_back(append(joined, target, area.chunkDictionaries.size(), bytes.code, bytes.library));
        joinedTarget = target;
        ++joinedCount;
    }

    void endJoined() {
        if (joinedCount == 0) {
            return;
        }

        const std::uint8_t dictionary = std::exchange(joinedDictionary, std::uint8_t{0});
        addChunk(dictionary == 0 ? compress(joined) : compress(joined, digests.at(dictionary)), joined.size(), dictionary);
        joined.clear();
        joinedCount = 0;
    }

    void addChunk(std::vector<std::uint8_t> bytes, std::size_t length, std::uint8_t dictionary) {
        area.packed.push_back(std::move(bytes));
        area.lengths.push_back(length);
        area.chunkDictionaries.push_back(dictionary);
    }

    const ShaderPackage& package;
    const std::vector<bool>& usedSources;
    // Whether every source of a chunk stays.
    std::vector<bool> whole;
    Area area;

    // The numbers that the kept dictionaries and the copied chunks take, by those that they have in the package.
    std::map<std::uint8_t, std::uint8_t> dictionaries;
    std::map<std::uint32_t, std::size_t> copied;
    std::map<std::uint8_t, Digest> digests;

    // The chunk that the sources of partly kept chunks fill.
    std::vector<std::uint8_t> joined;
    std::uint8_t joinedTarget = 0;
    std::uint8_t joinedDictionary = 0;
    std::size_t joinedCount = 0;
};

// The distinct entries of a table by their bytes, numbered in the order that they are first placed.
class ShaderPackageWriter::Table final {
  public:
    [[nodiscard]] std::size_t place(Bytes entry) {
        const std::vector<std::uint8_t>& bytes = entry.get();
        const auto [found, added] = places.try_emplace(std::string(bytes.begin(), bytes.end()), places.size());
        if (added) {
            entries.writeBytes(bytes);
        }

        return found->second;
    }

    void write(Bytes& index) {
        index.writeCount(places.size(), 4);
        index.writeBytes(entries.get());
    }

  private:
    std::unordered_map<std::string, std::size_t> places;
    Bytes entries;
};

// The tables of the parts that the reflections share, each distinct part once, before the reflections, which name their parts by their numbers.
class ShaderPackageWriter::LayoutTables final {
  public:
    void add(const ShaderPackage::Layout& layout) {
        Bytes blockList;
        blockList.writeCount(layout.blocks.size(), 1);
        for (const ShaderPackage::Block& block : layout.blocks) {
            blockList.writeCount(blocks.place(describeBlock(block)), 4);
        }

        Bytes storageBufferList;
        storageBufferList.writeCount(layout.storageBuffers.size(), 1);
        for (const ShaderPackage::StorageBuffer& buffer : layout.storageBuffers) {
            storageBufferList.writeCount(storageBuffers.place(describeStorageBuffer(buffer)), 4);
        }

        rows.writeCount(attributeLists.place(describeAttributes(layout.attributes)), 4);
        rows.writeCount(blockLists.place(std::move(blockList)), 4);
        rows.writeCount(storageBufferLists.place(std::move(storageBufferList)), 4);
        rows.writeCount(textureLists.place(describeTextures(layout.textures)), 4);
        rows.writeCount(samplerLists.place(describeSamplers(layout.samplers)), 4);
        rows.writeCount(imageLists.place(describeImages(layout.images)), 4);
        rows.writeCount(tileInputLists.place(describeTileInputs(layout.tileInputs)), 4);
        rows.writeCount(frameLists.place(describeFrames(layout.frames)), 4);
        rows.writeCount(pairLists.place(describePairs(layout.pairs)), 4);
        rows.writeCount(static_cast<std::size_t>(layout.outputs), 1);
        for (const std::uint16_t size : layout.workgroupSize) {
            rows.writeCount(size, 2);
        }

        ++count;
    }

    // The parts come before what names them, so a reader checks every number as it reads it.
    void write(Bytes& index) {
        for (Table* table : {&blocks, &storageBuffers, &attributeLists, &blockLists, &storageBufferLists, &textureLists, &samplerLists, &imageLists, &tileInputLists, &frameLists, &pairLists}) {
            table->write(index);
        }

        index.writeCount(count, 4);
        index.writeBytes(rows.get());
    }

  private:
    Table blocks;
    Table storageBuffers;
    Table attributeLists;
    Table blockLists;
    Table storageBufferLists;
    Table textureLists;
    Table samplerLists;
    Table imageLists;
    Table tileInputLists;
    Table frameLists;
    Table pairLists;
    Bytes rows;
    std::size_t count = 0;
};

std::vector<std::uint8_t> ShaderPackageWriter::write(const Contents& contents) {
    return assemble(contents, pack(contents.sources, contents.dictionaries));
}

// The sources split into chunks of consecutive sources of one target, at most `chunkSourcesOf` their target each, and every chunk holds the code of its sources, each followed by its library.
ShaderPackageWriter::Area ShaderPackageWriter::pack(const std::vector<Source>& sources, const std::map<std::uint8_t, std::vector<std::byte>>& dictionaries) {
    Area area;
    std::vector<std::vector<std::uint8_t>> chunks;
    std::vector<std::uint8_t> chunkTargets;
    std::size_t inChunk = 0;
    for (std::size_t place = 0; place < sources.size(); ++place) {
        const Source& source = sources[place];
        if (chunks.empty() || inChunk == chunkSourcesOf(source.target) || sources[place - 1].target != source.target) {
            chunks.emplace_back();
            chunkTargets.push_back(source.target);
            inChunk = 0;
        }

        area.sources.push_back(append(chunks.back(), source.target, chunks.size() - 1, source.code, source.library));
        ++inChunk;
    }

    // The chunks of a target compress with its dictionary while the target spans more than one chunk and its sources hold at least `kDictionaryShare` times the bytes of the dictionary.
    std::vector<Digest> digests;
    area.chunkDictionaries.assign(chunks.size(), 0);
    for (std::size_t first = 0; first < chunks.size();) {
        const std::uint8_t target = chunkTargets[first];
        std::size_t end = first;
        std::size_t plainSize = 0;
        while (end < chunks.size() && chunkTargets[end] == target) {
            plainSize += chunks[end].size();
            ++end;
        }

        const auto dictionary = dictionaries.find(target);
        if (dictionary != dictionaries.end() && end - first > 1 && plainSize >= kDictionaryShare * dictionary->second.size()) {
            const std::span<const std::uint8_t> bytes = toBytes(dictionary->second);
            area.packed.push_back(compress(bytes));
            area.lengths.push_back(bytes.size());
            digests.emplace_back(bytes);
            std::fill(area.chunkDictionaries.begin() + static_cast<std::ptrdiff_t>(first), area.chunkDictionaries.begin() + static_cast<std::ptrdiff_t>(end), static_cast<std::uint8_t>(digests.size()));
        }

        first = end;
    }

    area.dictionaryCount = digests.size();
    for (std::size_t chunk = 0; chunk < chunks.size(); ++chunk) {
        const std::uint8_t dictionary = area.chunkDictionaries[chunk];
        area.packed.push_back(dictionary == 0 ? compress(chunks[chunk]) : compress(chunks[chunk], digests[dictionary - 1U]));
        area.lengths.push_back(chunks[chunk].size());
    }

    return area;
}

ShaderPackage::Source ShaderPackageWriter::append(std::vector<std::uint8_t>& chunk, std::uint8_t target, std::size_t number, std::span<const std::byte> code, std::span<const std::byte> library) {
    const ShaderPackage::Source source{.target = target, .chunk = toWord(number), .offset = toWord(chunk.size()), .size = toWord(code.size()), .librarySize = toWord(library.size())};
    for (const std::span<const std::byte> part : {code, library}) {
        const std::span<const std::uint8_t> bytes = toBytes(part);
        chunk.insert(chunk.end(), bytes.begin(), bytes.end());
    }

    return source;
}

std::vector<std::uint8_t> ShaderPackageWriter::assemble(const Contents& contents, const Area& area) {
    Bytes index;
    index.writeString(contents.name);
    index.writeCount(contents.features.size(), 1);
    for (const ShaderPackage::Feature& feature : contents.features) {
        index.writeString(feature.name);
        index.writeCount(feature.defines.size(), 1);
        for (const std::string_view define : feature.defines) {
            index.writeString(define);
        }
        index.writeString(feature.constant);
    }

    index.writeCount(contents.properties.size(), 2);
    for (const ShaderPackage::Property& property : contents.properties) {
        index.writeString(property.name);
        index.writeByte(static_cast<std::uint8_t>((property.color ? ShaderPackage::Property::kColorFlag : 0U) | (property.ranged ? ShaderPackage::Property::kRangeFlag : 0U)));
        if (property.ranged) {
            index.writeCount(std::bit_cast<std::uint32_t>(property.minimum), 4);
            index.writeCount(std::bit_cast<std::uint32_t>(property.maximum), 4);
        }

        index.writeCount(property.options.size(), 1);
        for (const std::string_view option : property.options) {
            index.writeString(option);
        }

        index.writeString(property.unit);
        index.writeString(property.group);
    }

    index.writeLong(contents.taken);
    index.writeByte(contents.graphFeatures ? 1 : 0);
    if (contents.graphFeatures) {
        index.writeCount(contents.graphFeatures->size(), 1);
        for (const std::string_view feature : *contents.graphFeatures) {
            index.writeString(feature);
        }
    }

    index.writeCount(contents.targets.size(), 1);
    for (const std::uint8_t target : contents.targets) {
        index.writeByte(target);
    }

    // The dictionaries come first in the area after the index, each compressed on its own, and the chunks follow them.
    std::size_t offset = 0;
    index.writeCount(area.dictionaryCount, 1);
    for (std::size_t part = 0; part < area.packed.size(); ++part) {
        if (part == area.dictionaryCount) {
            index.writeCount(area.chunkDictionaries.size(), 4);
        }

        index.writeCount(offset, 4);
        index.writeCount(area.packed[part].size(), 4);
        index.writeCount(area.lengths[part], 4);
        if (part >= area.dictionaryCount) {
            index.writeByte(area.chunkDictionaries[part - area.dictionaryCount]);
        }

        offset += area.packed[part].size();
    }

    index.writeCount(area.sources.size(), 4);
    for (const ShaderPackage::Source& source : area.sources) {
        index.writeByte(source.target);
        index.writeCount(source.chunk, 4);
        index.writeCount(source.offset, 4);
        index.writeCount(source.size, 4);
        index.writeCount(source.librarySize, 4);
    }

    LayoutTables layouts;
    for (const ShaderPackage::Layout& layout : contents.layouts) {
        layouts.add(layout);
    }

    layouts.write(index);

    index.writeCount(contents.interfaces.size(), 4);
    for (const ShaderPackage::Interface& interface : contents.interfaces) {
        writeInterface(index, interface);
    }

    index.writeCount(contents.programs.size(), 4);
    for (const ShaderPackage::Program& program : contents.programs) {
        writeProgram(index, program, contents, area.sources.size());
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
    for (const std::vector<std::uint8_t>& part : area.packed) {
        file.writeBytes(part);
    }

    return std::move(file.get());
}

// A program holds the code of some of the targets of the package, each in the order of the targets.
void ShaderPackageWriter::writeProgram(Bytes& index, const ShaderPackage::Program& program, const Contents& contents, std::size_t sourceCount) {
    const bool render = program.kind == ShaderPackage::kRenderKind;
    if (program.kind > ShaderPackage::kComputeKind || program.codes.empty() || program.codes.size() > contents.targets.size()) {
        throw std::invalid_argument(std::format("The program \"{}\" holds the code of a number of targets that the package does not hold.", program.name));
    }

    index.writeString(program.name);
    index.writeString(program.program);
    index.writeLong(program.key);
    index.writeByte(program.kind);
    index.writeByte(program.requirements);
    index.writeCount(program.codes.size(), 1);
    auto next = contents.targets.begin();
    for (const ShaderPackage::Code& code : program.codes) {
        const auto found = std::find(next, contents.targets.end(), code.target);
        if (found == contents.targets.end()) {
            throw std::invalid_argument(std::format("The program \"{}\" holds the code of a target that the package does not hold, or holds it out of the order of the targets.", program.name));
        }

        next = found + 1;
        const std::vector<std::size_t> sources = render ? std::vector<std::size_t>{code.vertex, code.fragment} : std::vector<std::size_t>{code.compute};
        const bool known = std::ranges::all_of(sources, [sourceCount](std::size_t source) { return source < sourceCount; });
        if (!known || code.layout >= contents.layouts.size() || code.interfaceIndex >= contents.interfaces.size()) {
            throw std::invalid_argument(std::format("The program \"{}\" names a source, a layout or an interface that the package does not hold.", program.name));
        }

        index.writeByte(code.target);
        for (const std::size_t source : sources) {
            index.writeCount(source, 4);
        }

        index.writeCount(code.layout, 4);
        index.writeCount(code.interfaceIndex, 4);
    }
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeAttributes(const std::vector<ShaderPackage::Attribute>& attributes) {
    Bytes index;
    index.writeCount(attributes.size(), 1);
    for (const ShaderPackage::Attribute& attribute : attributes) {
        index.writeCount(static_cast<std::size_t>(attribute.location), 1);
        index.writeString(attribute.name);
        index.writeString(attribute.type);
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeBlock(const ShaderPackage::Block& block) {
    Bytes index;
    index.writeString(block.name);
    index.writeByte(block.stages);
    index.writeCount(static_cast<std::size_t>(block.slot), 1);
    index.writeCount(block.size, 4);
    writeMembers(index, block.members);
    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeStorageBuffer(const ShaderPackage::StorageBuffer& buffer) {
    Bytes index;
    index.writeString(buffer.name);
    index.writeByte(buffer.stage);
    index.writeCount(static_cast<std::size_t>(buffer.slot), 1);
    index.writeCount(buffer.size, 4);
    index.writeCount(buffer.stride, 4);
    index.writeByte(buffer.access);
    writeMembers(index, buffer.members);
    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeTextures(const std::vector<ShaderPackage::Texture>& textures) {
    Bytes index;
    index.writeCount(textures.size(), 1);
    for (const ShaderPackage::Texture& texture : textures) {
        index.writeString(texture.name);
        index.writeByte(texture.stage);
        index.writeCount(static_cast<std::size_t>(texture.slot), 1);
        index.writeByte(texture.type);
        index.writeByte(texture.sampleType);
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeSamplers(const std::vector<ShaderPackage::Sampler>& samplers) {
    Bytes index;
    index.writeCount(samplers.size(), 1);
    for (const ShaderPackage::Sampler& sampler : samplers) {
        index.writeString(sampler.name);
        index.writeByte(sampler.stage);
        index.writeCount(static_cast<std::size_t>(sampler.slot), 1);
        index.writeByte(sampler.type);
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeImages(const std::vector<ShaderPackage::Image>& images) {
    Bytes index;
    index.writeCount(images.size(), 1);
    for (const ShaderPackage::Image& image : images) {
        index.writeString(image.name);
        index.writeByte(image.stage);
        index.writeCount(static_cast<std::size_t>(image.slot), 1);
        index.writeByte(image.type);
        index.writeByte(image.format);
        index.writeByte(image.access);
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeTileInputs(const std::vector<ShaderPackage::TileInput>& inputs) {
    Bytes index;
    index.writeCount(inputs.size(), 1);
    for (const ShaderPackage::TileInput& input : inputs) {
        index.writeString(input.name);
        index.writeCount(static_cast<std::size_t>(input.slot), 1);
        index.writeCount(static_cast<std::size_t>(input.attachment), 1);
        index.writeByte(input.sampleType);
        index.writeByte(input.multisampled ? 1 : 0);
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describeFrames(const std::vector<ShaderPackage::Frame>& frames) {
    Bytes index;
    index.writeCount(frames.size(), 1);
    for (const ShaderPackage::Frame& frame : frames) {
        index.writeString(frame.name);
        index.writeByte(frame.stage);
        index.writeCount(static_cast<std::size_t>(frame.texture), 1);
        index.writeByte(frame.planes ? 1 : 0);
        if (frame.planes) {
            index.writeCount(static_cast<std::size_t>(frame.planes->chroma), 1);
            index.writeCount(static_cast<std::size_t>(frame.planes->conversion), 1);
        }
    }

    return index;
}

ShaderPackageWriter::Bytes ShaderPackageWriter::describePairs(const std::vector<ShaderPackage::Pair>& pairs) {
    Bytes index;
    index.writeCount(pairs.size(), 1);
    for (const ShaderPackage::Pair& pair : pairs) {
        index.writeByte(pair.stage);
        index.writeCount(static_cast<std::size_t>(pair.texture), 1);
        index.writeCount(static_cast<std::size_t>(pair.sampler), 1);
        index.writeString(pair.name);
    }

    return index;
}

void ShaderPackageWriter::writeMembers(Bytes& index, const std::vector<ShaderPackage::Member>& members) {
    index.writeCount(members.size(), 2);
    for (const ShaderPackage::Member& member : members) {
        index.writeString(member.name);
        index.writeString(member.type);
        index.writeCount(member.count, 4);
        index.writeCount(member.offset, 4);
        index.writeCount(member.stride, 4);
        index.writeByte(member.read ? std::uint8_t{1} : std::uint8_t{0});
    }
}

// The interface lists the stages whose entry it names, in their order.
void ShaderPackageWriter::writeInterface(Bytes& index, const ShaderPackage::Interface& interface) {
    const std::array<std::pair<std::uint8_t, const ShaderPackage::Stage*>, 3> stages{{{ShaderPackage::kVertexStage, &interface.vertex}, {ShaderPackage::kFragmentStage, &interface.fragment}, {ShaderPackage::kComputeStage, &interface.compute}}};
    const auto named = std::ranges::count_if(stages, [](const auto& stage) { return !stage.second->entry.empty(); });
    index.writeCount(static_cast<std::size_t>(named), 1);
    for (const auto& [number, stage] : stages) {
        if (stage->entry.empty()) {
            continue;
        }

        index.writeByte(number);
        index.writeString(stage->entry);
        index.writeString(stage->profile);
    }

    writeBindings(index, interface.blocks);
    writeBindings(index, interface.storageBuffers);
    writeBindings(index, interface.textures);
    writeBindings(index, interface.samplers);
    writeBindings(index, interface.images);
    writeBindings(index, interface.tileInputs);
    index.writeCount(interface.blockNames.size(), 1);
    for (const auto& [slot, blockName] : interface.blockNames) {
        index.writeCount(static_cast<std::size_t>(slot), 1);
        index.writeString(blockName);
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

std::vector<std::uint8_t> ShaderPackageWriter::compress(std::span<const std::uint8_t> bytes, const Digest& digest) {
    const std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context(ZSTD_createCCtx(), &ZSTD_freeCCtx);
    if (!context) {
        throw std::bad_alloc();
    }

    std::vector<std::uint8_t> packed(ZSTD_compressBound(bytes.size()));
    const std::size_t size = ZSTD_compress_usingCDict(context.get(), packed.data(), packed.size(), bytes.data(), bytes.size(), digest.get());
    if (ZSTD_isError(size) != 0) {
        throw std::runtime_error(std::format("A shader package cannot be compressed, and zstd reports \"{}\".", ZSTD_getErrorName(size)));
    }

    packed.resize(size);
    return packed;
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

std::span<const std::uint8_t> ShaderPackageWriter::toBytes(std::span<const std::byte> value) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(value.data()), value.size()};
}

std::uint32_t ShaderPackageWriter::toWord(std::size_t value) {
    constexpr std::size_t kLimit = std::numeric_limits<std::uint32_t>::max();
    if (value > kLimit) {
        throw std::invalid_argument(std::format("A shader package counts at most {} in 4 bytes, and these contents hold {}.", kLimit, value));
    }

    return static_cast<std::uint32_t>(value);
}

// The places that the kept items of a list take, in their order.
std::vector<std::size_t> ShaderPackageWriter::renumber(const std::vector<bool>& used) {
    std::vector<std::size_t> places(used.size());
    std::size_t next = 0;
    for (std::size_t index = 0; index < used.size(); ++index) {
        places[index] = next;
        if (used[index]) {
            ++next;
        }
    }

    return places;
}

// The kept items keep their order, so the codes of each target stay together, and only the chunks that hold the kept sources decode.
ShaderPackageWriter::Contents ShaderPackageWriter::keep(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts) {
    auto [kept, usedSources] = select(package, accepts, std::nullopt);

    // Each target keeps the dictionary of the chunk of its first kept source, which the writer uses while the kept sources still hold enough bytes for it.
    for (std::size_t index = 0; index < usedSources.size(); ++index) {
        if (!usedSources[index]) {
            continue;
        }

        const std::uint8_t target = package.getSources()[index].target;
        const ShaderPackage::SourceBytes bytes = package.getSource(index);
        kept.sources.push_back({.target = target, .code = {bytes.code.begin(), bytes.code.end()}, .library = {bytes.library.begin(), bytes.library.end()}});
        if (kept.dictionaries.contains(target)) {
            continue;
        }

        const std::shared_ptr<const std::vector<std::byte>> dictionary = package.getSourceDictionary(index);
        if (dictionary) {
            kept.dictionaries.emplace(target, *dictionary);
        }
    }

    return std::move(kept);
}

std::vector<std::uint8_t> ShaderPackageWriter::strip(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts, const std::optional<std::vector<std::uint8_t>>& targets) {
    const auto [kept, usedSources] = select(package, accepts, targets);
    return assemble(kept, ChunkCopier(package, usedSources).copy());
}

std::pair<ShaderPackageWriter::Contents, std::vector<bool>> ShaderPackageWriter::select(const ShaderPackage& package, const std::function<bool(const ShaderPackage::Program& program)>& accepts, const std::optional<std::vector<std::uint8_t>>& targets) {
    const auto isLeftOut = [&targets](std::uint8_t target) { return targets && std::ranges::find(*targets, target) == targets->end(); };
    Contents kept{.name = std::string(package.getName()), .features = package.getFeatures(), .properties = package.getProperties(), .taken = package.getTaken(), .graphFeatures = package.getGraphFeatures(), .targets = package.getTargets()};
    std::erase_if(kept.targets, isLeftOut);
    for (ShaderPackage::Program program : package.getPrograms()) {
        std::erase_if(program.codes, [&isLeftOut](const ShaderPackage::Code& code) { return isLeftOut(code.target); });
        if (!program.codes.empty() && accepts(program)) {
            kept.programs.push_back(std::move(program));
        }
    }

    if (kept.programs.empty()) {
        throw std::invalid_argument(std::format("The shader package \"{}\" keeps no program.", kept.name));
    }

    std::vector<bool> usedSources(package.getSources().size());
    std::vector<bool> usedLayouts(package.getReflections().size());
    std::vector<bool> usedInterfaces(package.getInterfaces().size());
    for (const ShaderPackage::Program& program : kept.programs) {
        for (const ShaderPackage::Code& code : program.codes) {
            usedLayouts[code.layout] = true;
            if (program.kind == ShaderPackage::kRenderKind) {
                usedSources[code.vertex] = true;
                usedSources[code.fragment] = true;
            } else {
                usedSources[code.compute] = true;
            }

            usedInterfaces[code.interfaceIndex] = true;
        }
    }

    const std::vector<std::size_t> sourcePlaces = renumber(usedSources);
    const std::vector<std::size_t> layoutPlaces = renumber(usedLayouts);
    const std::vector<std::size_t> interfacePlaces = renumber(usedInterfaces);
    for (ShaderPackage::Program& program : kept.programs) {
        for (ShaderPackage::Code& code : program.codes) {
            code.layout = layoutPlaces[code.layout];
            code.vertex = sourcePlaces[code.vertex];
            code.fragment = sourcePlaces[code.fragment];
            code.compute = sourcePlaces[code.compute];
            code.interfaceIndex = interfacePlaces[code.interfaceIndex];
        }
    }

    for (std::size_t index = 0; index < usedLayouts.size(); ++index) {
        if (usedLayouts[index]) {
            kept.layouts.push_back(package.getLayout(index));
        }
    }

    for (std::size_t index = 0; index < usedInterfaces.size(); ++index) {
        if (usedInterfaces[index]) {
            kept.interfaces.push_back(package.getInterfaces()[index]);
        }
    }

    return {std::move(kept), std::move(usedSources)};
}

} // namespace haylen::graphics
