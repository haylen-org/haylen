#include "graphics/ShaderPackage.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>
#include <new>
#include <set>

#include <zstd.h>

#include "haylen/io/MemoryReader.hpp"
#include "io/PartialReader.hpp"

namespace haylen::graphics {

std::uint8_t ShaderPackage::Cursor::readByte() {
    return readBytes(1).front();
}

std::uint16_t ShaderPackage::Cursor::readShort() {
    const std::span<const std::uint8_t> read = readBytes(2);
    return static_cast<std::uint16_t>(read[0] | (read[1] << 8U));
}

std::uint32_t ShaderPackage::Cursor::readWord() {
    const std::span<const std::uint8_t> read = readBytes(4);
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < read.size(); ++index) {
        value |= static_cast<std::uint32_t>(read[index]) << (8U * index);
    }
    return value;
}

std::uint64_t ShaderPackage::Cursor::readLong() {
    const std::span<const std::uint8_t> read = readBytes(8);
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < read.size(); ++index) {
        value |= static_cast<std::uint64_t>(read[index]) << (8U * index);
    }
    return value;
}

std::string_view ShaderPackage::Cursor::readString() {
    const std::span<const std::uint8_t> read = readBytes(readShort());
    return {reinterpret_cast<const char*>(read.data()), read.size()};
}

std::span<const std::uint8_t> ShaderPackage::Cursor::readBytes(std::size_t count) {
    if (count > bytes.size() - position) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    const std::span<const std::uint8_t> read = bytes.subspan(position, count);
    position += count;
    return read;
}

std::shared_ptr<const ShaderPackage> ShaderPackage::open(std::unique_ptr<io::PackageReader> file) {
    std::shared_ptr<ShaderPackage> package(new ShaderPackage());
    package->reader = std::move(file);
    package->readHead(*package->reader);
    return package;
}

std::shared_ptr<const ShaderPackage> ShaderPackage::load(io::PackageReader& file, std::optional<std::uint8_t> target) {
    std::shared_ptr<ShaderPackage> package(new ShaderPackage());
    package->readHead(file);
    package->ranges = package->findRanges(file.getSize());

    // Every range is asked for before the first one is read, so what is on its way comes at once.
    std::vector<Range> needed;
    for (const Range& range : package->ranges) {
        if (!target || !range.target || range.target == target) {
            needed.push_back(range);
            static_cast<void>(file.isRangeWaiting(range.offset, range.size));
        }
    }

    std::vector<io::PartialReader::Part> parts;
    parts.reserve(needed.size());
    for (const Range& range : needed) {
        parts.push_back({.offset = range.offset, .bytes = readOrWait(file, range.offset, static_cast<std::size_t>(range.size))});
    }

    package->reader = std::make_unique<io::PartialReader>(file.getSize(), std::move(parts));
    return package;
}

std::vector<std::uint8_t> ShaderPackage::readOrWait(io::PackageReader& file, std::uint64_t offset, std::size_t size) {
    std::vector<std::uint8_t> bytes(size);
    file.readOrWait(offset, bytes);
    return bytes;
}

void ShaderPackage::readHead(io::PackageReader& file) {
    const std::uint64_t size = file.getSize();
    if (size < kHeaderSize) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    const std::vector<std::uint8_t> head = readOrWait(file, 0, kHeaderSize);
    if (!std::equal(kMagic.begin(), kMagic.end(), head.begin(), [](char expected, std::uint8_t found) { return static_cast<std::uint8_t>(expected) == found; })) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    Cursor header(std::span<const std::uint8_t>(head).subspan(kMagic.size()));
    if (header.readWord() != kVersion) {
        throw ShaderPackageError(ShaderPackageError::Problem::Version);
    }

    const std::uint32_t packedSize = header.readWord();
    const std::uint32_t indexLength = header.readWord();
    if (packedSize > size - kHeaderSize) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    // Only the header and the packed index are read now, and the area of the chunks stays in the file until a source asks for its chunk.
    indexBytes = decompress(readOrWait(file, kHeaderSize, packedSize), indexLength, kMaxIndexLength, {});
    readIndex(size - kHeaderSize - packedSize);
    chunkArea = kHeaderSize + packedSize;
}

std::shared_ptr<const ShaderPackage> ShaderPackage::read(std::vector<std::uint8_t> bytes) {
    return open(std::make_unique<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes))));
}

std::vector<std::uint8_t> ShaderPackage::readRange(std::uint64_t offset, std::size_t size) const {
    std::vector<std::uint8_t> bytes(size);
    reader->readExactly(offset, bytes);
    return bytes;
}

// A count never asks for more items than the bytes left could hold, so a hostile count never allocates.
void ShaderPackage::readIndex(std::uint64_t area) {
    const std::span<const std::uint8_t> index(reinterpret_cast<const std::uint8_t*>(indexBytes.data()), indexBytes.size());
    Cursor cursor(index);
    name = cursor.readString();
    const std::uint8_t featureCount = cursor.readByte();
    if (featureCount > kMaxFeatures) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    features.reserve(featureCount);
    for (std::uint8_t feature = 0; feature < featureCount; ++feature) {
        Feature read{.name = cursor.readString()};
        const std::uint8_t defines = cursor.readByte();
        read.defines.reserve(defines);
        for (std::uint8_t define = 0; define < defines; ++define) {
            read.defines.push_back(cursor.readString());
        }
        read.constant = cursor.readString();

        features.push_back(std::move(read));
    }

    const std::uint16_t propertyCount = cursor.readShort();
    if (propertyCount > index.size() / 8) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    properties.reserve(propertyCount);
    for (std::uint16_t property = 0; property < propertyCount; ++property) {
        properties.push_back(readProperty(cursor));
    }

    taken = cursor.readLong();
    const std::uint8_t named = cursor.readByte();
    if (named > 1 || (features.size() < kMaxFeatures && (taken >> features.size()) != 0)) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    if (named == 1) {
        graphFeatures.emplace();
        const std::uint8_t nameCount = cursor.readByte();
        for (std::uint8_t entry = 0; entry < nameCount; ++entry) {
            graphFeatures->push_back(cursor.readString());
        }
    }

    const std::uint8_t targetCount = cursor.readByte();
    for (std::uint8_t target = 0; target < targetCount; ++target) {
        const std::uint8_t read = cursor.readByte();
        if (read >= kTargetCount || std::ranges::find(targets, read) != targets.end()) {
            throw ShaderPackageError(ShaderPackageError::Problem::UnknownLanguage);
        }

        targets.push_back(read);
    }

    const std::uint8_t dictionaryCount = cursor.readByte();
    for (std::uint8_t dictionary = 0; dictionary < dictionaryCount; ++dictionary) {
        dictionaries.push_back(readPart(cursor, area, kMaxDictionaryLength));
    }

    decodedDictionaries.resize(dictionaries.size());

    const std::uint32_t chunkCount = cursor.readWord();
    if (chunkCount > index.size() / 13) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    chunks.reserve(chunkCount);
    for (std::uint32_t chunk = 0; chunk < chunkCount; ++chunk) {
        const Chunk read{.part = readPart(cursor, area, kMaxChunkLength), .dictionary = cursor.readByte()};
        if (read.dictionary > dictionaries.size()) {
            throw ShaderPackageError(ShaderPackageError::Problem::Code);
        }

        chunks.push_back(read);
    }

    const std::uint32_t sourceCount = cursor.readWord();
    if (sourceCount > index.size() / 17) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    sources.reserve(sourceCount);
    for (std::uint32_t source = 0; source < sourceCount; ++source) {
        const Source read{.target = cursor.readByte(), .chunk = cursor.readWord(), .offset = cursor.readWord(), .size = cursor.readWord(), .librarySize = cursor.readWord()};
        if (read.target >= kTargetCount || read.chunk >= chunks.size()) {
            throw ShaderPackageError(ShaderPackageError::Problem::MissingSource);
        }

        const std::uint32_t length = chunks[read.chunk].part.length;
        if (read.offset > length || std::uint64_t{read.size} + read.librarySize > length - read.offset || read.size == 0) {
            throw ShaderPackageError(ShaderPackageError::Problem::Code);
        }

        sources.push_back(read);
    }

    readParts(cursor);
    const std::uint32_t reflectionCount = readCount(cursor, kReflectionSize);
    reflections.reserve(reflectionCount);
    for (std::uint32_t reflection = 0; reflection < reflectionCount; ++reflection) {
        reflections.push_back(readReflection(cursor));
    }

    const std::uint32_t interfaceCount = readCount(cursor, kInterfaceSize);
    interfaces.reserve(interfaceCount);
    for (std::uint32_t interface = 0; interface < interfaceCount; ++interface) {
        interfaces.push_back(readInterface(cursor));
    }

    const std::uint32_t programCount = cursor.readWord();
    if (programCount == 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::NoPrograms);
    }

    if (programCount > index.size() / kProgramSize) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    programs.reserve(programCount);
    for (std::uint32_t program = 0; program < programCount; ++program) {
        programs.push_back(readProgram(cursor));
    }

    if (!cursor.isAtEnd()) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }
}

// The entries that are left take at least the bytes of their count, so a hostile count never allocates more than the index holds.
std::uint32_t ShaderPackage::readCount(Cursor& index, std::size_t entrySize) {
    const std::uint32_t count = index.readWord();
    if (count > index.getRemaining() / entrySize) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    return count;
}

// A number names one of the entries of a table that was read before it.
std::uint32_t ShaderPackage::readNumber(Cursor& index, std::size_t count) {
    const std::uint32_t number = index.readWord();
    if (number >= count) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    return number;
}

template <typename Item> ShaderLists<Item> ShaderPackage::readLists(Cursor& index, Item (*readItem)(Cursor& index)) {
    ShaderLists<Item> lists;
    const std::uint32_t count = readCount(index, kListSize);
    for (std::uint32_t list = 0; list < count; ++list) {
        const std::uint8_t items = index.readByte();
        for (std::uint8_t item = 0; item < items; ++item) {
            lists.add(readItem(index));
        }

        lists.finish();
    }

    return lists;
}

ShaderLists<std::uint32_t> ShaderPackage::readNumberLists(Cursor& index, std::size_t count) {
    ShaderLists<std::uint32_t> lists;
    const std::uint32_t listCount = readCount(index, kListSize);
    for (std::uint32_t list = 0; list < listCount; ++list) {
        const std::uint8_t items = index.readByte();
        for (std::uint8_t item = 0; item < items; ++item) {
            lists.add(readNumber(index, count));
        }

        lists.finish();
    }

    return lists;
}

// Every table comes before the numbers that name its entries.
void ShaderPackage::readParts(Cursor& index) {
    const std::uint32_t blocks = readCount(index, kBlockSize);
    parts.blocks.reserve(blocks);
    for (std::uint32_t block = 0; block < blocks; ++block) {
        parts.blocks.push_back(readBlock(index));
    }

    const std::uint32_t storageBuffers = readCount(index, kStorageBufferSize);
    parts.storageBuffers.reserve(storageBuffers);
    for (std::uint32_t buffer = 0; buffer < storageBuffers; ++buffer) {
        parts.storageBuffers.push_back(readStorageBuffer(index));
    }

    parts.attributeLists = readLists(index, readAttribute);
    parts.blockLists = readNumberLists(index, parts.blocks.size());
    parts.storageBufferLists = readNumberLists(index, parts.storageBuffers.size());
    parts.textureLists = readLists(index, readTexture);
    parts.samplerLists = readLists(index, readSampler);
    parts.imageLists = readLists(index, readImage);
    parts.tileInputLists = readLists(index, readTileInput);
    parts.frameLists = readLists(index, readFrame);
    parts.pairLists = readLists(index, readPair);
}

ShaderPackage::Reflection ShaderPackage::readReflection(Cursor& index) const {
    Reflection read{
        .attributes = readNumber(index, parts.attributeLists.size()),
        .blocks = readNumber(index, parts.blockLists.size()),
        .storageBuffers = readNumber(index, parts.storageBufferLists.size()),
        .textures = readNumber(index, parts.textureLists.size()),
        .samplers = readNumber(index, parts.samplerLists.size()),
        .images = readNumber(index, parts.imageLists.size()),
        .tileInputs = readNumber(index, parts.tileInputLists.size()),
        .frames = readNumber(index, parts.frameLists.size()),
        .pairs = readNumber(index, parts.pairLists.size()),
        .outputs = index.readByte(),
    };
    for (std::uint16_t& size : read.workgroupSize) {
        size = index.readShort();
    }

    return read;
}

ShaderPackage::Layout ShaderPackage::getLayout(std::size_t index) const {
    const Reflection& reflection = reflections.at(index);
    const std::span<const Attribute> attributes = parts.attributeLists.get(reflection.attributes);
    const std::span<const Texture> textures = parts.textureLists.get(reflection.textures);
    const std::span<const Sampler> samplers = parts.samplerLists.get(reflection.samplers);
    const std::span<const Image> images = parts.imageLists.get(reflection.images);
    const std::span<const TileInput> tileInputs = parts.tileInputLists.get(reflection.tileInputs);
    const std::span<const Frame> frames = parts.frameLists.get(reflection.frames);
    const std::span<const Pair> pairs = parts.pairLists.get(reflection.pairs);
    Layout layout{
        .attributes = {attributes.begin(), attributes.end()},
        .textures = {textures.begin(), textures.end()},
        .samplers = {samplers.begin(), samplers.end()},
        .images = {images.begin(), images.end()},
        .tileInputs = {tileInputs.begin(), tileInputs.end()},
        .frames = {frames.begin(), frames.end()},
        .pairs = {pairs.begin(), pairs.end()},
        .outputs = reflection.outputs,
        .workgroupSize = reflection.workgroupSize,
    };
    for (const std::uint32_t block : parts.blockLists.get(reflection.blocks)) {
        layout.blocks.push_back(parts.blocks[block]);
    }

    for (const std::uint32_t buffer : parts.storageBufferLists.get(reflection.storageBuffers)) {
        layout.storageBuffers.push_back(parts.storageBuffers[buffer]);
    }

    return layout;
}

ShaderPackage::Attribute ShaderPackage::readAttribute(Cursor& index) {
    return {.location = index.readByte(), .name = index.readString(), .type = index.readString()};
}

ShaderPackage::Block ShaderPackage::readBlock(Cursor& index) {
    Block read{.name = index.readString(), .stages = index.readByte(), .slot = index.readByte(), .size = index.readWord()};
    if (read.stages == 0 || (read.stages & ~(kVertexStageBit | kFragmentStageBit | kComputeStageBit)) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    read.members = readMembers(index);
    return read;
}

ShaderPackage::StorageBuffer ShaderPackage::readStorageBuffer(Cursor& index) {
    StorageBuffer read{.name = index.readString(), .stage = index.readByte(), .slot = index.readByte(), .size = index.readWord(), .stride = index.readWord(), .access = index.readByte()};
    if (read.access > kMaxAccess) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    read.members = readMembers(index);
    return read;
}

ShaderPackage::Texture ShaderPackage::readTexture(Cursor& index) {
    return {.name = index.readString(), .stage = index.readByte(), .slot = index.readByte(), .type = index.readByte(), .sampleType = index.readByte()};
}

ShaderPackage::Sampler ShaderPackage::readSampler(Cursor& index) {
    return {.name = index.readString(), .stage = index.readByte(), .slot = index.readByte(), .type = index.readByte()};
}

// A storage image is written, or read and written, never only read.
ShaderPackage::Image ShaderPackage::readImage(Cursor& index) {
    const Image read{.name = index.readString(), .stage = index.readByte(), .slot = index.readByte(), .type = index.readByte(), .format = index.readByte(), .access = index.readByte()};
    if (read.format > kMaxImageFormat || read.access == 0 || read.access > kMaxAccess) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    return read;
}

// The sample types of a tile input are those of floats and of integers, which the format numbers as it numbers those of textures.
ShaderPackage::TileInput ShaderPackage::readTileInput(Cursor& index) {
    const std::string_view inputName = index.readString();
    const int slot = index.readByte();
    const int attachment = index.readByte();
    const std::uint8_t sampleType = index.readByte();
    const std::uint8_t multisampled = index.readByte();
    if ((sampleType != kFloatSamples && sampleType != kSignedSamples && sampleType != kUnsignedSamples) || multisampled > 1) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    return {.name = inputName, .slot = slot, .attachment = attachment, .sampleType = sampleType, .multisampled = multisampled == 1};
}

ShaderPackage::Frame ShaderPackage::readFrame(Cursor& index) {
    Frame read{.name = index.readString(), .stage = index.readByte(), .texture = index.readByte()};
    const std::uint8_t planes = index.readByte();
    if (planes > 1) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    if (planes == 1) {
        const int chroma = index.readByte();
        const int conversion = index.readByte();
        read.planes = Frame::Planes{.chroma = chroma, .conversion = conversion};
    }

    return read;
}

ShaderPackage::Pair ShaderPackage::readPair(Cursor& index) {
    return {.stage = index.readByte(), .texture = index.readByte(), .sampler = index.readByte(), .name = index.readString()};
}

std::vector<ShaderPackage::Member> ShaderPackage::readMembers(Cursor& index) {
    std::vector<Member> members;
    const std::uint16_t count = index.readShort();
    if (count > index.getRemaining() / kMemberSize) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    members.reserve(count);
    for (std::uint16_t member = 0; member < count; ++member) {
        const std::string_view memberName = index.readString();
        const std::string_view type = index.readString();
        const std::uint32_t elements = index.readWord();
        const std::uint32_t offset = index.readWord();
        const std::uint32_t stride = index.readWord();
        const std::uint8_t read = index.readByte();
        if (read > 1) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }

        members.push_back({.name = memberName, .type = type, .count = elements, .offset = offset, .stride = stride, .read = read == 1});
    }

    return members;
}

// The stages of an interface follow their order, each once with an entry point, so a stage that the interface lacks keeps an empty entry.
ShaderPackage::Interface ShaderPackage::readInterface(Cursor& index) {
    Interface interface;
    const std::uint8_t functions = index.readByte();
    int previous = -1;
    for (std::uint8_t function = 0; function < functions; ++function) {
        const std::uint8_t stage = index.readByte();
        if (stage > kComputeStage || stage <= previous) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }

        previous = stage;
        Stage& read = stage == kVertexStage ? interface.vertex : stage == kFragmentStage ? interface.fragment : interface.compute;
        read.entry = index.readString();
        read.profile = index.readString();
        if (read.entry.empty()) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }
    }

    interface.blocks = readBindings(index);
    interface.storageBuffers = readBindings(index);
    interface.textures = readBindings(index);
    interface.samplers = readBindings(index);
    interface.images = readBindings(index);
    interface.tileInputs = readBindings(index);
    const std::uint8_t names = index.readByte();
    interface.blockNames.reserve(names);
    for (std::uint8_t entry = 0; entry < names; ++entry) {
        const int slot = index.readByte();
        interface.blockNames.emplace_back(slot, index.readString());
    }

    return interface;
}

// A program holds the code of some of the targets of the package, those that run its kind and have its requirements, in the order of the targets, and each code names the sources and the interface of the stages of its kind.
ShaderPackage::Program ShaderPackage::readProgram(Cursor& index) const {
    Program program{.name = index.readString(), .program = index.readString(), .key = index.readLong(), .kind = index.readByte(), .requirements = index.readByte()};
    const bool knownRequirements = (program.requirements & ~(kSubgroupsRequirement | kMultiviewRequirement | kTileReadRequirement)) == 0;
    if (program.name.empty() || program.kind > kComputeKind || !knownRequirements || (features.size() < kMaxFeatures && (program.key >> features.size()) != 0)) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    const std::uint8_t codeCount = index.readByte();
    if (codeCount == 0 || codeCount > targets.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    program.codes.reserve(codeCount);
    auto next = targets.begin();
    for (std::uint8_t entry = 0; entry < codeCount; ++entry) {
        const std::uint8_t target = index.readByte();
        const auto found = std::find(next, targets.end(), target);
        if (found == targets.end()) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }

        next = found + 1;
        Code code{.target = target};
        if (program.kind == kRenderKind) {
            code.vertex = readSource(index, target);
            code.fragment = readSource(index, target);
        } else {
            code.compute = readSource(index, target);
        }

        code.layout = index.readWord();
        code.interfaceIndex = index.readWord();
        if (code.layout >= reflections.size() || code.interfaceIndex >= interfaces.size() || !hasStagesOf(interfaces[code.interfaceIndex], program.kind)) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }

        program.codes.push_back(code);
    }

    return program;
}

bool ShaderPackage::hasStagesOf(const Interface& described, std::uint8_t kind) noexcept {
    const bool render = !described.vertex.entry.empty() && !described.fragment.entry.empty();
    const bool compute = !described.compute.entry.empty();
    return kind == kRenderKind ? render && !compute : compute && described.vertex.entry.empty() && described.fragment.entry.empty();
}

// A stage names a source of its own target, so a device never takes the code of another language.
std::size_t ShaderPackage::readSource(Cursor& index, std::uint8_t target) const {
    const std::uint32_t source = index.readWord();
    if (source >= sources.size() || (sources[source].target != target && !(target <= 2 && sources[source].target <= 2))) {
        throw ShaderPackageError(ShaderPackageError::Problem::MissingSource);
    }

    return source;
}

std::vector<ShaderPackage::Binding> ShaderPackage::readBindings(Cursor& index) {
    std::vector<Binding> bindings;
    const std::uint8_t count = index.readByte();
    bindings.reserve(count);
    for (std::uint8_t entry = 0; entry < count; ++entry) {
        bindings.push_back({.slot = index.readByte(), .set = index.readByte(), .binding = index.readByte()});
    }

    return bindings;
}

// A part that a dictionary compressed decompresses with it, and every other part with an empty one.
std::vector<std::byte> ShaderPackage::decompress(std::span<const std::uint8_t> packed, std::size_t length, std::size_t limit, std::span<const std::byte> dictionary) {
    if (length > limit || ZSTD_getFrameContentSize(packed.data(), packed.size()) != length) {
        throw ShaderPackageError(ShaderPackageError::Problem::Code);
    }

    const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), &ZSTD_freeDCtx);
    if (!context) {
        throw std::bad_alloc();
    }

    std::vector<std::byte> plain(length);
    const std::size_t written = ZSTD_decompress_usingDict(context.get(), plain.data(), plain.size(), packed.data(), packed.size(), dictionary.data(), dictionary.size());
    if (ZSTD_isError(written) != 0 || written != length) {
        throw ShaderPackageError(ShaderPackageError::Problem::Code);
    }

    return plain;
}

// A part lies inside the area after the index and declares a size that the reader takes.
ShaderPackage::Part ShaderPackage::readPart(Cursor& index, std::uint64_t area, std::size_t limit) {
    const Part read{.offset = index.readWord(), .size = index.readWord(), .length = index.readWord()};
    if (read.offset > area || read.size > area - read.offset || read.length > limit) {
        throw ShaderPackageError(ShaderPackageError::Problem::Code);
    }

    return read;
}

std::shared_ptr<const std::vector<std::byte>> ShaderPackage::decode(const Part& part, std::size_t limit, std::span<const std::byte> dictionary) const {
    return std::make_shared<const std::vector<std::byte>>(decompress(readRange(chunkArea + part.offset, part.size), part.length, limit, dictionary));
}

// A chunk that is asked for goes to the end, behind the chunks that the package lets go of first.
std::shared_ptr<const std::vector<std::byte>> ShaderPackage::findChunk(const Part& part) const {
    const std::scoped_lock lock(decoding);
    const auto found = std::ranges::find(decoded, &part, &Decoded::part);
    if (found == decoded.end()) {
        return nullptr;
    }

    std::rotate(found, std::next(found), decoded.end());
    return decoded.back().bytes;
}

// Two threads that ask for one chunk at once may both decode it, and the first one keeps it. The chunk that decoded last stays whatever its size, and whoever holds a chunk that leaves keeps it alive.
std::shared_ptr<const std::vector<std::byte>> ShaderPackage::keepChunk(const Part& part, std::shared_ptr<const std::vector<std::byte>> bytes) const {
    const std::scoped_lock lock(decoding);
    ++decodedChunks;
    const auto found = std::ranges::find(decoded, &part, &Decoded::part);
    if (found != decoded.end()) {
        return found->bytes;
    }

    decodedBytes += bytes->size();
    decoded.push_back({.part = &part, .bytes = std::move(bytes)});
    auto kept = decoded.begin();
    while (decodedBytes > kMaxKeptBytes && std::next(kept) != decoded.end()) {
        decodedBytes -= kept->bytes->size();
        ++kept;
    }

    decoded.erase(decoded.begin(), kept);
    return decoded.back().bytes;
}

std::shared_ptr<const std::vector<std::byte>> ShaderPackage::getSourceDictionary(std::size_t index) const {
    const std::uint8_t dictionary = chunks[sources.at(index).chunk].dictionary;
    if (dictionary == 0) {
        return nullptr;
    }

    const std::size_t place = dictionary - 1U;
    {
        const std::scoped_lock lock(decoding);
        if (decodedDictionaries[place]) {
            return decodedDictionaries[place];
        }
    }

    std::shared_ptr<const std::vector<std::byte>> plain = decode(dictionaries[place], kMaxDictionaryLength, {});
    const std::scoped_lock lock(decoding);
    if (!decodedDictionaries[place]) {
        decodedDictionaries[place] = std::move(plain);
    }

    return decodedDictionaries[place];
}

ShaderPackage::SourceBytes ShaderPackage::getSource(std::size_t index) const {
    const Source& source = sources.at(index);
    const Part& part = chunks[source.chunk].part;
    std::shared_ptr<const std::vector<std::byte>> plain = findChunk(part);

    // The dictionary is read only for a chunk that the package does not keep.
    if (!plain) {
        const std::shared_ptr<const std::vector<std::byte>> dictionary = getSourceDictionary(index);
        plain = keepChunk(part, decode(part, kMaxChunkLength, dictionary ? std::span<const std::byte>(*dictionary) : std::span<const std::byte>()));
    }

    const std::span<const std::byte> all(*plain);
    return {.chunk = std::move(plain), .code = all.subspan(source.offset, source.size), .library = all.subspan(source.offset + source.size, source.librarySize)};
}

std::size_t ShaderPackage::getDecodedChunkCount() const {
    const std::scoped_lock lock(decoding);
    return decodedChunks;
}

void ShaderPackage::letGo() const noexcept {
    const std::scoped_lock lock(decoding);
    std::ranges::fill(decodedDictionaries, nullptr);
    decoded.clear();
    decodedBytes = 0;
}

const std::vector<ShaderPackage::Range>& ShaderPackage::getRanges() const {
    const std::scoped_lock lock(decoding);
    if (ranges.empty()) {
        ranges = findRanges(reader->getSize());
    }

    return ranges;
}

// A part belongs to a target while the programs of no other target read it, as those of the Metal targets share theirs.
std::vector<ShaderPackage::Range> ShaderPackage::findRanges(std::uint64_t fileSize) const {
    std::vector<std::set<std::uint8_t>> chunkTargets(chunks.size());
    for (const Program& program : programs) {
        for (const Code& code : program.codes) {
            const std::vector<std::size_t> used = program.kind == kComputeKind ? std::vector{code.compute} : std::vector{code.vertex, code.fragment};
            for (const std::size_t source : used) {
                chunkTargets[sources[source].chunk].insert(code.target);
            }
        }
    }

    std::vector<std::set<std::uint8_t>> dictionaryTargets(dictionaries.size());
    std::vector<Range> pieces{{.offset = 0, .size = chunkArea}};
    const auto add = [this, &pieces](const Part& part, const std::set<std::uint8_t>& targetsOfPart) { pieces.push_back({.offset = chunkArea + part.offset, .size = part.size, .target = targetsOfPart.size() == 1 ? std::optional(*targetsOfPart.begin()) : std::nullopt}); };
    for (std::size_t index = 0; index < chunks.size(); ++index) {
        add(chunks[index].part, chunkTargets[index]);
        if (chunks[index].dictionary > 0) {
            dictionaryTargets[chunks[index].dictionary - 1U].insert(chunkTargets[index].begin(), chunkTargets[index].end());
        }
    }

    for (std::size_t index = 0; index < dictionaries.size(); ++index) {
        add(dictionaries[index], dictionaryTargets[index]);
    }

    // Bytes that no part names belong to every target, so the ranges cover the file whatever its parts leave out or share.
    std::ranges::sort(pieces, {}, &Range::offset);
    std::vector<Range> joined;
    std::uint64_t end = 0;
    // clang-format off
    const auto join = [&joined, &end](std::uint64_t next, const std::optional<std::uint8_t>& target) {
        if (next <= end) {
            return;
        }

        if (!joined.empty() && joined.back().target == target) {
            joined.back().size += next - end;
        } else {
            joined.push_back({.offset = end, .size = next - end, .target = target});
        }

        end = next;
    };
    // clang-format on

    for (const Range& piece : pieces) {
        join(piece.offset, std::nullopt);
        join(piece.offset + piece.size, piece.target);
    }

    join(fileSize, std::nullopt);
    return joined;
}

bool ShaderPackage::isWaiting(std::optional<std::uint8_t> target) const {
    bool waiting = false;
    for (const Range& range : getRanges()) {
        const std::uint64_t start = std::max(range.offset, chunkArea);
        const std::uint64_t end = range.offset + range.size;
        if (end > start && (!target || !range.target || range.target == target)) {
            waiting = reader->isRangeWaiting(start, end - start) || waiting;
        }
    }

    return waiting;
}

void ShaderPackage::checkCode(std::optional<std::uint8_t> target) const {
    // A read of no bytes past the index fails as any read of the code would, and needs no byte that a package cut to one graphics API may lack.
    static_cast<void>(reader->read(chunkArea, {}));
    if (!target) {
        return;
    }

    const std::vector<Range>& known = getRanges();
    const auto code = std::ranges::find(known, target, &Range::target);
    if (code != known.end()) {
        std::array<std::uint8_t, 1> first{};
        reader->readExactly(code->offset, first);
    }
}

// A property keeps the numbers of its range only when its flags give it one, and its flags hold no bit that the format does not know.
ShaderPackage::Property ShaderPackage::readProperty(Cursor& index) {
    Property read{.name = index.readString()};
    const std::uint8_t flags = index.readByte();
    if ((flags & ~(Property::kColorFlag | Property::kRangeFlag)) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    read.color = (flags & Property::kColorFlag) != 0;
    read.ranged = (flags & Property::kRangeFlag) != 0;
    if (read.ranged) {
        read.minimum = std::bit_cast<float>(index.readWord());
        read.maximum = std::bit_cast<float>(index.readWord());
        if (!std::isfinite(read.minimum) || !std::isfinite(read.maximum) || read.minimum >= read.maximum) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }
    }

    const std::uint8_t options = index.readByte();
    read.options.reserve(options);
    for (std::uint8_t option = 0; option < options; ++option) {
        read.options.push_back(index.readString());
    }

    read.unit = index.readString();
    read.group = index.readString();
    return read;
}

std::vector<std::string_view> ShaderPackage::getFeatureNames(std::uint64_t key) const {
    std::vector<std::string_view> names;
    for (std::size_t feature = 0; feature < features.size(); ++feature) {
        if ((key & (std::uint64_t{1} << feature)) != 0) {
            names.emplace_back(features[feature].name);
        }
    }

    return names;
}

} // namespace haylen::graphics
