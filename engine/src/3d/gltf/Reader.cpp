#include "haylen/3d/gltf/Reader.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/gltf/BufferTrimmer.hpp"
#include "3d/gltf/DataValidator.hpp"
#include "3d/gltf/Diagnostics.hpp"
#include "3d/gltf/DocumentParser.hpp"
#include "3d/gltf/DracoDecoder.hpp"
#include "3d/gltf/ExtensionVisitor.hpp"
#include "3d/gltf/GlbContainer.hpp"
#include "3d/gltf/LinkValidator.hpp"
#include "3d/gltf/MeshSource.hpp"
#include "3d/gltf/MeshoptDecoder.hpp"
#include "3d/gltf/PointSource.hpp"
#include "3d/gltf/UriResolver.hpp"
#include "3d/gltf/ValueMeter.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::gltf {

using Problem = ReadError::Problem;

Reader::Reader(const io::Package* source, Limits value, std::shared_ptr<const ExtensionSet> added) : package(source), limits(value), extensions(std::move(added)) {}

Reader::Reader(Reader&&) noexcept = default;
Reader& Reader::operator=(Reader&&) noexcept = default;
Reader::~Reader() = default;

Reader Reader::open(const io::Package& package, std::string_view path, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    if (!package.assetExists(path)) {
        Diagnostics(std::string(path)).refuse(Problem::MissingFile, "is not in the content folder of the package", "Check the path of the model, which is relative to the content folder.");
    }

    return open(package, path, package.openAssetReader(path), limits, std::move(extensions));
}

Reader Reader::open(const io::Package& package, std::string_view path, std::shared_ptr<io::PackageReader> source, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    Reader reader(&package, limits, std::move(extensions));
    reader.document.file = std::string(path);
    const Diagnostics diagnostics(reader.document.file);
    reader.file = std::move(source);
    const std::uint64_t size = reader.file->getSize();
    std::array<std::uint8_t, 4> head{};
    const std::size_t headSize = reader.file->read(0, head);
    if (GlbContainer::isGlb(std::span(head.data(), headSize))) {
        // clang-format off
        const GlbContainer::Layout layout = GlbContainer::parse(size, [&reader](std::uint64_t offset, std::span<std::uint8_t> target) {
            reader.file->readExactly(offset, target);
        }, limits.maxJsonBytes, diagnostics);
        // clang-format on
        std::string json(static_cast<std::size_t>(layout.json.length), '\0');
        reader.file->readExactly(layout.json.offset, std::span(reinterpret_cast<std::uint8_t*>(json.data()), json.size()));
        reader.hasBinary = layout.binary.has_value();
        if (layout.binary) {
            reader.binaryOffset = layout.binary->offset;
            reader.binaryLength = layout.binary->length;
        }

        reader.parseDocument(json, true, true);
        return reader;
    }

    if (size > limits.maxJsonBytes) {
        diagnostics.exceed("maxJsonBytes", limits.maxJsonBytes, "holds " + std::to_string(size) + " bytes of JSON", "Save the model as a GLB file, or keep its buffers in files beside it");
    }

    std::string json(static_cast<std::size_t>(size), '\0');
    reader.file->readExactly(0, std::span(reinterpret_cast<std::uint8_t*>(json.data()), json.size()));
    reader.file.reset();
    reader.parseDocument(json, false, true);
    return reader;
}

Reader Reader::open(std::span<const std::uint8_t> bytes, std::string_view name, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    return openBytes(nullptr, bytes, name, limits, std::move(extensions));
}

Reader Reader::open(const io::Package& package, std::string_view path, std::span<const std::uint8_t> bytes, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    return openBytes(&package, bytes, path, limits, std::move(extensions));
}

// Bytes in memory read the files beside them only through a package that holds them.
Reader Reader::openBytes(const io::Package* package, std::span<const std::uint8_t> bytes, std::string_view name, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    Reader reader(package, limits, std::move(extensions));
    const bool filesAllowed = package != nullptr;
    reader.document.file = std::string(name);
    const Diagnostics diagnostics(reader.document.file);
    if (GlbContainer::isGlb(bytes)) {
        // clang-format off
        const GlbContainer::Layout layout = GlbContainer::parse(bytes.size(), [bytes](std::uint64_t offset, std::span<std::uint8_t> target) {
            std::ranges::copy(bytes.subspan(static_cast<std::size_t>(offset), target.size()), target.begin());
        }, limits.maxJsonBytes, diagnostics);
        // clang-format on
        const std::span<const std::uint8_t> json = bytes.subspan(static_cast<std::size_t>(layout.json.offset), static_cast<std::size_t>(layout.json.length));
        reader.memory = bytes;
        reader.hasBinary = layout.binary.has_value();
        if (layout.binary) {
            reader.binaryOffset = layout.binary->offset;
            reader.binaryLength = layout.binary->length;
        }

        reader.parseDocument(std::string_view(reinterpret_cast<const char*>(json.data()), json.size()), true, filesAllowed);
        return reader;
    }

    if (bytes.size() > limits.maxJsonBytes) {
        diagnostics.exceed("maxJsonBytes", limits.maxJsonBytes, "holds " + std::to_string(bytes.size()) + " bytes of JSON", "Send the model as a GLB file");
    }

    reader.parseDocument(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), false, filesAllowed);
    return reader;
}

Document Reader::read(const io::Package& package, std::string_view path, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    Reader reader = open(package, path, limits, std::move(extensions));
    reader.loadResources();
    return reader.finish();
}

Document Reader::read(std::span<const std::uint8_t> bytes, std::string_view name, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    Reader reader = open(bytes, name, limits, std::move(extensions));
    reader.loadResources();
    return reader.finish();
}

Document Reader::read(const io::Package& package, std::string_view path, std::span<const std::uint8_t> bytes, Limits limits, std::shared_ptr<const ExtensionSet> extensions) {
    Reader reader = open(package, path, bytes, limits, std::move(extensions));
    reader.loadResources();
    return reader.finish();
}

void Reader::parseDocument(std::string_view text, bool glb, bool filesAllowed) {
    const Diagnostics diagnostics(document.file);

    // A text document starts with an object, after white space and the byte order mark that some tools write.
    std::string_view start = text;
    if (start.starts_with("\xEF\xBB\xBF")) {
        start.remove_prefix(3);
    }

    const std::size_t first = start.find_first_not_of(" \t\r\n");
    if (!glb && (first == std::string_view::npos || start[first] != '{')) {
        diagnostics.refuse(Problem::NotGltf, "is neither a GLB file nor the JSON text of a glTF file", "Name a \".glb\" or \".gltf\" file.");
    }

    core::Json root;
    try {
        root = core::JsonValidator::parse(text, document.file, limits.maxJsonDepth);
    } catch (const std::invalid_argument& error) {
        throw ReadError(Problem::InvalidJson, error.what());
    }

    const DocumentParser::Source source{
        .glb = glb,
        .binaryLength = hasBinary ? std::optional(binaryLength) : std::nullopt,
        .directory = std::string(io::Path::directory(document.file)),
        .filesAllowed = filesAllowed,
        .extensions = extensions.get(),
    };
    const Diagnostics named(std::move(document.file));
    document = DocumentParser::parse(root, source, limits, named);
    LinkValidator::validate(document, limits, Diagnostics(document.file));
}

std::vector<std::string> Reader::getExternalFiles() const {
    std::vector<std::string> files;
    std::set<std::string_view> named;
    // clang-format off
    const auto add = [&files, &named](Buffer::Storage storage, const std::string& path) {
        if (storage == Buffer::Storage::File && named.insert(path).second) {
            files.push_back(path);
        }
    };
    // clang-format on
    for (const Buffer& buffer : document.buffers) {
        add(buffer.storage, buffer.path);
    }

    for (const Image& image : document.images) {
        add(image.storage, image.path);
    }

    for (const Video& video : document.videos) {
        add(video.storage, video.path);
    }

    for (const LightProfile& profile : document.lightProfiles) {
        add(profile.storage, profile.path);
    }

    for (const AudioClip& clip : document.audioClips) {
        add(clip.storage, clip.path);
    }

    for (const Material& material : document.materials) {
        if (material.shader) {
            add(Buffer::Storage::File, material.shader->path);
        }
    }

    return files;
}

void Reader::loadResources() {
    loadResources(InPlace{});
}

// The images and the meshes find their places first, so the buffers read only what is left.
void Reader::loadResources(InPlace left) {
    if (loaded) {
        return;
    }

    noteAwaited();
    const bool inFiles = package != nullptr && memory.empty();
    if (left.images && file != nullptr) {
        placeImages();
    }

    // Only the reader of an extension knows which bytes and meshes its data names, so a file that one reads loads whole.
    const bool whole = hasReaders();
    if ((left.meshes || left.points) && inFiles && !whole) {
        placeGeometry(left);
    }

    if ((left.images || left.meshes || left.points) && inFiles && !whole) {
        loadBufferRanges();
    } else {
        for (std::size_t index = 0; index < document.buffers.size(); ++index) {
            loadBuffer(index);
        }
    }

    for (std::size_t index = 0; index < document.images.size(); ++index) {
        loadImage(document.images[index], index, left.images && inFiles);
    }

    for (std::size_t index = 0; index < document.videos.size(); ++index) {
        loadVideo(document.videos[index], index);
    }

    for (std::size_t index = 0; index < document.lightProfiles.size(); ++index) {
        loadLightProfile(document.lightProfiles[index], index);
    }

    for (std::size_t index = 0; index < document.audioClips.size(); ++index) {
        loadAudioClip(document.audioClips[index], index);
    }

    for (std::size_t index = 0; index < document.materials.size(); ++index) {
        if (document.materials[index].shader) {
            loadShader(*document.materials[index].shader, index);
        }
    }

    file.reset();
    memory = {};
    loaded = true;
}

Document Reader::finish(Empty empty) {
    loadResources();
    const Diagnostics diagnostics(document.file);
    ValueMeter meter(limits, diagnostics);
    MeshoptDecoder::decode(document, meter, diagnostics);
    const std::vector<double> compressionSteps = DracoDecoder::decode(document, limits, meter, diagnostics);
    if (hasReaders()) {
        ExtensionVisitor::visit(document, limits, *extensions, diagnostics);
    }

    if (empty == Empty::Zeros) {
        checkAwaited(diagnostics);
    }

    DataValidator::validate(document, limits, meter, diagnostics, compressionSteps, usesAdded() ? empty : Empty::Zeros);
    return std::move(document);
}

bool Reader::usesAdded() const noexcept {
    return extensions != nullptr && std::ranges::any_of(document.extensionsUsed, [this](const std::string& name) { return extensions->find(name) != nullptr; });
}

bool Reader::hasReaders() const noexcept {
    // clang-format off
    return extensions != nullptr && std::ranges::any_of(document.extensionsUsed, [this](const std::string& name) {
        const ExtensionSet::Entry* entry = extensions->find(name);
        return entry != nullptr && entry->reader != nullptr;
    });
    // clang-format on
}

// The meshes that stay in their file take the views from their accessors, so the file tells before that which ones hold no bytes. SPZ brings those of its primitives, and Draco the indices and the attributes that its data holds.
void Reader::noteAwaited() {
    if (extensions == nullptr) {
        return;
    }

    std::vector<bool> packed(document.accessors.size(), false);
    for (const Mesh& mesh : document.meshes) {
        for (const Mesh::Primitive& primitive : mesh.primitives) {
            const bool splats = primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView;
            if (!primitive.draco && !splats) {
                continue;
            }

            for (const Mesh::Attribute& attribute : primitive.attributes) {
                if (splats || std::ranges::binary_search(primitive.draco->attributes, attribute.name, {}, &Mesh::Primitive::Draco::Attribute::name)) {
                    packed[attribute.accessor] = true;
                }
            }

            if (primitive.indices) {
                packed[*primitive.indices] = true;
            }
        }
    }

    for (std::size_t index = 0; index < document.accessors.size(); ++index) {
        const Accessor& accessor = document.accessors[index];
        if (!packed[index] && !accessor.bufferView && !accessor.sparse) {
            awaited.push_back(index);
        }
    }
}

// Without its extension the file has no other bytes for the accessor, whose zeros would show nothing or a damaged mesh.
void Reader::checkAwaited(const Diagnostics& diagnostics) const {
    // clang-format off
    const bool waits = std::ranges::any_of(awaited, [this](std::size_t index) {
        const Accessor& accessor = document.accessors[index];
        return !accessor.bufferView && !accessor.sparse;
    });
    if (!waits) {
        return;
    }

    const auto later = std::ranges::find_if(document.extensionsRequired, [this](const std::string& name) {
        const ExtensionSet::Entry* entry = extensions->find(name);
        return entry != nullptr && entry->readsLater;
    });
    // clang-format on
    if (later != document.extensionsRequired.end()) {
        diagnostics.refuse(Problem::UnsupportedExtension, std::format("holds data that only the \"read\" function of the extension \"{}\" unpacks, which runs for the functions of \"haylen.gltf\" alone", *later), "Read the file with \"gltf.read\", or add the extension with a reader in the engine part of a plugin, which runs for models too.");
    }
}

void Reader::loadBuffer(std::size_t index) {
    Buffer& buffer = document.buffers[index];
    const Diagnostics diagnostics(document.file);
    const std::string owner = Diagnostics::item("buffer", index);
    switch (buffer.storage) {
    case Buffer::Storage::Glb:
        buffer.data.resize(static_cast<std::size_t>(buffer.byteLength));
        if (file) {
            file->readExactly(binaryOffset, buffer.data);
        } else {
            std::ranges::copy(memory.subspan(static_cast<std::size_t>(binaryOffset), buffer.data.size()), buffer.data.begin());
        }
        break;
    case Buffer::Storage::DataUri: {
        const UriResolver::DataUri data = UriResolver::parseDataUri(buffer.uri, owner, diagnostics);
        buffer.data = UriResolver::decodeDataUri(data, limits.maxDataUriBytes, owner, diagnostics);
        buffer.uri.clear();
        if (buffer.data.size() < buffer.byteLength) {
            diagnostics.invalid(Problem::ResourceTooShort, "the \"data:\" URI of " + owner + " holds " + std::to_string(buffer.data.size()) + " bytes, fewer than the " + std::to_string(buffer.byteLength) + " bytes of the buffer");
        }

        buffer.data.resize(static_cast<std::size_t>(buffer.byteLength));
        break;
    }
    case Buffer::Storage::File: {
        const std::shared_ptr<io::PackageReader> source = openFile(buffer.path, owner, buffer.byteLength);
        buffer.data.resize(static_cast<std::size_t>(buffer.byteLength));
        source->readExactly(0, buffer.data);
        break;
    }
    case Buffer::Storage::Decoded:
        buffer.data.assign(static_cast<std::size_t>(buffer.byteLength), 0);
        break;
    case Buffer::Storage::BufferView:
    case Buffer::Storage::Extension:
        break;
    }
}

void Reader::loadBufferRanges() {
    std::vector<std::shared_ptr<io::PackageReader>> files;
    for (std::size_t index = 0; index < document.buffers.size(); ++index) {
        files.push_back(openBuffer(index));
    }

    const std::vector<std::vector<BufferTrimmer::Range>> ranges = BufferTrimmer::trim(document);
    for (std::size_t index = 0; index < document.buffers.size(); ++index) {
        if (files[index]) {
            MeshSource::readRanges({.reader = files[index], .offset = getBufferOffset(index)}, ranges[index], document.buffers[index]);
        } else {
            loadBuffer(index);
        }
    }
}

std::shared_ptr<io::PackageReader> Reader::openBuffer(std::size_t index) const {
    const Buffer& buffer = document.buffers[index];
    if (buffer.storage == Buffer::Storage::Glb) {
        return file;
    }

    return buffer.storage == Buffer::Storage::File ? openFile(buffer.path, Diagnostics::item("buffer", index), buffer.byteLength) : nullptr;
}

std::uint64_t Reader::getBufferOffset(std::size_t index) const noexcept {
    return document.buffers[index].storage == Buffer::Storage::Glb ? binaryOffset : 0;
}

void Reader::placeImages() {
    for (Image& image : document.images) {
        if (!image.bufferView) {
            continue;
        }

        const BufferView& view = document.bufferViews[*image.bufferView];
        std::array<std::uint8_t, kKtxSignature.size()> head{};
        if (document.buffers[view.buffer].storage != Buffer::Storage::Glb || view.compression || view.byteLength < head.size()) {
            continue;
        }

        file->readExactly(binaryOffset + view.byteOffset, head);
        if (holds(head, 0, kKtxSignature)) {
            image.place = {.file = file, .offset = binaryOffset + view.byteOffset, .length = view.byteLength};
        }
    }
}

// The behavior graphs of a file name its meshes and hear the presses on their triangles, so a file with graphs loads its meshes whole.
void Reader::placeGeometry(InPlace left) {
    const MeshSource::Finer finer = left.meshes && document.behaviors.empty() ? MeshSource::findFiner(document) : MeshSource::Finer{};
    std::vector<Mesh::Primitive*> clouds;
    for (Mesh& mesh : document.meshes) {
        for (Mesh::Primitive& primitive : mesh.primitives) {
            if (left.points && PointSource::holds(document, primitive)) {
                clouds.push_back(&primitive);
            }
        }
    }

    if (finer.meshes.empty() && clouds.empty()) {
        return;
    }

    std::vector<MeshSource::File> files;
    for (std::size_t index = 0; index < document.buffers.size(); ++index) {
        files.push_back({.reader = openBuffer(index), .offset = getBufferOffset(index)});
    }

    for (Mesh::Primitive* primitive : clouds) {
        primitive->octree->source = std::make_shared<const PointSource>(document, *primitive, files);
    }

    if (!finer.meshes.empty()) {
        const auto source = std::make_shared<const MeshSource>(document, finer.levels, std::move(files), limits);
        for (const std::size_t mesh : finer.meshes) {
            document.meshes[mesh].source = source;
        }
    }

    MeshSource::release(document);
}

void Reader::loadImageFile(Image& image, const std::string& owner, bool left) {
    if (left) {
        requireFile(image.path, owner);
        std::shared_ptr<io::PackageReader> source = package->openAssetReader(image.path);
        std::array<std::uint8_t, kKtxSignature.size()> head{};
        if (source->getSize() >= head.size()) {
            source->readExactly(0, head);
        }

        if (holds(head, 0, kKtxSignature)) {
            image.place = {.file = source, .offset = 0, .length = source->getSize()};
            return;
        }
    }

    image.data = readFile(image.path, owner, "maxImageBytes", limits.maxImageBytes);
}

void Reader::loadImage(Image& image, std::size_t index, bool left) {
    const Diagnostics diagnostics(document.file);
    const std::string owner = Diagnostics::item("image", index);
    if (image.storage == Buffer::Storage::DataUri) {
        const UriResolver::DataUri data = UriResolver::parseDataUri(image.uri, owner, diagnostics);
        image.data = UriResolver::decodeDataUri(data, limits.maxDataUriBytes, owner, diagnostics);
        image.uri.clear();
    } else if (image.storage == Buffer::Storage::File) {
        loadImageFile(image, owner, left);
    }

    // The bytes of an image tell its format, which must be the format the file names for it, besides the KTX2 texture that the build of the app encodes a file of the package into at the path of the file.
    const std::string detected(image.place ? "image/ktx2" : detectMimeType(document.getImageBytes(index)));
    if (image.storage == Buffer::Storage::File && detected == "image/ktx2") {
        image.mimeType = detected;
    }

    if (!detected.empty() && !image.mimeType.empty() && detected != image.mimeType) {
        diagnostics.invalid(Problem::InvalidImage, owner + " is named \"" + image.mimeType + "\" but holds an image of the type \"" + detected + "\"");
    }

    if (image.mimeType.empty()) {
        image.mimeType = detected;
    }
}

// A video in a file streams while it plays, so the reader only checks that the package holds the file.
void Reader::loadVideo(Video& video, std::size_t index) {
    const Diagnostics diagnostics(document.file);
    const std::string owner = Diagnostics::item("video", index);
    if (video.storage == Buffer::Storage::DataUri) {
        const UriResolver::DataUri data = UriResolver::parseDataUri(video.uri, owner, diagnostics);
        video.data = UriResolver::decodeDataUri(data, limits.maxDataUriBytes, owner, diagnostics);
        video.uri.clear();
    } else if (video.storage == Buffer::Storage::File) {
        requireFile(video.path, owner);
    }
}

void Reader::loadLightProfile(LightProfile& profile, std::size_t index) {
    const Diagnostics diagnostics(document.file);
    const std::string owner = Diagnostics::item("light profile", index);
    if (profile.storage == Buffer::Storage::DataUri) {
        const UriResolver::DataUri data = UriResolver::parseDataUri(profile.uri, owner, diagnostics);
        profile.data = UriResolver::decodeDataUri(data, limits.maxDataUriBytes, owner, diagnostics);
        profile.uri.clear();
    } else if (profile.storage == Buffer::Storage::File) {
        profile.data = readFile(profile.path, owner, "maxLightProfileBytes", limits.maxLightProfileBytes);
    }
}

void Reader::loadShader(Material::Shader& shader, std::size_t material) {
    shader.data = readFile(shader.path, "the shader of " + Diagnostics::item("material", material), "maxShaderBytes", limits.maxShaderBytes);
}

void Reader::loadAudioClip(AudioClip& clip, std::size_t index) {
    const Diagnostics diagnostics(document.file);
    const std::string owner = Diagnostics::item("sound", index);
    if (clip.storage == Buffer::Storage::DataUri) {
        const UriResolver::DataUri data = UriResolver::parseDataUri(clip.uri, owner, diagnostics);
        clip.data = UriResolver::decodeDataUri(data, limits.maxDataUriBytes, owner, diagnostics);
        clip.uri.clear();
    } else if (clip.storage == Buffer::Storage::File) {
        clip.data = readFile(clip.path, owner, "maxAudioBytes", limits.maxAudioBytes);
    }
}

void Reader::requireFile(const std::string& path, const std::string& owner) const {
    if (!package->assetExists(path)) {
        Diagnostics(document.file).refuse(Problem::MissingFile, "names the file \"" + path + "\" for " + owner + ", which the content folder of the package lacks", "Put the file beside the model, or export the model as a GLB file.");
    }
}

std::shared_ptr<io::PackageReader> Reader::openFile(const std::string& path, const std::string& owner, std::uint64_t needed) const {
    requireFile(path, owner);
    std::shared_ptr<io::PackageReader> reader = package->openAssetReader(path);
    if (reader->getSize() < needed) {
        Diagnostics(document.file).invalid(Problem::ResourceTooShort, "the file \"" + path + "\" of " + owner + " holds " + std::to_string(reader->getSize()) + " bytes, fewer than the " + std::to_string(needed) + " bytes of the buffer");
    }

    return reader;
}

std::vector<std::uint8_t> Reader::readFile(const std::string& path, const std::string& owner, std::string_view limit, std::uint64_t maxBytes) {
    const std::shared_ptr<io::PackageReader> reader = openFile(path, owner, 0);
    const std::uint64_t size = reader->getSize();
    const std::string named = "names the file \"" + path + "\" of " + std::to_string(size) + " bytes for " + owner;
    if (size > maxBytes) {
        Diagnostics(document.file).exceed(limit, maxBytes, named, "Make the file smaller");
    }

    if (size > limits.maxFileBytes - fileBytes) {
        Diagnostics(document.file).exceed("maxFileBytes", limits.maxFileBytes, named + " after too many bytes of other files", "Name each file once and make the files smaller");
    }

    fileBytes += size;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    reader->readExactly(0, bytes);
    return bytes;
}

std::string_view Reader::detectMimeType(std::span<const std::uint8_t> bytes) noexcept {
    constexpr std::array<std::uint8_t, 8> kPng{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (bytes.size() >= kPng.size() && std::ranges::equal(bytes.first(kPng.size()), kPng)) {
        return "image/png";
    }

    if (bytes.size() >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) {
        return "image/jpeg";
    }

    if (holds(bytes, 0, "RIFF") && holds(bytes, 8, "WEBP")) {
        return "image/webp";
    }

    if (holds(bytes, 0, kKtxSignature)) {
        return "image/ktx2";
    }

    return {};
}

bool Reader::holds(std::span<const std::uint8_t> bytes, std::size_t offset, std::string_view text) noexcept {
    if (bytes.size() < offset + text.size()) {
        return false;
    }

    for (std::size_t index = 0; index < text.size(); ++index) {
        if (bytes[offset + index] != static_cast<std::uint8_t>(text[index])) {
            return false;
        }
    }

    return true;
}

} // namespace haylen::gltf
