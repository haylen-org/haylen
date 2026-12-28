#include "3d/gltf/DocumentParser3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <limits>
#include <set>
#include <utility>

#include "3d/gltf/AudioGraphParser3D.hpp"
#include "3d/gltf/BehaviorParser3D.hpp"
#include "3d/gltf/FormatNames3D.hpp"
#include "3d/gltf/UriResolver3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::gltf {

using Problem = GltfReadError3D::Problem;

DocumentParser3D::DocumentParser3D(const core::Json& documentRoot, const Source& documentSource, const GltfLimits3D& readerLimits, const Diagnostics3D& documentDiagnostics) : root(documentRoot), source(documentSource), limits(readerLimits), diagnostics(documentDiagnostics) {}

GltfDocument3D DocumentParser3D::parse(const core::Json& root, const Source& source, const GltfLimits3D& limits, const Diagnostics3D& diagnostics) {
    if (!root.is_object()) {
        diagnostics.invalid(Problem::WrongType, "its JSON holds " + std::string(describeType(root)) + " where an object belongs");
    }

    DocumentParser3D parser(root, source, limits, diagnostics);
    parser.document.file = diagnostics.getFile();

    // The version and the extensions come first, so a file that needs a newer reader or an extension it lacks says so before any rule of its objects.
    parser.readAsset();
    parser.readExtensionLists();

    // clang-format off
    const auto count = [&parser](std::string_view key) {
        const core::Json* list = parser.find(parser.root, key);
        return list != nullptr && list->is_array() ? list->size() : std::size_t{0};
    };
    // clang-format on
    parser.counts = {
        .accessors = count("accessors"),
        .animations = count("animations"),
        .buffers = count("buffers"),
        .bufferViews = count("bufferViews"),
        .cameras = count("cameras"),
        .lights = 0,
        .images = count("images"),
        .materials = count("materials"),
        .meshes = count("meshes"),
        .nodes = count("nodes"),
        .samplers = count("samplers"),
        .scenes = count("scenes"),
        .skins = count("skins"),
        .textures = count("textures"),
    };

    if (const core::Json* lights = parser.findDocumentExtension(FormatNames3D::kLightsPunctual)) {
        const core::Json* list = parser.find(*lights, "lights");
        parser.counts.lights = list != nullptr && list->is_array() ? list->size() : 0;
    }

    if (const core::Json* profiles = parser.findDocumentExtension(FormatNames3D::kLightProfiles)) {
        const core::Json* list = parser.find(*profiles, "lights");
        parser.counts.lightProfiles = list != nullptr && list->is_array() ? list->size() : 0;
    }

    if (const core::Json* videos = parser.findDocumentExtension(FormatNames3D::kTextureVideo)) {
        const core::Json* list = parser.find(*videos, "videos");
        parser.counts.videos = list != nullptr && list->is_array() ? list->size() : 0;
    }

    const core::Json* audio = parser.findDocumentExtension(FormatNames3D::kAudioEmitter);
    if (audio != nullptr) {
        // clang-format off
        const auto countAudio = [&parser, audio](std::string_view key) {
            const core::Json* list = parser.find(*audio, key);
            return list != nullptr && list->is_array() ? list->size() : std::size_t{0};
        };
        // clang-format on
        parser.counts.audioClips = countAudio("audio");
        parser.counts.audioSources = countAudio("sources");
        parser.counts.audioEmitters = countAudio("emitters");
    }

    if (const core::Json* packets = parser.findDocumentExtension(FormatNames3D::kXmp)) {
        const core::Json* list = parser.find(*packets, "packets");
        parser.counts.xmpPackets = list != nullptr && list->is_array() ? list->size() : 0;
    }

    if (const core::Json* variants = parser.findDocumentExtension(FormatNames3D::kMaterialsVariants)) {
        const core::Json* list = parser.find(*variants, "variants");
        parser.counts.variants = list != nullptr && list->is_array() ? list->size() : 0;
    }

    parser.readBuffers();
    parser.readBufferViews();
    parser.readAccessors();
    parser.readImages();
    parser.readVideos();
    parser.readSamplers();
    parser.readTextures();
    parser.readMaterials();
    parser.readMeshes();
    parser.readNodes();
    parser.readSkins();
    parser.readCameras();
    parser.readLights();
    parser.readImageLights();
    parser.readLightProfiles();
    if (audio != nullptr) {
        const std::string holder = Diagnostics3D::key(FormatNames3D::kAudioEmitter, "the document");
        parser.readAudioClips(*audio, holder);
        parser.readAudioSources(*audio, holder);
        parser.readAudioEmitters(*audio, holder);
    }

    parser.readAudioGraphs();
    parser.readVariants();
    parser.readBehaviors();
    parser.readAnimations();
    parser.readScenes();
    parser.document.scene = parser.readOptionalIndex(root, "scene", "the document", parser.counts.scenes, "scene");
    parser.readXmpPackets();
    parser.document.extras = parser.readExtras(root);
    parser.document.extensions = parser.readExtensions(root, "the document");
    return std::move(parser.document);
}

void DocumentParser3D::readAsset() {
    const core::Json* asset = find(root, "asset");
    if (asset == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, "it lacks the key \"asset\", which names the version of glTF it follows");
    }

    const std::string owner = "the asset";
    if (!asset->is_object()) {
        wrongType("asset", "the document", "an object");
    }

    // clang-format off
    const auto parseVersion = [this, &owner](std::string_view key, const std::string& text) {
        const std::size_t dot = text.find('.');
        const bool digits = dot != std::string::npos && dot > 0 && dot + 1 < text.size() && std::ranges::all_of(text, [](char character) { return character == '.' || (character >= '0' && character <= '9'); });
        if (!digits || text.find('.', dot + 1) != std::string::npos || text.size() > 20) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds \"" + text + "\", which is not a version such as \"2.0\"");
        }

        return std::pair(std::stoull(text.substr(0, dot)), std::stoull(text.substr(dot + 1)));
    };
    // clang-format on

    document.asset.version = readString(*asset, "version", owner);
    const auto version = parseVersion("version", document.asset.version);
    if (version.first != 2) {
        diagnostics.refuse(Problem::UnsupportedVersion, "follows glTF " + document.asset.version + ", while Haylen reads glTF 2.0", "Export the model as glTF 2.0.");
    }

    if (const std::optional<std::string> minVersion = readOptionalString(*asset, "minVersion", owner)) {
        document.asset.minVersion = *minVersion;
        const auto minimum = parseVersion("minVersion", *minVersion);
        if (minimum > version) {
            diagnostics.invalid(Problem::InvalidValue, "the oldest version that reads it, " + *minVersion + ", is newer than the version it follows, " + document.asset.version);
        }

        if (minimum.first != 2 || minimum.second > 0) {
            diagnostics.refuse(Problem::UnsupportedVersion, "needs a reader of glTF " + *minVersion + ", while Haylen reads glTF 2.0", "Export the model as glTF 2.0.");
        }
    }

    document.asset.generator = readOptionalString(*asset, "generator", owner).value_or("");
    document.asset.copyright = readOptionalString(*asset, "copyright", owner).value_or("");
    document.asset.extras = readExtras(*asset);
}

void DocumentParser3D::readExtensionLists() {
    // clang-format off
    const auto readNames = [this](std::string_view key, Names& listed) {
        std::vector<std::string> names;
        const core::Json* list = find(root, key);
        if (list == nullptr) {
            return names;
        }

        if (!list->is_array()) {
            wrongType(key, "the document", "an array");
        }

        if (list->empty()) {
            diagnostics.invalid(Problem::EmptyElement, "its list \"" + std::string(key) + "\" is empty");
        }

        countObjects(list->size());
        for (const core::Json& name : *list) {
            if (!name.is_string()) {
                wrongType(key, "the document", "an array of strings");
            }

            names.push_back(name.get<std::string>());
            if (!listed.insert(names.back()).second) {
                diagnostics.invalid(Problem::DuplicateElement, "its list \"" + std::string(key) + "\" names the extension \"" + names.back() + "\" twice");
            }
        }

        return names;
    };
    // clang-format on

    document.extensionsUsed = readNames("extensionsUsed", usedNames);
    document.extensionsRequired = readNames("extensionsRequired", requiredNames);
    for (const std::string& extension : document.extensionsRequired) {
        if (!isUsed(extension)) {
            diagnostics.invalid(Problem::UndeclaredExtension, "it requires the extension \"" + extension + "\", which its list \"extensionsUsed\" lacks");
        }

        if (extension == "EXT_texture_avif") {
            diagnostics.refuse(Problem::UnsupportedImageFormat, "requires images in the AVIF format, which Haylen does not read", "Export the textures of the model as PNG, JPEG or WebP images.");
        }

        const bool known = std::ranges::find(GltfReader3D::kSupportedExtensions, extension) != GltfReader3D::kSupportedExtensions.end();
        const bool read = source.extensions != nullptr && source.extensions->find(extension) != nullptr;
        if (!known && !read) {
            diagnostics.refuse(Problem::UnsupportedExtension, "requires the extension \"" + extension + "\", which Haylen does not support", "Export the model again without that extension.");
        }
    }
}

void DocumentParser3D::readBuffers() {
    const std::vector<const core::Json*> items = readList(root, "buffers", "buffer", "the document", false);
    std::uint64_t total = 0;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("buffer", index);
        GltfBuffer3D buffer;
        buffer.name = readOptionalString(object, "name", owner).value_or("");
        buffer.byteLength = readInteger(require(object, "byteLength", owner), "byteLength", owner, 1, std::numeric_limits<std::uint64_t>::max());
        if (buffer.byteLength > limits.maxBufferBytes - std::min(total, limits.maxBufferBytes)) {
            diagnostics.exceed("maxBufferBytes", limits.maxBufferBytes, "holds too many bytes in its buffers");
        }

        total += buffer.byteLength;
        buffer.extensions = readExtensions(object, owner);
        const std::optional<std::string> uri = readOptionalString(object, "uri", owner);
        if (isFallback(buffer.extensions, owner)) {
            // A fallback buffer holds only what the compressed streams of its buffer views decode into, so the reader loads none of its bytes.
            buffer.storage = GltfBuffer3D::Storage::Decoded;
        } else if (!uri) {
            if (index != 0 || !source.glb) {
                diagnostics.invalid(Problem::MissingProperty, owner + " names no URI, which only the first buffer of a GLB file may leave out to take the binary chunk");
            }

            if (!source.binaryLength) {
                diagnostics.invalid(Problem::GlbMissingBinary, "its first buffer takes the binary chunk, which the GLB file lacks");
            }

            if (*source.binaryLength < buffer.byteLength) {
                diagnostics.invalid(Problem::ResourceTooShort, "the binary chunk holds " + std::to_string(*source.binaryLength) + " bytes, fewer than the " + std::to_string(buffer.byteLength) + " bytes of buffer 0");
            }

            buffer.storage = GltfBuffer3D::Storage::Glb;
        } else if (UriResolver3D::isDataUri(*uri)) {
            const UriResolver3D::DataUri data = UriResolver3D::parseDataUri(*uri, owner, diagnostics);
            if (data.mediaType != "application/octet-stream" && data.mediaType != "application/gltf-buffer") {
                diagnostics.invalid(Problem::InvalidUri, "the \"data:\" URI of " + owner + " has the media type \"" + data.mediaType + "\", while a buffer takes \"application/octet-stream\" or \"application/gltf-buffer\"");
            }

            buffer.storage = GltfBuffer3D::Storage::DataUri;
            buffer.uri = *uri;
        } else {
            buffer.storage = GltfBuffer3D::Storage::File;
            buffer.uri = *uri;
            buffer.path = UriResolver3D::resolve(*uri, source.directory, owner, diagnostics);
            if (!source.filesAllowed) {
                diagnostics.refuse(Problem::FileOutsideDocument, "names the file \"" + *uri + "\" for " + owner + ", while bytes in memory read no file beside them", "Send the model as a GLB file, which holds its buffers and images.");
            }
        }

        buffer.extras = readExtras(object);
        document.buffers.push_back(std::move(buffer));
    }
}

void DocumentParser3D::readBufferViews() {
    const std::vector<const core::Json*> items = readList(root, "bufferViews", "buffer view", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("buffer view", index);
        GltfBufferView3D view;
        view.name = readOptionalString(object, "name", owner).value_or("");
        view.buffer = readIndex(object, "buffer", owner, counts.buffers, "buffer");
        view.byteOffset = readOptionalInteger(object, "byteOffset", owner, 0, std::numeric_limits<std::uint64_t>::max()).value_or(0);
        view.byteLength = readInteger(require(object, "byteLength", owner), "byteLength", owner, 1, std::numeric_limits<std::uint64_t>::max());
        const std::uint64_t bufferLength = document.buffers[view.buffer].byteLength;
        if (view.byteOffset > bufferLength || view.byteLength > bufferLength - view.byteOffset) {
            diagnostics.invalid(Problem::BufferViewOutOfRange, owner + " takes the bytes " + std::to_string(view.byteOffset) + " to " + std::to_string(view.byteOffset + view.byteLength) + " of buffer " + std::to_string(view.buffer) + ", which holds " + std::to_string(bufferLength));
        }

        if (const std::optional<std::uint64_t> stride = readOptionalInteger(object, "byteStride", owner, 4, 252)) {
            if (*stride % 4 != 0 || *stride > view.byteLength) {
                diagnostics.invalid(Problem::InvalidByteStride, "the stride of " + owner + ", " + std::to_string(*stride) + " bytes, is not a multiple of four within its length");
            }

            view.byteStride = static_cast<std::uint32_t>(*stride);
        }

        if (const core::Json* target = find(object, "target")) {
            const std::uint64_t value = readInteger(*target, "target", owner, 0, std::numeric_limits<std::uint64_t>::max());
            view.target = FormatNames3D::findTarget(value);
            if (!view.target) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("target", owner) + " holds " + std::to_string(value) + ", which is neither 34962 for vertices nor 34963 for indices");
            }
        }

        view.extras = readExtras(object);
        view.extensions = readExtensions(object, owner);
        view.compression = readCompression(view.extensions, owner);
        document.bufferViews.push_back(std::move(view));
    }
}

void DocumentParser3D::readAccessors() {
    const std::vector<const core::Json*> items = readList(root, "accessors", "accessor", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("accessor", index);
        GltfAccessor3D accessor;
        accessor.name = readOptionalString(object, "name", owner).value_or("");
        accessor.bufferView = readOptionalIndex(object, "bufferView", owner, counts.bufferViews, "buffer view");

        const std::uint64_t componentType = readInteger(require(object, "componentType", owner), "componentType", owner, 0, std::numeric_limits<std::uint64_t>::max());
        const std::optional<GltfAccessor3D::ComponentType> component = FormatNames3D::findComponentType(componentType);
        if (!component) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("componentType", owner) + " holds " + std::to_string(componentType) + ", which is no component type of glTF");
        }

        accessor.componentType = *component;
        if (accessor.componentType == GltfAccessor3D::ComponentType::Double && !isRequired("KHR_accessor_float64")) {
            diagnostics.invalid(Problem::UndeclaredExtension, owner + " stores doubles, which only a file that lists the extension \"KHR_accessor_float64\" in \"extensionsRequired\" holds");
        }

        accessor.count = readInteger(require(object, "count", owner), "count", owner, 1, std::numeric_limits<std::uint64_t>::max());
        const std::string type = readString(object, "type", owner);
        const std::optional<GltfAccessor3D::Type> found = FormatNames3D::AccessorTypes::fromName(type);
        if (!found) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("type", owner) + " holds \"" + type + "\", which is none of \"SCALAR\", \"VEC2\", \"VEC3\", \"VEC4\", \"MAT2\", \"MAT3\" and \"MAT4\"");
        }

        accessor.type = *found;
        accessor.normalized = readBool(object, "normalized", owner);
        if (accessor.normalized && (FormatNames3D::isFloating(accessor.componentType) || accessor.componentType == GltfAccessor3D::ComponentType::UnsignedInt)) {
            diagnostics.invalid(Problem::InvalidValue, owner + " is normalized, which only bytes and shorts may be");
        }

        // The values that one accessor gives when it is read stay within the bytes the reader holds, also for accessors without a buffer view.
        const std::uint64_t components = accessor.getComponentCount();
        if (accessor.count > limits.maxBufferBytes / (components * sizeof(float))) {
            diagnostics.exceed("maxBufferBytes", limits.maxBufferBytes, "holds " + owner + " with " + std::to_string(accessor.count) + " elements, whose values take too many bytes");
        }

        const std::size_t componentSize = GltfAccessor3D::getComponentSize(accessor.componentType);
        if (const std::optional<std::uint64_t> offset = readOptionalInteger(object, "byteOffset", owner, 0, std::numeric_limits<std::uint64_t>::max())) {
            if (!accessor.bufferView) {
                diagnostics.invalid(Problem::InvalidValue, owner + " has a byte offset without a buffer view");
            }

            accessor.byteOffset = *offset;
        }

        if (accessor.bufferView) {
            const GltfBufferView3D& view = document.bufferViews[*accessor.bufferView];
            const bool matrix = accessor.type == GltfAccessor3D::Type::Mat2 || accessor.type == GltfAccessor3D::Type::Mat3 || accessor.type == GltfAccessor3D::Type::Mat4;
            if (accessor.byteOffset % componentSize != 0 || (view.byteOffset + accessor.byteOffset) % componentSize != 0 || (matrix && accessor.byteOffset % 4 != 0)) {
                diagnostics.invalid(Problem::Misaligned, owner + " starts at an offset that is not a multiple of the size of its components");
            }

            const std::uint64_t elementSize = accessor.getElementSize();
            const std::uint64_t stride = view.byteStride.value_or(static_cast<std::uint32_t>(elementSize));
            if (view.byteStride && (*view.byteStride < elementSize || *view.byteStride % componentSize != 0)) {
                diagnostics.invalid(Problem::InvalidByteStride, "the stride of buffer view " + std::to_string(*accessor.bufferView) + " does not fit the elements of " + owner);
            }

            const std::uint64_t last = accessor.count - 1;
            const bool fits = accessor.byteOffset <= view.byteLength && last <= (view.byteLength - accessor.byteOffset) / stride && elementSize <= view.byteLength - accessor.byteOffset - last * stride;
            if (!fits) {
                diagnostics.invalid(Problem::AccessorOutOfRange, owner + " reads past the end of buffer view " + std::to_string(*accessor.bufferView));
            }
        }

        // clang-format off
        const auto readBounds = [&](std::string_view key) {
            std::vector<double> bounds;
            const core::Json* list = find(object, key);
            if (list == nullptr) {
                return bounds;
            }

            if (!list->is_array() || list->size() != components) {
                diagnostics.invalid(Problem::WrongType, Diagnostics3D::key(key, owner) + " does not hold one number for each of its " + std::to_string(components) + " components");
            }

            for (const core::Json& value : *list) {
                const double number = readNumber(value, key, owner);
                if (accessor.componentType == GltfAccessor3D::ComponentType::Float) {
                    bounds.push_back(static_cast<double>(readFloat(value, key, owner)));
                    continue;
                }

                if (accessor.componentType == GltfAccessor3D::ComponentType::Double) {
                    bounds.push_back(number);
                    continue;
                }

                if (number != std::floor(number) || number < FormatNames3D::getLowest(accessor.componentType) || number > FormatNames3D::getHighest(accessor.componentType)) {
                    diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds " + value.dump() + ", which its components cannot store");
                }

                bounds.push_back(number);
            }

            return bounds;
        };
        // clang-format on
        accessor.min = readBounds("min");
        accessor.max = readBounds("max");

        if (const core::Json* sparse = findObject(object, "sparse", owner)) {
            accessor.sparse = readSparse(*sparse, owner);
            if (accessor.sparse->count > accessor.count) {
                diagnostics.invalid(Problem::InvalidValue, "the sparse part of " + owner + " replaces " + std::to_string(accessor.sparse->count) + " elements, more than the " + std::to_string(accessor.count) + " it holds");
            }

            const std::uint64_t indexSize = GltfAccessor3D::getComponentSize(accessor.sparse->indicesComponentType);
            const std::uint64_t elementSize = accessor.getElementSize();
            // clang-format off
            const auto checkPart = [&](std::size_t viewIndex, std::uint64_t offset, std::uint64_t size, std::uint64_t alignment, std::string_view part) {
                const GltfBufferView3D& view = document.bufferViews[viewIndex];
                if (view.byteStride || view.target) {
                    diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(viewIndex) + " holds the sparse " + std::string(part) + " of " + owner + " and so takes no stride and no target");
                }

                if (offset % alignment != 0 || (view.byteOffset + offset) % alignment != 0) {
                    diagnostics.invalid(Problem::Misaligned, "the sparse " + std::string(part) + " of " + owner + " start at an offset that is not a multiple of the size of their components");
                }

                if (offset > view.byteLength || accessor.sparse->count > (view.byteLength - offset) / size) {
                    diagnostics.invalid(Problem::AccessorOutOfRange, "the sparse " + std::string(part) + " of " + owner + " read past the end of buffer view " + std::to_string(viewIndex));
                }
            };
            // clang-format on
            checkPart(accessor.sparse->indicesBufferView, accessor.sparse->indicesByteOffset, indexSize, indexSize, "indices");
            checkPart(accessor.sparse->valuesBufferView, accessor.sparse->valuesByteOffset, elementSize, componentSize, "values");
        }

        accessor.extras = readExtras(object);
        accessor.extensions = readExtensions(object, owner);
        document.accessors.push_back(std::move(accessor));
    }
}

GltfAccessor3D::Sparse DocumentParser3D::readSparse(const core::Json& object, const std::string& owner) {
    const std::string sparseOwner = "the sparse part of " + owner;
    GltfAccessor3D::Sparse sparse;
    sparse.count = readInteger(require(object, "count", sparseOwner), "count", sparseOwner, 1, std::numeric_limits<std::uint64_t>::max());

    const std::string indicesOwner = "the sparse indices of " + owner;
    const core::Json* indices = findObject(object, "indices", sparseOwner);
    if (indices == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, Diagnostics3D::key("indices", sparseOwner) + " is missing");
    }

    sparse.indicesBufferView = readIndex(*indices, "bufferView", indicesOwner, counts.bufferViews, "buffer view");
    sparse.indicesByteOffset = readOptionalInteger(*indices, "byteOffset", indicesOwner, 0, std::numeric_limits<std::uint64_t>::max()).value_or(0);
    const std::uint64_t componentType = readInteger(require(*indices, "componentType", indicesOwner), "componentType", indicesOwner, 0, std::numeric_limits<std::uint64_t>::max());
    const std::optional<GltfAccessor3D::ComponentType> component = FormatNames3D::findComponentType(componentType);
    if (!component || (*component != GltfAccessor3D::ComponentType::UnsignedByte && *component != GltfAccessor3D::ComponentType::UnsignedShort && *component != GltfAccessor3D::ComponentType::UnsignedInt)) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("componentType", indicesOwner) + " holds " + std::to_string(componentType) + ", while sparse indices are unsigned bytes, shorts or integers");
    }

    sparse.indicesComponentType = *component;
    static_cast<void>(readExtensions(*indices, indicesOwner));

    const std::string valuesOwner = "the sparse values of " + owner;
    const core::Json* values = findObject(object, "values", sparseOwner);
    if (values == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, Diagnostics3D::key("values", sparseOwner) + " is missing");
    }

    sparse.valuesBufferView = readIndex(*values, "bufferView", valuesOwner, counts.bufferViews, "buffer view");
    sparse.valuesByteOffset = readOptionalInteger(*values, "byteOffset", valuesOwner, 0, std::numeric_limits<std::uint64_t>::max()).value_or(0);
    static_cast<void>(readExtensions(*values, valuesOwner));
    sparse.extras = readExtras(object);
    sparse.extensions = readExtensions(object, sparseOwner);
    return sparse;
}

template <typename Item> std::string DocumentParser3D::readStorage(Item& item, const core::Json& object, const std::string& owner, const std::string& kind, Problem mismatch) const {
    const std::optional<std::string> uri = readOptionalString(object, "uri", owner);
    std::string mimeType = readOptionalString(object, "mimeType", owner).value_or("");
    item.bufferView = readOptionalIndex(object, "bufferView", owner, counts.bufferViews, "buffer view");
    if (uri.has_value() == item.bufferView.has_value()) {
        diagnostics.invalid(Problem::InvalidValue, owner + " names " + std::string(uri ? "both a URI and a buffer view" : "neither a URI nor a buffer view") + ", while it takes exactly one of them");
    }

    if (item.bufferView) {
        if (mimeType.empty()) {
            diagnostics.invalid(Problem::MissingProperty, owner + " lies in a buffer view without the key \"mimeType\" that names its format");
        }

        item.storage = GltfBuffer3D::Storage::BufferView;
        return mimeType;
    }

    item.uri = *uri;
    if (UriResolver3D::isDataUri(*uri)) {
        const UriResolver3D::DataUri data = UriResolver3D::parseDataUri(*uri, owner, diagnostics);
        if (!mimeType.empty() && mimeType.substr(0, mimeType.find(';')) != data.mediaType) {
            diagnostics.invalid(mismatch, "the \"data:\" URI of " + owner + " has the media type \"" + data.mediaType + "\", while the " + kind + " names \"" + mimeType + "\"");
        }

        item.storage = GltfBuffer3D::Storage::DataUri;
        return mimeType.empty() ? data.mediaType : mimeType;
    }

    item.storage = GltfBuffer3D::Storage::File;
    item.path = UriResolver3D::resolve(*uri, source.directory, owner, diagnostics);
    if (!source.filesAllowed) {
        diagnostics.refuse(Problem::FileOutsideDocument, "names the file \"" + *uri + "\" for " + owner + ", while bytes in memory read no file beside them", "Send the model as a GLB file, which holds its buffers and " + kind + "s.");
    }

    return mimeType;
}

void DocumentParser3D::readImages() {
    const std::vector<const core::Json*> items = readList(root, "images", "image", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("image", index);
        GltfImage3D image;
        image.name = readOptionalString(object, "name", owner).value_or("");
        image.mimeType = readStorage(image, object, owner, "image", Problem::InvalidImage);
        const std::string_view enabling = FormatNames3D::findImageExtension(image.mimeType);
        if (!enabling.empty() && !isUsed(enabling)) {
            diagnostics.invalid(Problem::InvalidImage, owner + " has the media type \"" + image.mimeType + "\", which only an extension that the file does not use enables");
        }

        image.extras = readExtras(object);
        image.extensions = readExtensions(object, owner);
        document.images.push_back(std::move(image));
    }
}

// The decoders of the platform and of plugins tell the formats that they play, so a video takes any container, whose bytes they recognize.
void DocumentParser3D::readVideos() {
    const core::Json* extension = findDocumentExtension(FormatNames3D::kTextureVideo);
    if (extension == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kTextureVideo, "the document");
    const std::vector<const core::Json*> items = readList(*extension, "videos", "video", holder, true);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("video", index);
        GltfVideo3D video;
        video.name = readOptionalString(object, "name", owner).value_or("");
        video.mimeType = readStorage(video, object, owner, "video", Problem::InvalidValue);
        if (!video.mimeType.empty() && !video.mimeType.starts_with("video/")) {
            diagnostics.invalid(Problem::InvalidValue, owner + " has the media type \"" + video.mimeType + "\", which is not one of a video, such as \"video/webm;codecs=vp9\"");
        }

        video.extras = readExtras(object);
        video.extensions = readExtensions(object, owner);
        document.videos.push_back(std::move(video));
    }
}

std::optional<GltfTexture3D::VideoSource> DocumentParser3D::readVideoSource(const core::Json& extensions, const std::string& owner) const {
    const core::Json* extension = findExtension(extensions, FormatNames3D::kTextureVideo, owner);
    if (extension == nullptr) {
        return std::nullopt;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kTextureVideo, owner);
    const GltfTexture3D::VideoSource video{
        .source = readIndex(*extension, "source", holder, counts.videos, "video"),
        .playhead = readOptionalFloat(*extension, "playhead", holder).value_or(0.0F),
        .autoplay = readBool(*extension, "autoplay", holder),
        .loop = readBool(*extension, "loop", holder),
    };
    requireRange(video.playhead, 0.0, std::numeric_limits<double>::max(), "playhead", holder);
    return video;
}

void DocumentParser3D::readSamplers() {
    const std::vector<const core::Json*> items = readList(root, "samplers", "sampler", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("sampler", index);
        GltfSampler3D sampler;
        sampler.name = readOptionalString(object, "name", owner).value_or("");
        // clang-format off
        const auto readFilter = [&](std::string_view key, bool magnifies) -> std::optional<GltfSampler3D::Filter> {
            const std::optional<std::uint64_t> value = readOptionalInteger(object, key, owner, 0, std::numeric_limits<std::uint64_t>::max());
            if (!value) {
                return std::nullopt;
            }

            const std::optional<GltfSampler3D::Filter> filter = FormatNames3D::findFilter(*value);
            const bool plain = filter == GltfSampler3D::Filter::Nearest || filter == GltfSampler3D::Filter::Linear;
            if (!filter || (magnifies && !plain)) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds " + std::to_string(*value) + ", which is no filter of glTF for it");
            }

            return filter;
        };
        const auto readWrap = [&](std::string_view key) {
            const std::optional<std::uint64_t> value = readOptionalInteger(object, key, owner, 0, std::numeric_limits<std::uint64_t>::max());
            if (!value) {
                return GltfSampler3D::Wrap::Repeat;
            }

            const std::optional<GltfSampler3D::Wrap> wrap = FormatNames3D::findWrap(*value);
            if (!wrap) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds " + std::to_string(*value) + ", which is none of 33071, 33648 and 10497");
            }

            return *wrap;
        };
        // clang-format on
        sampler.magFilter = readFilter("magFilter", true);
        sampler.minFilter = readFilter("minFilter", false);
        sampler.wrapS = readWrap("wrapS");
        sampler.wrapT = readWrap("wrapT");
        sampler.extras = readExtras(object);
        sampler.extensions = readExtensions(object, owner);
        document.samplers.push_back(std::move(sampler));
    }
}

void DocumentParser3D::readTextures() {
    const std::vector<const core::Json*> items = readList(root, "textures", "texture", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("texture", index);
        GltfTexture3D texture;
        texture.name = readOptionalString(object, "name", owner).value_or("");
        texture.sampler = readOptionalIndex(object, "sampler", owner, counts.samplers, "sampler");
        texture.source = readOptionalIndex(object, "source", owner, counts.images, "image");
        texture.extras = readExtras(object);
        texture.extensions = readExtensions(object, owner);

        // The image of the extension of WebP textures and of KTX2 textures must be an image of the file.
        for (const FormatNames3D::ImageSource& kind : FormatNames3D::kImageSources) {
            const std::string extension(kind.extension);
            const core::Json* image = texture.extensions.is_object() && texture.extensions.contains(extension) ? &texture.extensions.at(extension) : nullptr;
            if (image == nullptr) {
                continue;
            }

            if (!image->is_object()) {
                wrongType(extension, owner, "an object");
            }

            static_cast<void>(readIndex(*image, "source", "the " + std::string(kind.format) + " image of " + owner, counts.images, "image"));
        }

        texture.video = readVideoSource(texture.extensions, owner);
        document.textures.push_back(std::move(texture));
    }
}

bool DocumentParser3D::isFallback(const core::Json& extensions, const std::string& owner) const {
    for (const std::string_view name : FormatNames3D::kMeshoptExtensions) {
        const core::Json* extension = findExtension(extensions, name, owner);
        if (extension != nullptr && readBool(*extension, "fallback", "the extension \"" + std::string(name) + "\" of " + owner)) {
            return true;
        }
    }

    return false;
}

std::optional<GltfBufferView3D::Compression> DocumentParser3D::readCompression(const core::Json& extensions, const std::string& owner) const {
    std::optional<GltfBufferView3D::Compression> found;
    for (const std::string_view name : FormatNames3D::kMeshoptExtensions) {
        const core::Json* object = findExtension(extensions, name, owner);
        if (object == nullptr) {
            continue;
        }

        if (found) {
            diagnostics.invalid(Problem::InvalidValue, owner + " compresses its bytes through both \"EXT_meshopt_compression\" and \"KHR_meshopt_compression\", while it takes one");
        }

        const std::string stream = "the compressed stream of " + owner;
        GltfBufferView3D::Compression compression;
        compression.extension = std::string(name);
        compression.buffer = readIndex(*object, "buffer", stream, counts.buffers, "buffer");
        compression.byteOffset = readOptionalInteger(*object, "byteOffset", stream, 0, std::numeric_limits<std::uint64_t>::max()).value_or(0);
        compression.byteLength = readInteger(require(*object, "byteLength", stream), "byteLength", stream, 1, std::numeric_limits<std::uint64_t>::max());
        compression.byteStride = static_cast<std::uint32_t>(readInteger(require(*object, "byteStride", stream), "byteStride", stream, 1, 256));
        compression.count = readInteger(require(*object, "count", stream), "count", stream, 1, std::numeric_limits<std::uint64_t>::max());
        const std::string mode = readString(*object, "mode", stream);
        const std::optional<GltfBufferView3D::Compression::Mode> modeValue = FormatNames3D::CompressionModes::fromName(mode);
        if (!modeValue) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("mode", stream) + " holds \"" + mode + "\", which is none of \"ATTRIBUTES\", \"TRIANGLES\" and \"INDICES\"");
        }

        compression.mode = *modeValue;
        const std::string filter = readOptionalString(*object, "filter", stream).value_or("NONE");
        const std::optional<GltfBufferView3D::Compression::Filter> filterValue = FormatNames3D::CompressionFilters::fromName(filter);
        if (!filterValue) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("filter", stream) + " holds \"" + filter + "\", which is none of \"NONE\", \"OCTAHEDRAL\", \"QUATERNION\", \"EXPONENTIAL\" and \"COLOR\"");
        }

        compression.filter = *filterValue;
        found = std::move(compression);
    }

    return found;
}

std::optional<GltfMesh3D::Primitive::Draco> DocumentParser3D::readDraco(const GltfMesh3D::Primitive& primitive, const std::string& owner) const {
    const core::Json* object = findExtension(primitive.extensions, "KHR_draco_mesh_compression", owner);
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string data = "the Draco data of " + owner;
    GltfMesh3D::Primitive::Draco draco;
    draco.bufferView = readIndex(*object, "bufferView", data, counts.bufferViews, "buffer view");
    const core::Json& attributes = require(*object, "attributes", data);
    if (!attributes.is_object() || attributes.empty()) {
        wrongType("attributes", data, "an object that gives the id of each attribute");
    }

    for (const auto& [name, value] : attributes.items()) {
        const std::uint64_t id = readInteger(value, name, Diagnostics3D::key("attributes", data), 0, std::numeric_limits<std::uint32_t>::max());
        if (!primitive.findAttribute(name)) {
            diagnostics.invalid(Problem::InvalidAttribute, data + " gives the attribute \"" + name + "\", which " + owner + " lacks");
        }

        draco.attributes.push_back(GltfMesh3D::Primitive::Draco::Attribute{.name = name, .id = static_cast<std::uint32_t>(id)});
    }

    // Draco data holds its triangles one by one, which the reader turns into a list of triangles.
    if (primitive.mode != GltfMesh3D::Primitive::Mode::Triangles && primitive.mode != GltfMesh3D::Primitive::Mode::TriangleStrip) {
        diagnostics.invalid(Problem::InvalidValue, owner + " compresses its mesh through \"KHR_draco_mesh_compression\", whose data holds triangles, but draws neither a list nor a strip of triangles");
    }

    if (!primitive.indices) {
        diagnostics.invalid(Problem::MissingProperty, owner + " compresses its mesh through \"KHR_draco_mesh_compression\" but names no indices, which the triangles of its Draco data fill");
    }

    return draco;
}

// A primitive maps each variant to one material at most, so the material of every variant is known.
std::vector<GltfMesh3D::Primitive::VariantMaterial> DocumentParser3D::readVariantMaterials(const GltfMesh3D::Primitive& primitive, const std::string& owner) {
    std::vector<GltfMesh3D::Primitive::VariantMaterial> mappings;
    const core::Json* object = findExtension(primitive.extensions, FormatNames3D::kMaterialsVariants, owner);
    if (object == nullptr) {
        return mappings;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kMaterialsVariants, owner);
    const std::vector<const core::Json*> items = readList(*object, "mappings", "mapping", holder, true);
    std::set<std::size_t> mapped;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& item = *items[index];
        const std::string mappingOwner = Diagnostics3D::item("mapping", index, holder);
        GltfMesh3D::Primitive::VariantMaterial mapping;
        mapping.material = readIndex(item, "material", mappingOwner, counts.materials, "material");
        static_cast<void>(require(item, "variants", mappingOwner));
        mapping.variants = readIndices(item, "variants", mappingOwner, counts.variants, "variant");
        for (const std::size_t variant : mapping.variants) {
            if (!mapped.insert(variant).second) {
                diagnostics.invalid(Problem::DuplicateElement, holder + " maps the variant " + std::to_string(variant) + " to more than one material");
            }
        }

        mapping.name = readOptionalString(item, "name", mappingOwner).value_or("");
        mappings.push_back(std::move(mapping));
    }

    return mappings;
}

// The extension defines one kernel, one projection and one order of the splats, which a file names or leaves to their defaults, and two color spaces, of which a file names one. A file that compresses its splats may leave the kernel and the color space out, as the examples of its extension do, and its splats then lie in display sRGB.
std::optional<GltfMesh3D::Primitive::GaussianSplatting> DocumentParser3D::readGaussianSplatting(const GltfMesh3D::Primitive& primitive, const std::string& owner) const {
    const core::Json* object = findExtension(primitive.extensions, FormatNames3D::kGaussianSplatting, owner);
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kGaussianSplatting, owner);
    const core::Json extensions = readExtensions(*object, holder);
    const core::Json* compression = findExtension(extensions, FormatNames3D::kSpzCompression, holder);
    std::optional<std::size_t> spzBufferView;
    if (compression != nullptr) {
        spzBufferView = readIndex(*compression, "bufferView", Diagnostics3D::key(FormatNames3D::kSpzCompression, holder), counts.bufferViews, "buffer view");
    }

    const std::string kernel = spzBufferView ? readOptionalString(*object, "kernel", holder).value_or("ellipse") : readString(*object, "kernel", holder);
    if (kernel != "ellipse") {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("kernel", holder) + " holds \"" + kernel + "\", which is not \"ellipse\"");
    }

    const std::string space = spzBufferView ? readOptionalString(*object, "colorSpace", holder).value_or("srgb_rec709_display") : readString(*object, "colorSpace", holder);
    const std::optional<GltfMesh3D::Primitive::GaussianSplatting::ColorSpace> colorSpace = FormatNames3D::SplatColorSpaces::fromName(space);
    if (!colorSpace) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("colorSpace", holder) + " holds \"" + space + "\", which is none of \"srgb_rec709_display\" and \"lin_rec709_display\"");
    }

    const std::string projection = readOptionalString(*object, "projection", holder).value_or("perspective");
    if (projection != "perspective") {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("projection", holder) + " holds \"" + projection + "\", which is not \"perspective\"");
    }

    const std::string sorting = readOptionalString(*object, "sortingMethod", holder).value_or("cameraDistance");
    if (sorting != "cameraDistance") {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("sortingMethod", holder) + " holds \"" + sorting + "\", which is not \"cameraDistance\"");
    }

    if (primitive.mode != GltfMesh3D::Primitive::Mode::Points) {
        diagnostics.invalid(Problem::InvalidValue, owner + " draws gaussian splats through \"KHR_gaussian_splatting\" but does not draw points");
    }

    using Splatting = GltfMesh3D::Primitive::GaussianSplatting;
    for (const std::string_view name : {std::string_view("POSITION"), Splatting::kRotation, Splatting::kScale, Splatting::kOpacity}) {
        if (!primitive.findAttribute(name) && (!spzBufferView || name == "POSITION")) {
            diagnostics.invalid(Problem::MissingProperty, owner + " draws gaussian splats through \"KHR_gaussian_splatting\" but lacks the attribute \"" + std::string(name) + "\"");
        }
    }

    return Splatting{.colorSpace = *colorSpace, .degree = readSplatDegree(primitive, spzBufferView.has_value(), owner), .spzBufferView = spzBufferView};
}

// The nodes of the octree take the points in the order of the vertices, which indices or morph targets would change.
std::optional<GltfMesh3D::Primitive::PointOctree> DocumentParser3D::readPointOctree(const GltfMesh3D::Primitive& primitive, const std::string& owner) {
    const core::Json* object = findExtension(primitive.extensions, FormatNames3D::kPointOctree, owner);
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kPointOctree, owner);
    if (primitive.mode != GltfMesh3D::Primitive::Mode::Points || primitive.indices || !primitive.targets.empty() || primitive.gaussianSplatting) {
        diagnostics.invalid(Problem::InvalidValue, holder + " splits something else than plain points without indices and morph targets");
    }

    if (!primitive.findAttribute("POSITION")) {
        diagnostics.invalid(Problem::MissingProperty, owner + " has an octree of points but lacks the attribute \"POSITION\"");
    }

    GltfMesh3D::Primitive::PointOctree octree;
    octree.bufferView = readIndex(*object, "bufferView", holder, counts.bufferViews, "buffer view");
    const std::vector<float> corner = readFloats(*object, "corner", holder, 3);
    octree.corner = {corner[0], corner[1], corner[2]};
    octree.size = readFloat(require(*object, "size", holder), "size", holder);
    if (!(octree.size > 0.0F)) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("size", holder) + " is not above 0");
    }

    return octree;
}

// The coefficients of the spherical harmonics come in whole degrees from the first, so a degree takes every coefficient of its own and of the degrees below it. The attributes of compressed splats only tell what the compressed file holds, so their highest degree counts as it is.
int DocumentParser3D::readSplatDegree(const GltfMesh3D::Primitive& primitive, bool compressed, const std::string& owner) const {
    using Splatting = GltfMesh3D::Primitive::GaussianSplatting;
    int degree = -1;
    for (int level = 0; level <= Splatting::kMaxDegree; ++level) {
        int held = 0;
        for (int coefficient = 0; coefficient <= level * 2; ++coefficient) {
            held += primitive.findAttribute(Splatting::getCoefficient(level, coefficient)) ? 1 : 0;
        }

        if (held == 0) {
            continue;
        }

        if (!compressed && (held != level * 2 + 1 || degree != level - 1)) {
            diagnostics.invalid(Problem::MissingProperty, owner + " holds coefficients of degree " + std::to_string(level) + " of the spherical harmonics of its splats without every coefficient of that degree and of the degrees below it");
        }

        degree = level;
    }

    if (degree < 0 && !compressed) {
        diagnostics.invalid(Problem::MissingProperty, owner + " draws gaussian splats through \"KHR_gaussian_splatting\" but lacks the attribute \"" + Splatting::getCoefficient(0, 0) + "\"");
    }

    return std::max(degree, 0);
}

const core::Json* DocumentParser3D::findExtension(const core::Json& extensions, std::string_view name, const std::string& owner) const {
    const core::Json* extension = extensions.is_object() ? find(extensions, name) : nullptr;
    if (extension != nullptr && !extension->is_object()) {
        wrongType(name, Diagnostics3D::key("extensions", owner), "an object");
    }

    return extension;
}

std::optional<GltfMaterial3D::TextureInfo> DocumentParser3D::readTextureInfo(const core::Json& object, std::string_view key, const std::string& owner) {
    const std::string infoOwner = Diagnostics3D::key(key, owner);
    const core::Json* info = findObject(object, key, owner);
    if (info == nullptr) {
        return std::nullopt;
    }

    GltfMaterial3D::TextureInfo texture;
    texture.index = readIndex(*info, "index", infoOwner, counts.textures, "texture");
    texture.texCoord = static_cast<std::uint32_t>(readOptionalInteger(*info, "texCoord", infoOwner, 0, 999999999).value_or(0));
    texture.extras = readExtras(*info);
    texture.extensions = readExtensions(*info, infoOwner);
    texture.transform = readTextureTransform(texture.extensions, infoOwner);
    return texture;
}

std::optional<GltfMaterial3D::TextureTransform> DocumentParser3D::readTextureTransform(const core::Json& extensions, const std::string& owner) {
    const core::Json* object = extensions.is_object() ? findObject(extensions, "KHR_texture_transform", owner) : nullptr;
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string transformOwner = Diagnostics3D::key("KHR_texture_transform", owner);
    GltfMaterial3D::TextureTransform transform;
    transform.offset = readPair(*object, "offset", transformOwner, {});
    transform.rotation = readOptionalFloat(*object, "rotation", transformOwner).value_or(0.0F);
    transform.scale = readPair(*object, "scale", transformOwner, {1.0F, 1.0F});
    if (const std::optional<std::uint64_t> texCoord = readOptionalInteger(*object, "texCoord", transformOwner, 0, 999999999)) {
        transform.texCoord = static_cast<std::uint32_t>(*texCoord);
    }

    return transform;
}

// Each extension of the layers of a material keeps the ranges that the specification of glTF gives its values.
void DocumentParser3D::readMaterialLayers(GltfMaterial3D& material, const std::string& owner) {
    const core::Json& extensions = material.extensions;
    if (!extensions.is_object()) {
        return;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_clearcoat", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_clearcoat", owner);
        GltfMaterial3D::Clearcoat clearcoat;
        clearcoat.factor = readShare(*object, "clearcoatFactor", layerOwner, 0.0F);
        clearcoat.texture = readTextureInfo(*object, "clearcoatTexture", layerOwner);
        clearcoat.roughnessFactor = readShare(*object, "clearcoatRoughnessFactor", layerOwner, 0.0F);
        clearcoat.roughnessTexture = readTextureInfo(*object, "clearcoatRoughnessTexture", layerOwner);
        clearcoat.normalTexture = readTextureInfo(*object, "clearcoatNormalTexture", layerOwner);
        if (clearcoat.normalTexture) {
            clearcoat.normalScale = readOptionalFloat(object->at("clearcoatNormalTexture"), "scale", Diagnostics3D::key("clearcoatNormalTexture", layerOwner)).value_or(1.0F);
        }

        material.clearcoat = clearcoat;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_specular", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_specular", owner);
        GltfMaterial3D::Specular specular;
        specular.factor = readShare(*object, "specularFactor", layerOwner, 1.0F);
        specular.texture = readTextureInfo(*object, "specularTexture", layerOwner);
        specular.colorFactor = readColor(*object, "specularColorFactor", layerOwner, {1.0F, 1.0F, 1.0F}, false);
        specular.colorTexture = readTextureInfo(*object, "specularColorTexture", layerOwner);
        material.specular = specular;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_sheen", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_sheen", owner);
        GltfMaterial3D::Sheen sheen;
        sheen.colorFactor = readColor(*object, "sheenColorFactor", layerOwner, {}, true);
        sheen.colorTexture = readTextureInfo(*object, "sheenColorTexture", layerOwner);
        sheen.roughnessFactor = readShare(*object, "sheenRoughnessFactor", layerOwner, 0.0F);
        sheen.roughnessTexture = readTextureInfo(*object, "sheenRoughnessTexture", layerOwner);
        material.sheen = sheen;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_iridescence", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_iridescence", owner);
        GltfMaterial3D::Iridescence iridescence;
        iridescence.factor = readShare(*object, "iridescenceFactor", layerOwner, 0.0F);
        iridescence.texture = readTextureInfo(*object, "iridescenceTexture", layerOwner);
        iridescence.ior = readOptionalFloat(*object, "iridescenceIor", layerOwner).value_or(1.3F);
        requireRange(iridescence.ior, 1.0, std::numeric_limits<double>::max(), "iridescenceIor", layerOwner);
        iridescence.thicknessMinimum = readOptionalFloat(*object, "iridescenceThicknessMinimum", layerOwner).value_or(100.0F);
        requireRange(iridescence.thicknessMinimum, 0.0, std::numeric_limits<double>::max(), "iridescenceThicknessMinimum", layerOwner);
        iridescence.thicknessMaximum = readOptionalFloat(*object, "iridescenceThicknessMaximum", layerOwner).value_or(400.0F);
        requireRange(iridescence.thicknessMaximum, 0.0, std::numeric_limits<double>::max(), "iridescenceThicknessMaximum", layerOwner);
        iridescence.thicknessTexture = readTextureInfo(*object, "iridescenceThicknessTexture", layerOwner);
        material.iridescence = iridescence;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_anisotropy", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_anisotropy", owner);
        GltfMaterial3D::Anisotropy anisotropy;
        anisotropy.strength = readShare(*object, "anisotropyStrength", layerOwner, 0.0F);
        anisotropy.rotation = readOptionalFloat(*object, "anisotropyRotation", layerOwner).value_or(0.0F);
        anisotropy.texture = readTextureInfo(*object, "anisotropyTexture", layerOwner);
        material.anisotropy = anisotropy;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_diffuse_transmission", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_diffuse_transmission", owner);
        GltfMaterial3D::DiffuseTransmission transmission;
        transmission.factor = readShare(*object, "diffuseTransmissionFactor", layerOwner, 0.0F);
        transmission.texture = readTextureInfo(*object, "diffuseTransmissionTexture", layerOwner);
        transmission.colorFactor = readColor(*object, "diffuseTransmissionColorFactor", layerOwner, {1.0F, 1.0F, 1.0F}, true);
        transmission.colorTexture = readTextureInfo(*object, "diffuseTransmissionColorTexture", layerOwner);
        material.diffuseTransmission = transmission;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_scatter", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_scatter", owner);
        GltfMaterial3D::Scatter scatter;
        scatter.strengthFactor = readShare(*object, "scatterStrengthFactor", layerOwner, 0.0F);
        scatter.strengthTexture = readTextureInfo(*object, "scatterStrengthTexture", layerOwner);
        scatter.multiscatterColorFactor = readColor(*object, "multiscatterColorFactor", layerOwner, {1.0F, 1.0F, 1.0F}, true);
        scatter.multiscatterColorTexture = readTextureInfo(*object, "multiscatterColorTexture", layerOwner);
        scatter.anisotropy = readOptionalFloat(*object, "scatterAnisotropy", layerOwner).value_or(0.0F);
        if (!(scatter.anisotropy > -1.0F && scatter.anisotropy < 1.0F)) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("scatterAnisotropy", layerOwner) + " holds " + core::Json(scatter.anisotropy).dump() + ", outside the range from -1 to 1 without either end");
        }

        material.scatter = scatter;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_retroreflection", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_retroreflection", owner);
        GltfMaterial3D::Retroreflection retroreflection;
        retroreflection.factor = readShare(*object, "retroreflectionFactor", layerOwner, 0.0F);
        retroreflection.texture = readTextureInfo(*object, "retroreflectionTexture", layerOwner);
        material.retroreflection = retroreflection;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_dispersion", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_dispersion", owner);
        const float dispersion = readOptionalFloat(*object, "dispersion", layerOwner).value_or(0.0F);
        requireRange(dispersion, 0.0, std::numeric_limits<double>::max(), "dispersion", layerOwner);
        material.dispersion = dispersion;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_emissive_strength", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_emissive_strength", owner);
        const float strength = readOptionalFloat(*object, "emissiveStrength", layerOwner).value_or(1.0F);
        requireRange(strength, 0.0, std::numeric_limits<double>::max(), "emissiveStrength", layerOwner);
        material.emissiveStrength = strength;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_ior", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_ior", owner);
        const float ior = readOptionalFloat(*object, "ior", layerOwner).value_or(1.5F);
        if (ior != 0.0F) {
            requireRange(ior, 1.0, std::numeric_limits<double>::max(), "ior", layerOwner);
        }

        material.ior = ior;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_transmission", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_transmission", owner);
        GltfMaterial3D::Transmission transmission;
        transmission.factor = readShare(*object, "transmissionFactor", layerOwner, 0.0F);
        transmission.texture = readTextureInfo(*object, "transmissionTexture", layerOwner);
        material.transmission = transmission;
    }

    if (const core::Json* object = findObject(extensions, "KHR_materials_volume", owner)) {
        const std::string layerOwner = Diagnostics3D::key("KHR_materials_volume", owner);
        GltfMaterial3D::Volume volume;
        volume.thicknessFactor = readOptionalFloat(*object, "thicknessFactor", layerOwner).value_or(0.0F);
        requireRange(volume.thicknessFactor, 0.0, std::numeric_limits<double>::max(), "thicknessFactor", layerOwner);
        volume.thicknessTexture = readTextureInfo(*object, "thicknessTexture", layerOwner);
        if (const std::optional<float> distance = readOptionalFloat(*object, "attenuationDistance", layerOwner)) {
            if (!(*distance > 0.0F)) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("attenuationDistance", layerOwner) + " is not above 0");
            }

            volume.attenuationDistance = *distance;
        }

        volume.attenuationColor = readColor(*object, "attenuationColor", layerOwner, {1.0F, 1.0F, 1.0F}, true);
        material.volume = volume;
    }

    if (const core::Json* object = findObject(extensions, "HAYLEN_impostor", owner)) {
        const std::string layerOwner = Diagnostics3D::key("HAYLEN_impostor", owner);
        GltfMaterial3D::Impostor impostor;
        impostor.views = static_cast<std::uint32_t>(readInteger(require(*object, "views", layerOwner), "views", layerOwner, GltfMaterial3D::Impostor::kMinViews, GltfMaterial3D::Impostor::kMaxViews));
        impostor.hemisphere = find(*object, "hemisphere") != nullptr && readBool(*object, "hemisphere", layerOwner);
        const std::vector<float> center = readFloats(*object, "center", layerOwner, 3);
        impostor.center = {center[0], center[1], center[2]};
        impostor.radius = readFloat(require(*object, "radius", layerOwner), "radius", layerOwner);
        if (!(impostor.radius > 0.0F)) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("radius", layerOwner) + " is not above 0");
        }

        static_cast<void>(require(*object, "normalDepthTexture", layerOwner));
        impostor.normalDepthTexture = readTextureInfo(*object, "normalDepthTexture", layerOwner).value();
        material.impostor = std::move(impostor);
    }

    if (const core::Json* object = findObject(extensions, FormatNames3D::kLightmap, owner)) {
        const std::string layerOwner = Diagnostics3D::key(FormatNames3D::kLightmap, owner);
        GltfMaterial3D::LightMap lightMap;
        static_cast<void>(require(*object, "lightMapTexture", layerOwner));
        lightMap.texture = readTextureInfo(*object, "lightMapTexture", layerOwner).value();
        lightMap.range = readFloat(require(*object, "range", layerOwner), "range", layerOwner);
        if (!(lightMap.range > 0.0F)) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("range", layerOwner) + " is not above 0");
        }

        lightMap.directionTexture = readTextureInfo(*object, "directionTexture", layerOwner);
        lightMap.shadowMaskTexture = readTextureInfo(*object, "shadowMaskTexture", layerOwner);
        lightMap.bicubic = readBool(*object, "bicubic", layerOwner);
        material.lightMap = std::move(lightMap);
    }

    if (const core::Json* object = findObject(extensions, FormatNames3D::kMaterialShader, owner)) {
        material.shader = readMaterialShader(*object, Diagnostics3D::key(FormatNames3D::kMaterialShader, owner));
    }

    material.unlit = findObject(extensions, "KHR_materials_unlit", owner) != nullptr;

    // The scatter takes the place of the diffuse transmission and changes the light of a lit surface, so a material uses neither beside it.
    if (material.scatter && (material.diffuseTransmission || material.unlit)) {
        const std::string_view other = material.unlit ? "KHR_materials_unlit" : "KHR_materials_diffuse_transmission";
        diagnostics.invalid(Problem::InvalidValue, owner + " uses \"KHR_materials_scatter\" together with \"" + std::string(other) + "\", which it excludes");
    }
}

GltfMaterial3D::Shader DocumentParser3D::readMaterialShader(const core::Json& object, const std::string& owner) {
    GltfMaterial3D::Shader shader;
    shader.uri = readString(object, "uri", owner);
    shader.path = UriResolver3D::resolve(shader.uri, source.directory, owner, diagnostics);
    if (!source.filesAllowed) {
        diagnostics.refuse(Problem::FileOutsideDocument, "names the file \"" + shader.uri + "\" for " + owner + ", while bytes in memory read no file beside them", "Load the model from the content folder of the app, which holds the file.");
    }

    const std::vector<const core::Json*> items = readList(object, "textures", "texture", owner, false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& item = *items[index];
        const std::string itemOwner = Diagnostics3D::item("texture", index) + " of " + owner;
        static_cast<void>(require(item, "texture", itemOwner));
        shader.textures.push_back({.name = readString(item, "name", itemOwner), .isColor = find(item, "color") != nullptr && readBool(item, "color", itemOwner), .info = readTextureInfo(item, "texture", itemOwner).value()});
    }

    return shader;
}

float DocumentParser3D::readShare(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const {
    const float value = readOptionalFloat(object, key, owner).value_or(fallback);
    requireRange(value, 0.0, 1.0, key, owner);
    return value;
}

// A color of three numbers, each from 0 to 1 or, for a color that may brighten, of 0 or more.
math::Vec3 DocumentParser3D::readColor(const core::Json& object, std::string_view key, const std::string& owner, math::Vec3 fallback, bool unit) {
    if (find(object, key) == nullptr) {
        return fallback;
    }

    const std::vector<float> color = readFloats(object, key, owner, 3);
    for (const float component : color) {
        requireRange(component, 0.0, unit ? 1.0 : std::numeric_limits<double>::max(), key, owner);
    }

    return {color[0], color[1], color[2]};
}

math::Vec2 DocumentParser3D::readPair(const core::Json& object, std::string_view key, const std::string& owner, math::Vec2 fallback) {
    if (find(object, key) == nullptr) {
        return fallback;
    }

    const std::vector<float> pair = readFloats(object, key, owner, 2);
    return {pair[0], pair[1]};
}

void DocumentParser3D::readMaterials() {
    const std::vector<const core::Json*> items = readList(root, "materials", "material", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("material", index);
        GltfMaterial3D material;
        material.name = readOptionalString(object, "name", owner).value_or("");
        if (const core::Json* pbr = findObject(object, "pbrMetallicRoughness", owner)) {
            const std::string pbrOwner = Diagnostics3D::key("pbrMetallicRoughness", owner);
            if (find(*pbr, "baseColorFactor") != nullptr) {
                const std::vector<float> factor = readFloats(*pbr, "baseColorFactor", pbrOwner, 4);
                for (const float component : factor) {
                    requireRange(component, 0.0, 1.0, "baseColorFactor", pbrOwner);
                }

                material.baseColorFactor = {factor[0], factor[1], factor[2], factor[3]};
            }

            material.baseColorTexture = readTextureInfo(*pbr, "baseColorTexture", pbrOwner);
            material.metallicFactor = readShare(*pbr, "metallicFactor", pbrOwner, 1.0F);
            material.roughnessFactor = readShare(*pbr, "roughnessFactor", pbrOwner, 1.0F);
            material.metallicRoughnessTexture = readTextureInfo(*pbr, "metallicRoughnessTexture", pbrOwner);
            material.pbrExtras = readExtras(*pbr);
            material.pbrExtensions = readExtensions(*pbr, pbrOwner);
        }

        material.normalTexture = readTextureInfo(object, "normalTexture", owner);
        if (material.normalTexture) {
            material.normalScale = readOptionalFloat(object.at("normalTexture"), "scale", Diagnostics3D::key("normalTexture", owner)).value_or(1.0F);
        }

        material.occlusionTexture = readTextureInfo(object, "occlusionTexture", owner);
        if (material.occlusionTexture) {
            material.occlusionStrength = readShare(object.at("occlusionTexture"), "strength", Diagnostics3D::key("occlusionTexture", owner), 1.0F);
        }

        material.emissiveTexture = readTextureInfo(object, "emissiveTexture", owner);
        if (find(object, "emissiveFactor") != nullptr) {
            const std::vector<float> factor = readFloats(object, "emissiveFactor", owner, 3);
            for (const float component : factor) {
                requireRange(component, 0.0, 1.0, "emissiveFactor", owner);
            }

            material.emissiveFactor = {factor[0], factor[1], factor[2]};
        }

        if (const std::optional<std::string> mode = readOptionalString(object, "alphaMode", owner)) {
            const std::optional<GltfMaterial3D::AlphaMode> alphaMode = FormatNames3D::AlphaModes::fromName(*mode);
            if (!alphaMode) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("alphaMode", owner) + " holds \"" + *mode + "\", which is none of \"OPAQUE\", \"MASK\" and \"BLEND\"");
            }

            material.alphaMode = *alphaMode;
        }

        material.alphaCutoff = readOptionalFloat(object, "alphaCutoff", owner).value_or(0.5F);
        if (material.alphaCutoff < 0.0F) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("alphaCutoff", owner) + " is negative");
        }

        material.doubleSided = readBool(object, "doubleSided", owner);
        material.extras = readExtras(object);
        material.extensions = readExtensions(object, owner);
        material.lods = readLevels(material.extensions, owner, index, counts.materials, "material");
        readMaterialLayers(material, owner);
        document.materials.push_back(std::move(material));
    }
}

std::vector<GltfMesh3D::Attribute> DocumentParser3D::readAttributes(const core::Json& object, const std::string& owner) {
    if (!object.is_object()) {
        diagnostics.invalid(Problem::WrongType, owner + " is not an object of attributes");
    }

    std::vector<GltfMesh3D::Attribute> attributes;
    for (const auto& [name, value] : object.items()) {
        const std::uint64_t accessor = readInteger(value, name, owner, 0, std::numeric_limits<std::uint64_t>::max());
        requireIndex(accessor, name, owner, counts.accessors, "accessor");
        attributes.push_back({.name = name, .accessor = static_cast<std::size_t>(accessor)});
    }

    countObjects(attributes.size());
    std::ranges::sort(attributes, {}, &GltfMesh3D::Attribute::name);
    return attributes;
}

GltfMesh3D::Primitive DocumentParser3D::readPrimitive(const core::Json& object, const std::string& owner) {
    GltfMesh3D::Primitive primitive;
    const core::Json& attributes = require(object, "attributes", owner);
    primitive.attributes = readAttributes(attributes, Diagnostics3D::key("attributes", owner));
    if (primitive.attributes.empty()) {
        diagnostics.invalid(Problem::EmptyElement, "the attributes of " + owner + " are empty");
    }

    primitive.indices = readOptionalIndex(object, "indices", owner, counts.accessors, "accessor");
    primitive.material = readOptionalIndex(object, "material", owner, counts.materials, "material");
    primitive.mode = static_cast<GltfMesh3D::Primitive::Mode>(readOptionalInteger(object, "mode", owner, 0, 6).value_or(4));
    if (const core::Json* targets = find(object, "targets")) {
        if (!targets->is_array() || targets->empty()) {
            diagnostics.invalid(Problem::WrongType, Diagnostics3D::key("targets", owner) + " is not a list of morph targets");
        }

        countObjects(targets->size());
        for (std::size_t target = 0; target < targets->size(); ++target) {
            const std::string targetOwner = Diagnostics3D::item("morph target", target, owner);
            primitive.targets.push_back(readAttributes(targets->at(target), targetOwner));
            if (primitive.targets.back().empty()) {
                diagnostics.invalid(Problem::EmptyElement, targetOwner + " is empty");
            }
        }
    }

    primitive.extras = readExtras(object);
    primitive.extensions = readExtensions(object, owner);
    primitive.draco = readDraco(primitive, owner);
    primitive.variantMaterials = readVariantMaterials(primitive, owner);
    primitive.gaussianSplatting = readGaussianSplatting(primitive, owner);
    primitive.octree = readPointOctree(primitive, owner);
    return primitive;
}

void DocumentParser3D::readMeshes() {
    const std::vector<const core::Json*> items = readList(root, "meshes", "mesh", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("mesh", index);
        GltfMesh3D mesh;
        mesh.name = readOptionalString(object, "name", owner).value_or("");
        const std::vector<const core::Json*> entries = readList(object, "primitives", "primitive", owner, true);
        for (std::size_t primitive = 0; primitive < entries.size(); ++primitive) {
            mesh.primitives.push_back(readPrimitive(*entries[primitive], Diagnostics3D::item("primitive", primitive, owner)));
        }

        if (find(object, "weights") != nullptr) {
            mesh.weights = readFloats(object, "weights", owner, std::nullopt);
        }

        mesh.extras = readExtras(object);
        mesh.extensions = readExtensions(object, owner);
        if (const core::Json* manifold = findExtension(mesh.extensions, FormatNames3D::kMeshManifold, owner)) {
            const std::string manifoldOwner = Diagnostics3D::key(FormatNames3D::kMeshManifold, owner);
            GltfMesh3D::Manifold read{.primitive = readPrimitive(require(*manifold, "manifoldPrimitive", manifoldOwner), Diagnostics3D::key("manifoldPrimitive", manifoldOwner))};
            read.mergeIndices = readOptionalIndex(*manifold, "mergeIndices", manifoldOwner, counts.accessors, "accessor");
            read.mergeValues = readOptionalIndex(*manifold, "mergeValues", manifoldOwner, counts.accessors, "accessor");
            if (read.mergeIndices.has_value() != read.mergeValues.has_value()) {
                diagnostics.invalid(Problem::MissingProperty, manifoldOwner + " gives one of \"mergeIndices\" and \"mergeValues\" without the other");
            }

            mesh.manifold = std::move(read);
        }

        document.meshes.push_back(std::move(mesh));
    }
}

void DocumentParser3D::readNodeTransform(const core::Json& object, const std::string& owner, GltfNode3D& node) {
    const bool trs = find(object, "translation") != nullptr || find(object, "rotation") != nullptr || find(object, "scale") != nullptr;
    if (find(object, "matrix") != nullptr) {
        if (trs) {
            diagnostics.invalid(Problem::NodeTransform, owner + " gives both a matrix and a translation, rotation or scale");
        }

        const std::vector<float> values = readFloats(object, "matrix", owner, 16);
        math::Mat4 matrix;
        std::ranges::copy(values, matrix.values.begin());
        node.matrix = matrix;

        // A matrix must split into translation, rotation and scale that compose back into it, so it holds no shear and no projection.
        const bool affine = matrix.values[3] == 0.0F && matrix.values[7] == 0.0F && matrix.values[11] == 0.0F && matrix.values[15] == 1.0F;
        std::optional<math::Mat4::Decomposition> parts;
        if (affine) {
            try {
                parts = matrix.decompose();
            } catch (const std::invalid_argument&) {
                parts.reset();
            }
        }

        bool decomposable = parts.has_value();
        if (parts) {
            const math::Mat4 composed = math::Mat4::compose(parts->translation, parts->rotation, parts->scale);
            float largest = 1.0F;
            float error = 0.0F;
            for (std::size_t element = 0; element < 12; ++element) {
                largest = std::max(largest, std::abs(matrix.values[element]));
                error = std::max(error, std::abs(matrix.values[element] - composed.values[element]));
            }

            decomposable = error <= 0.00005F * largest;
            node.translation = parts->translation;
            node.rotation = parts->rotation;
            node.scale = parts->scale;
        }

        if (!decomposable) {
            diagnostics.invalid(Problem::NodeTransform, "the matrix of " + owner + " does not split into translation, rotation and scale, since it shears, projects or scales an axis to zero");
        }

        return;
    }

    if (find(object, "translation") != nullptr) {
        const std::vector<float> values = readFloats(object, "translation", owner, 3);
        node.translation = {values[0], values[1], values[2]};
    }

    node.rotation = readRotation(object, owner);

    if (find(object, "scale") != nullptr) {
        const std::vector<float> values = readFloats(object, "scale", owner, 3);
        node.scale = {values[0], values[1], values[2]};
    }
}

math::Quat DocumentParser3D::readRotation(const core::Json& object, const std::string& owner) {
    if (find(object, "rotation") == nullptr) {
        return {};
    }

    const std::vector<float> values = readFloats(object, "rotation", owner, 4);
    for (const float component : values) {
        requireRange(component, -1.0, 1.0, "rotation", owner);
    }

    const double length = std::sqrt(static_cast<double>(values[0]) * values[0] + static_cast<double>(values[1]) * values[1] + static_cast<double>(values[2]) * values[2] + static_cast<double>(values[3]) * values[3]);
    if (std::abs(length - 1.0) > FormatNames3D::kUnitLengthThresholdVec4) {
        diagnostics.invalid(Problem::NotUnit, "the rotation of " + owner + " is not a unit quaternion");
    }

    return {values[0], values[1], values[2], values[3]};
}

void DocumentParser3D::readNodes() {
    const std::vector<const core::Json*> items = readList(root, "nodes", "node", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("node", index);
        GltfNode3D node;
        node.name = readOptionalString(object, "name", owner).value_or("");
        node.children = readIndices(object, "children", owner, counts.nodes, "node");
        node.camera = readOptionalIndex(object, "camera", owner, counts.cameras, "camera");
        node.mesh = readOptionalIndex(object, "mesh", owner, counts.meshes, "mesh");
        node.skin = readOptionalIndex(object, "skin", owner, counts.skins, "skin");
        if (node.skin && !node.mesh) {
            diagnostics.invalid(Problem::SkinMesh, owner + " has a skin without a mesh");
        }

        if (find(object, "weights") != nullptr) {
            if (!node.mesh) {
                diagnostics.invalid(Problem::WeightsCount, owner + " has morph weights without a mesh");
            }

            node.weights = readFloats(object, "weights", owner, std::nullopt);
        }

        readNodeTransform(object, owner, node);
        node.extras = readExtras(object);
        node.extensions = readExtensions(object, owner);
        node.visible = readNodeFlag(node.extensions, "KHR_node_visibility", "visible", owner);
        node.selectable = readNodeFlag(node.extensions, "KHR_node_selectability", "selectable", owner);
        node.hoverable = readNodeFlag(node.extensions, "KHR_node_hoverability", "hoverable", owner);
        if (const core::Json* instancing = findObject(node.extensions, FormatNames3D::kGpuInstancing, owner)) {
            const std::string instancingOwner = Diagnostics3D::key(FormatNames3D::kGpuInstancing, owner);
            if (!node.mesh) {
                diagnostics.invalid(Problem::InvalidValue, instancingOwner + " places copies of a mesh on a node without one");
            }

            node.instanceAttributes = readAttributes(require(*instancing, "attributes", instancingOwner), Diagnostics3D::key("attributes", instancingOwner));
            if (node.instanceAttributes.empty()) {
                diagnostics.invalid(Problem::EmptyElement, Diagnostics3D::key("attributes", instancingOwner) + " holds no attribute");
            }
        }

        if (const core::Json* lightmap = findObject(node.extensions, FormatNames3D::kLightmap, owner)) {
            const std::string lightmapOwner = Diagnostics3D::key(FormatNames3D::kLightmap, owner);
            node.shadowMask = readOptionalIndex(*lightmap, "shadowMask", lightmapOwner, GltfNode3D::kShadowMaskChannels, "channel of a shadow mask");
            if (!node.shadowMask || find(*lightmap, "place") != nullptr) {
                const std::vector<float> place = readFloats(*lightmap, "place", lightmapOwner, 4);
                node.lightMapPlace = {place[0], place[1], place[2], place[3]};
            }
        }

        node.lightProbes = readLightProbes(node.extensions, owner);
        node.reflectionProbe = readReflectionProbe(node.extensions, owner);
        node.lods = readLevels(node.extensions, owner, index, counts.nodes, "node");
        node.lodCoverages = readCoverages(node, owner);
        node.lodErrors = readLodErrors(node, owner);
        if (const core::Json* light = findObject(node.extensions, FormatNames3D::kLightsPunctual, owner)) {
            node.light = readOptionalIndex(*light, "light", Diagnostics3D::key(FormatNames3D::kLightsPunctual, owner), counts.lights, "light");
            if (!node.light) {
                diagnostics.invalid(Problem::MissingProperty, Diagnostics3D::key(FormatNames3D::kLightsPunctual, owner) + " lacks the key \"light\"");
            }
        }

        if (const core::Json* light = findObject(node.extensions, FormatNames3D::kLightProfiles, owner)) {
            const std::string lightOwner = Diagnostics3D::key(FormatNames3D::kLightProfiles, owner);
            GltfNode3D::ProfileLight profileLight;
            profileLight.profile = readIndex(*light, "light", lightOwner, counts.lightProfiles, "light profile");
            profileLight.multiplier = readOptionalFloat(*light, "multiplier", lightOwner).value_or(1.0F);
            requireRange(profileLight.multiplier, 0.0, std::numeric_limits<double>::max(), "multiplier", lightOwner);
            profileLight.color = readColor(*light, "color", lightOwner, {1.0F, 1.0F, 1.0F}, true);
            node.profileLight = profileLight;
        }

        if (const core::Json* audio = findExtension(node.extensions, FormatNames3D::kAudioEmitter, owner)) {
            node.audioEmitter = readIndex(*audio, "emitter", Diagnostics3D::key(FormatNames3D::kAudioEmitter, owner), counts.audioEmitters, "audio emitter");
        }

        document.nodes.push_back(std::move(node));
    }
}

std::optional<GltfNode3D::LightProbes> DocumentParser3D::readLightProbes(const core::Json& extensions, const std::string& nodeOwner) {
    const core::Json* object = findObject(extensions, FormatNames3D::kLightProbes, nodeOwner);
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string owner = Diagnostics3D::key(FormatNames3D::kLightProbes, nodeOwner);
    const core::Json& along = require(*object, "counts", owner);
    if (!along.is_array() || along.size() != 3) {
        wrongType("counts", owner, "3 whole numbers");
    }

    GltfNode3D::LightProbes probes{.size = readBox(*object, owner)};
    for (std::size_t axis = 0; axis < probes.counts.size(); ++axis) {
        probes.counts[axis] = static_cast<std::uint32_t>(readInteger(along[axis], "counts", owner, 1, GltfNode3D::kMaxProbesAlongAxis));
    }

    probes.blendDistance = readOptionalFloat(*object, "blendDistance", owner).value_or(probes.blendDistance);
    requireRange(probes.blendDistance, 0.0, std::numeric_limits<double>::max(), "blendDistance", owner);
    probes.harmonics = readIndex(*object, "harmonics", owner, counts.accessors, "accessor");
    probes.weights = readOptionalIndex(*object, "weights", owner, counts.accessors, "accessor");
    return probes;
}

std::optional<GltfNode3D::ReflectionProbe> DocumentParser3D::readReflectionProbe(const core::Json& extensions, const std::string& nodeOwner) {
    const core::Json* object = findObject(extensions, FormatNames3D::kReflectionProbe, nodeOwner);
    if (object == nullptr) {
        return std::nullopt;
    }

    const std::string owner = Diagnostics3D::key(FormatNames3D::kReflectionProbe, nodeOwner);
    GltfNode3D::ReflectionProbe probe{.size = readBox(*object, owner)};
    if (find(*object, "captureOffset") != nullptr) {
        const std::vector<float> offset = readFloats(*object, "captureOffset", owner, 3);
        probe.captureOffset = {offset[0], offset[1], offset[2]};
    }

    probe.blendDistance = readOptionalFloat(*object, "blendDistance", owner).value_or(probe.blendDistance);
    requireRange(probe.blendDistance, 0.0, std::numeric_limits<double>::max(), "blendDistance", owner);
    probe.resolution = readFaceSize(*object, "resolution", owner);
    probe.faces = readFaces(require(*object, "faces", owner), "faces", owner);
    probe.intensity = readOptionalFloat(*object, "intensity", owner).value_or(1.0F);
    requireRange(probe.intensity, 0.0, std::numeric_limits<double>::max(), "intensity", owner);
    return probe;
}

// The size of the box of a probe or of a grid of probes, above 0 along each axis.
math::Vec3 DocumentParser3D::readBox(const core::Json& object, const std::string& owner) {
    const std::vector<float> size = readFloats(object, "size", owner, 3);
    if (std::ranges::min(size) <= 0.0F) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("size", owner) + " is not above 0 along each axis");
    }

    return {size[0], size[1], size[2]};
}

int DocumentParser3D::readFaceSize(const core::Json& object, std::string_view key, const std::string& owner) const {
    const std::uint64_t size = readInteger(require(object, key, owner), key, owner, 1, std::numeric_limits<int>::max());
    if ((size & (size - 1)) != 0) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " is not a power of two");
    }

    return static_cast<int>(size);
}

// Several faces may name one image.
std::array<std::size_t, 6> DocumentParser3D::readFaces(const core::Json& list, std::string_view key, const std::string& owner) const {
    std::array<std::size_t, 6> faces{};
    if (!list.is_array() || list.size() != faces.size()) {
        wrongType(key, owner, "the six images of the faces of a cube");
    }

    for (std::size_t face = 0; face < faces.size(); ++face) {
        const std::uint64_t image = readInteger(list[face], key, owner, 0, std::numeric_limits<std::uint64_t>::max());
        requireIndex(image, key, owner, counts.images, "image");
        faces[face] = static_cast<std::size_t>(image);
    }

    return faces;
}

void DocumentParser3D::readSkins() {
    const std::vector<const core::Json*> items = readList(root, "skins", "skin", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("skin", index);
        GltfSkin3D skin;
        skin.name = readOptionalString(object, "name", owner).value_or("");
        skin.inverseBindMatrices = readOptionalIndex(object, "inverseBindMatrices", owner, counts.accessors, "accessor");
        skin.skeleton = readOptionalIndex(object, "skeleton", owner, counts.nodes, "node");
        if (find(object, "joints") == nullptr) {
            diagnostics.invalid(Problem::MissingProperty, owner + " lacks the key \"joints\"");
        }

        skin.joints = readIndices(object, "joints", owner, counts.nodes, "node");

        skin.extras = readExtras(object);
        skin.extensions = readExtensions(object, owner);
        document.skins.push_back(std::move(skin));
    }
}

void DocumentParser3D::readCameras() {
    const std::vector<const core::Json*> items = readList(root, "cameras", "camera", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("camera", index);
        GltfCamera3D camera;
        camera.name = readOptionalString(object, "name", owner).value_or("");
        const std::string type = readString(object, "type", owner);
        const std::optional<GltfCamera3D::Type> found = FormatNames3D::CameraTypes::fromName(type);
        if (!found) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("type", owner) + " holds \"" + type + "\", which is neither \"perspective\" nor \"orthographic\"");
        }

        camera.type = *found;
        // clang-format off
        const auto positive = [&](const core::Json& holder, std::string_view key, const std::string& holderName) {
            const float value = readFloat(require(holder, key, holderName), key, holderName);
            if (!(value > 0.0F)) {
                diagnostics.invalid(Problem::InvalidCamera, Diagnostics3D::key(key, holderName) + " is not greater than zero");
            }

            return value;
        };
        // clang-format on

        if (camera.type == GltfCamera3D::Type::Perspective) {
            const std::string projection = Diagnostics3D::key("perspective", owner);
            const core::Json* perspective = findObject(object, "perspective", owner);
            if (perspective == nullptr) {
                diagnostics.invalid(Problem::MissingProperty, owner + " is a perspective camera without the key \"perspective\"");
            }

            if (find(*perspective, "aspectRatio") != nullptr) {
                camera.perspective.aspectRatio = positive(*perspective, "aspectRatio", projection);
            }

            camera.perspective.yfov = positive(*perspective, "yfov", projection);
            camera.perspective.znear = positive(*perspective, "znear", projection);
            if (find(*perspective, "zfar") != nullptr) {
                camera.perspective.zfar = positive(*perspective, "zfar", projection);
                if (*camera.perspective.zfar <= camera.perspective.znear) {
                    diagnostics.invalid(Problem::InvalidCamera, "the far plane of " + owner + " is not farther than its near plane");
                }
            }

            static_cast<void>(readExtensions(*perspective, projection));
        } else {
            const std::string projection = Diagnostics3D::key("orthographic", owner);
            const core::Json* orthographic = findObject(object, "orthographic", owner);
            if (orthographic == nullptr) {
                diagnostics.invalid(Problem::MissingProperty, owner + " is an orthographic camera without the key \"orthographic\"");
            }

            camera.orthographic.xmag = readFloat(require(*orthographic, "xmag", projection), "xmag", projection);
            camera.orthographic.ymag = readFloat(require(*orthographic, "ymag", projection), "ymag", projection);
            camera.orthographic.znear = readFloat(require(*orthographic, "znear", projection), "znear", projection);
            camera.orthographic.zfar = positive(*orthographic, "zfar", projection);
            if (camera.orthographic.xmag == 0.0F || camera.orthographic.ymag == 0.0F) {
                diagnostics.invalid(Problem::InvalidCamera, "the view of " + owner + " has a width or a height of zero");
            }

            if (camera.orthographic.znear < 0.0F || camera.orthographic.zfar <= camera.orthographic.znear) {
                diagnostics.invalid(Problem::InvalidCamera, "the near plane of " + owner + " is negative or not nearer than its far plane");
            }

            static_cast<void>(readExtensions(*orthographic, projection));
        }

        camera.extras = readExtras(object);
        camera.extensions = readExtensions(object, owner);
        document.cameras.push_back(std::move(camera));
    }
}

const core::Json* DocumentParser3D::findDocumentExtension(std::string_view name) const {
    const core::Json* extensions = find(root, "extensions");
    if (extensions == nullptr || !extensions->is_object()) {
        return nullptr;
    }

    return findObject(*extensions, name, "the document");
}

// The intensity and the range follow the units of the extension, lux for a directional light and candela for the others, and a spot light keeps its cone within a right angle of its direction.
void DocumentParser3D::readLights() {
    const core::Json* lights = findDocumentExtension(FormatNames3D::kLightsPunctual);
    if (lights == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kLightsPunctual, "the document");
    const std::vector<const core::Json*> items = readList(*lights, "lights", "light", holder, true);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("light", index);
        GltfLight3D light;
        light.name = readOptionalString(object, "name", owner).value_or("");
        const std::string type = readString(object, "type", owner);
        const std::optional<GltfLight3D::Type> found = FormatNames3D::LightTypes::fromName(type);
        if (!found) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("type", owner) + " holds \"" + type + "\", which is not \"directional\", \"point\" or \"spot\"");
        }

        light.type = *found;
        light.color = readColor(object, "color", owner, {1.0F, 1.0F, 1.0F}, true);
        light.intensity = readOptionalFloat(object, "intensity", owner).value_or(1.0F);
        requireRange(light.intensity, 0.0, std::numeric_limits<double>::max(), "intensity", owner);
        light.range = readOptionalFloat(object, "range", owner);
        if (light.range && !(*light.range > 0.0F)) {
            diagnostics.invalid(Problem::InvalidLight, Diagnostics3D::key("range", owner) + " is not greater than zero");
        }

        const core::Json* spot = findObject(object, "spot", owner);
        if (light.type == GltfLight3D::Type::Spot && spot == nullptr) {
            diagnostics.invalid(Problem::MissingProperty, owner + " is a spot light without the key \"spot\"");
        }

        if (light.type == GltfLight3D::Type::Spot) {
            const std::string cone = Diagnostics3D::key("spot", owner);
            light.spot.innerConeAngle = readOptionalFloat(*spot, "innerConeAngle", cone).value_or(0.0F);
            light.spot.outerConeAngle = readOptionalFloat(*spot, "outerConeAngle", cone).value_or(math::Math::kPi / 4.0F);
            const float outerConeAngle = math::AngleLimit::quarterTurn().toExact(light.spot.outerConeAngle);
            if (!math::AngleLimit::quarterTurn().holds(light.spot.outerConeAngle) || !(light.spot.innerConeAngle >= 0.0F && light.spot.innerConeAngle < outerConeAngle)) {
                diagnostics.invalid(Problem::InvalidLight, "the cone of " + owner + " does not run from an inner angle of 0 or more to a wider outer angle of at most a right angle");
            }

            light.spot.outerConeAngle = outerConeAngle;
            static_cast<void>(readExtensions(*spot, cone));
        }

        light.extras = readExtras(object);
        light.extensions = readExtensions(object, owner);
        document.lights.push_back(std::move(light));
    }
}

void DocumentParser3D::readImageLights() {
    const core::Json* lights = findDocumentExtension(FormatNames3D::kImageLights);
    if (lights == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kImageLights, "the document");
    const std::vector<const core::Json*> items = readList(*lights, "lights", "image light", holder, true);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("image light", index);
        GltfImageLight3D light;
        light.name = readOptionalString(object, "name", owner).value_or("");
        light.rotation = readRotation(object, owner);
        light.intensity = readOptionalFloat(object, "intensity", owner).value_or(1.0F);
        requireRange(light.intensity, 0.0, std::numeric_limits<double>::max(), "intensity", owner);

        const core::Json& coefficients = require(object, "irradianceCoefficients", owner);
        if (!coefficients.is_array() || coefficients.size() != light.irradianceCoefficients.size()) {
            diagnostics.invalid(Problem::WrongType, Diagnostics3D::key("irradianceCoefficients", owner) + " does not hold 9 colors of 3 numbers");
        }

        for (std::size_t band = 0; band < light.irradianceCoefficients.size(); ++band) {
            const core::Json& color = coefficients[band];
            if (!color.is_array() || color.size() != 3) {
                diagnostics.invalid(Problem::WrongType, Diagnostics3D::key("irradianceCoefficients", owner) + " does not hold 9 colors of 3 numbers");
            }

            light.irradianceCoefficients[band] = {readFloat(color[0], "irradianceCoefficients", owner), readFloat(color[1], "irradianceCoefficients", owner), readFloat(color[2], "irradianceCoefficients", owner)};
        }

        light.specularImageSize = readFaceSize(object, "specularImageSize", owner);
        const core::Json& levels = require(object, "specularImages", owner);
        if (!levels.is_array() || levels.empty()) {
            diagnostics.invalid(Problem::WrongType, Diagnostics3D::key("specularImages", owner) + " is not a list of levels of six images");
        }

        countObjects(levels.size());
        for (const core::Json& level : levels) {
            light.specularImages.push_back(readFaces(level, "specularImages", owner));
        }

        light.extras = readExtras(object);
        light.extensions = readExtensions(object, owner);
        document.imageLights.push_back(std::move(light));
    }
}

void DocumentParser3D::readLightProfiles() {
    const core::Json* profiles = findDocumentExtension(FormatNames3D::kLightProfiles);
    if (profiles == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kLightProfiles, "the document");
    const std::vector<const core::Json*> items = readList(*profiles, "lights", "light profile", holder, true);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("light profile", index);
        GltfLightProfile3D profile;
        profile.name = readOptionalString(object, "name", owner).value_or("");
        const std::optional<std::string> mimeType = readOptionalString(object, "mimeType", owner);
        if (mimeType && *mimeType != GltfLightProfile3D::kMimeType) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("mimeType", owner) + " holds \"" + *mimeType + "\", while a light profile is \"" + std::string(GltfLightProfile3D::kMimeType) + "\"");
        }

        static_cast<void>(readStorage(profile, object, owner, "light profile", Problem::InvalidValue));
        profile.extras = readExtras(object);
        profile.extensions = readExtensions(object, owner);
        document.lightProfiles.push_back(std::move(profile));
    }
}

// The decoders of the audio and of plugins tell the formats that they play, so a sound takes any media type of a sound.
void DocumentParser3D::readAudioClips(const core::Json& extension, const std::string& holder) {
    const std::vector<const core::Json*> items = readList(extension, "audio", "sound", holder, false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("sound", index);
        GltfAudioClip3D clip;
        clip.name = readOptionalString(object, "name", owner).value_or("");
        clip.mimeType = readStorage(clip, object, owner, "sound", Problem::InvalidValue);
        if (!clip.mimeType.empty() && !clip.mimeType.starts_with("audio/")) {
            diagnostics.invalid(Problem::InvalidValue, owner + " has the media type \"" + clip.mimeType + "\", which is not one of a sound, such as \"audio/mpeg\"");
        }

        clip.extras = readExtras(object);
        clip.extensions = readExtensions(object, owner);
        document.audioClips.push_back(std::move(clip));
    }
}

void DocumentParser3D::readAudioSources(const core::Json& extension, const std::string& holder) {
    const std::vector<const core::Json*> items = readList(extension, "sources", "audio source", holder, false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("audio source", index);
        // clang-format off
        const auto readPositive = [this](const core::Json& values, std::string_view key, const std::string& holderName, float fallback) {
            const float value = readOptionalFloat(values, key, holderName).value_or(fallback);
            requireRange(value, 0.0, std::numeric_limits<double>::max(), key, holderName);
            return value;
        };
        // clang-format on
        GltfAudioSource3D audio;
        audio.name = readOptionalString(object, "name", owner).value_or("");
        audio.clip = readIndex(object, "audio", owner, counts.audioClips, "sound");
        audio.gain = readPositive(object, "gain", owner, 1.0F);
        audio.loop = readBool(object, "loop", owner);
        audio.autoPlay = readBool(object, "autoPlay", owner);
        audio.extras = readExtras(object);
        audio.extensions = readExtensions(object, owner);
        if (const core::Json* values = findExtension(audio.extensions, FormatNames3D::kAudioGraph, owner)) {
            const std::string valuesOwner = Diagnostics3D::key(FormatNames3D::kAudioGraph, owner);
            GltfAudioSource3D::Playback& playback = audio.playback;
            playback.loopStart = readPositive(*values, "loopStart", valuesOwner, 0.0F);
            playback.loopEnd = readPositive(*values, "loopEnd", valuesOwner, 0.0F);
            playback.offset = readPositive(*values, "offset", valuesOwner, 0.0F);
            playback.when = readPositive(*values, "when", valuesOwner, 0.0F);
            playback.playbackRate = readPositive(*values, "playbackRate", valuesOwner, 1.0F);
            if (find(*values, "duration") != nullptr) {
                playback.duration = readPositive(*values, "duration", valuesOwner, 0.0F);
            }

            playback.priority = static_cast<int>(readOptionalInteger(*values, "priority", valuesOwner, 0, 256).value_or(128));
            if (const std::optional<std::string> state = readOptionalString(*values, "state", valuesOwner)) {
                playback.state = core::EnumNames<GltfAudioSource3D::State>::fromName(*state);
                if (!playback.state) {
                    diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("state", valuesOwner) + " holds \"" + *state + "\", which is none of \"playing\", \"paused\" and \"stopped\"");
                }
            }

            if (const std::optional<std::string> name = readOptionalString(*values, "channelInterpretation", valuesOwner)) {
                const auto interpretation = core::EnumNames<haylen::audio::SoundGraph::ChannelInterpretation>::fromName(*name);
                if (!interpretation) {
                    diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("channelInterpretation", valuesOwner) + " holds \"" + *name + "\", which is neither \"speakers\" nor \"discrete\"");
                }

                playback.channelInterpretation = *interpretation;
            }
        }

        document.audioSources.push_back(std::move(audio));
    }
}

void DocumentParser3D::readAudioEmitters(const core::Json& extension, const std::string& holder) {
    const std::vector<const core::Json*> items = readList(extension, "emitters", "audio emitter", holder, false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("audio emitter", index);
        GltfAudioEmitter3D emitter;
        emitter.name = readOptionalString(object, "name", owner).value_or("");
        emitter.gain = readOptionalFloat(object, "gain", owner).value_or(1.0F);
        requireRange(emitter.gain, 0.0, std::numeric_limits<double>::max(), "gain", owner);
        if (const core::Json* sources = find(object, "sources"); sources != nullptr && !(sources->is_array() && sources->empty())) {
            emitter.sources = readIndices(object, "sources", owner, counts.audioSources, "audio source");
        }

        const std::string type = readString(object, "type", owner);
        const core::Json* positional = findObject(object, "positional", owner);
        if (type == "positional") {
            emitter.positional = positional != nullptr ? readPositional(*positional, Diagnostics3D::key("positional", owner)) : GltfAudioEmitter3D::Positional{};
        } else if (type != "global") {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("type", owner) + " holds \"" + type + "\", which is neither \"global\" nor \"positional\"");
        } else if (positional != nullptr) {
            diagnostics.invalid(Problem::InvalidValue, owner + " is global and also holds the key \"positional\", which only a positional one takes");
        }

        emitter.extras = readExtras(object);
        emitter.extensions = readExtensions(object, owner);
        document.audioEmitters.push_back(std::move(emitter));
    }
}

GltfAudioEmitter3D::Positional DocumentParser3D::readPositional(const core::Json& object, const std::string& owner) const {
    // clang-format off
    const auto read = [this, &object, &owner](std::string_view key, float fallback, double maximum) {
        const float value = readOptionalFloat(object, key, owner).value_or(fallback);
        requireRange(value, 0.0, maximum, key, owner);
        return value;
    };
    // clang-format on
    constexpr double kAny = std::numeric_limits<double>::max();
    constexpr math::AngleLimit kTurn = math::AngleLimit::fullTurn();
    GltfAudioEmitter3D::Positional positional;
    positional.cone.innerAngle = kTurn.toExact(read("coneInnerAngle", math::Math::kTau, kTurn.getWritten()));
    positional.cone.outerAngle = kTurn.toExact(read("coneOuterAngle", math::Math::kTau, kTurn.getWritten()));
    positional.cone.outerGain = read("coneOuterGain", 0.0F, kAny);
    positional.falloff.minDistance = read("refDistance", 1.0F, kAny);
    positional.falloff.rolloff = read("rolloffFactor", 1.0F, kAny);
    if (positional.falloff.minDistance == 0.0F) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("refDistance", owner) + " holds 0, while it takes a distance above 0");
    }

    if (const float longest = read("maxDistance", 0.0F, kAny); longest > 0.0F) {
        positional.falloff.maxDistance = longest;
    }

    if (const std::optional<std::string> name = readOptionalString(object, "distanceModel", owner)) {
        const auto model = core::EnumNames<audio::SpatializerClient::DistanceModel>::fromName(*name);
        if (!model) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("distanceModel", owner) + " holds \"" + *name + "\", which is none of \"linear\", \"inverse\" and \"exponential\"");
        }

        positional.falloff.model = *model;
    }

    if (positional.falloff.model == audio::SpatializerClient::DistanceModel::Linear && !(positional.falloff.maxDistance > positional.falloff.minDistance && std::isfinite(positional.falloff.maxDistance))) {
        diagnostics.invalid(Problem::InvalidValue, owner + " fades linearly and so needs a \"maxDistance\" above its \"refDistance\"");
    }

    return positional;
}

void DocumentParser3D::readAudioGraphs() {
    const core::Json* extension = findDocumentExtension(FormatNames3D::kAudioGraph);
    if (extension == nullptr) {
        return;
    }

    for (const core::Json* graph : readList(*extension, "graphs", "audio graph", Diagnostics3D::key(FormatNames3D::kAudioGraph, "the document"), true)) {
        const auto nodes = graph->find("nodes");
        countObjects(nodes != graph->end() && nodes->is_array() ? nodes->size() : 0);
        document.audioGraphs.push_back(AudioGraphParser3D::parse(*graph, {.sources = counts.audioSources, .emitters = counts.audioEmitters}));
    }
}

void DocumentParser3D::readVariants() {
    const core::Json* variants = findDocumentExtension(FormatNames3D::kMaterialsVariants);
    if (variants == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kMaterialsVariants, "the document");
    const std::vector<const core::Json*> items = readList(*variants, "variants", "variant", holder, true);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const std::string owner = Diagnostics3D::item("variant", index);
        document.variants.push_back(readString(*items[index], "name", owner));
        static_cast<void>(readExtensions(*items[index], owner));
    }
}

// A graph that breaks a rule of the extension keeps the sentence that says which one, since the model shows without its behavior.
void DocumentParser3D::readBehaviors() {
    const core::Json* interactivity = findDocumentExtension(FormatNames3D::kInteractivity);
    if (interactivity == nullptr) {
        return;
    }

    const std::string holder = Diagnostics3D::key(FormatNames3D::kInteractivity, "the document");
    for (const core::Json* graph : readList(*interactivity, "graphs", "behavior graph", holder, true)) {
        const auto nodes = graph->find("nodes");
        countObjects(nodes != graph->end() && nodes->is_array() ? nodes->size() : 0);
        document.behaviors.push_back(BehaviorParser3D::parse(*graph));
    }

    document.behavior = readOptionalIndex(*interactivity, "graph", holder, document.behaviors.size(), "behavior graph").value_or(0);
}

// The packets come last, once every object that names one is read, and the asset takes its extensions here, since the asset is read before the list of the extensions that the file uses.
void DocumentParser3D::readXmpPackets() {
    if (const core::Json* packets = findDocumentExtension(FormatNames3D::kXmp)) {
        const std::string holder = Diagnostics3D::key(FormatNames3D::kXmp, "the document");
        for (const core::Json* packet : readList(*packets, "packets", "packet", holder, true)) {
            document.xmpPackets.push_back(*packet);
        }
    }

    document.asset.extensions = readExtensions(require(root, "asset", "the document"), "the asset");
    checkXmpPacket(document.asset.extensions, "the asset");
    for (std::size_t index = 0; index < document.scenes.size(); ++index) {
        checkXmpPacket(document.scenes[index].extensions, Diagnostics3D::item("scene", index));
    }

    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        checkXmpPacket(document.nodes[index].extensions, Diagnostics3D::item("node", index));
    }

    for (std::size_t index = 0; index < document.meshes.size(); ++index) {
        checkXmpPacket(document.meshes[index].extensions, Diagnostics3D::item("mesh", index));
    }

    for (std::size_t index = 0; index < document.materials.size(); ++index) {
        checkXmpPacket(document.materials[index].extensions, Diagnostics3D::item("material", index));
    }

    for (std::size_t index = 0; index < document.images.size(); ++index) {
        checkXmpPacket(document.images[index].extensions, Diagnostics3D::item("image", index));
    }

    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        checkXmpPacket(document.animations[index].extensions, Diagnostics3D::item("animation", index));
    }
}

void DocumentParser3D::checkXmpPacket(const core::Json& extensions, const std::string& owner) const {
    if (const core::Json* metadata = findExtension(extensions, FormatNames3D::kXmp, owner)) {
        static_cast<void>(readIndex(*metadata, "packet", Diagnostics3D::key(FormatNames3D::kXmp, owner), counts.xmpPackets, "packet"));
    }
}

bool DocumentParser3D::readNodeFlag(const core::Json& extensions, std::string_view extension, std::string_view key, const std::string& owner) const {
    const core::Json* object = findExtension(extensions, extension, owner);
    if (object == nullptr || find(*object, key) == nullptr) {
        return true;
    }

    return readBool(*object, key, Diagnostics3D::key(extension, owner));
}

std::vector<std::size_t> DocumentParser3D::readLevels(const core::Json& extensions, const std::string& owner, std::size_t self, std::size_t count, std::string_view kind) {
    const core::Json* lod = findExtension(extensions, FormatNames3D::kLod, owner);
    if (lod == nullptr) {
        return {};
    }

    const std::string lodOwner = Diagnostics3D::key(FormatNames3D::kLod, owner);
    if (find(*lod, "ids") == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, lodOwner + " lacks the key \"ids\"");
    }

    std::vector<std::size_t> levels = readIndices(*lod, "ids", lodOwner, count, kind);
    if (std::ranges::find(levels, self) != levels.end()) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("ids", lodOwner) + " names the " + std::string(kind) + " itself as a lower level");
    }

    return levels;
}

std::vector<float> DocumentParser3D::readCoverages(const GltfNode3D& node, const std::string& owner) {
    if (node.lods.empty() || find(node.extras, FormatNames3D::kScreenCoverage) == nullptr) {
        return {};
    }

    const std::string extrasOwner = Diagnostics3D::key("extras", owner);
    std::vector<float> coverages = readFloats(node.extras, FormatNames3D::kScreenCoverage, extrasOwner, std::nullopt);
    const bool counted = coverages.size() == node.lods.size() || coverages.size() == node.lods.size() + 1;
    const bool descending = std::ranges::adjacent_find(coverages, std::ranges::less_equal()) == coverages.end();
    const bool bounded = std::ranges::all_of(coverages, [](float coverage) { return coverage >= 0.0F && coverage < 1.0F; });
    if (counted && descending && bounded) {
        return coverages;
    }

    const std::string reason = counted ? "they do not go down from below 1 to 0" : std::format("they are {} for {} levels of detail", coverages.size(), node.lods.size() + 1);
    core::Log::warning("The shares of the screen in \"{}\" of {} of the glTF file \"{}\" were left out, since {}, so the node draws its first level of detail at every distance.", FormatNames3D::kScreenCoverage, owner, diagnostics.getFile(), reason);
    return {};
}

std::vector<float> DocumentParser3D::readLodErrors(const GltfNode3D& node, const std::string& owner) {
    const core::Json* object = findObject(node.extensions, FormatNames3D::kLodErrors, owner);
    if (object == nullptr) {
        return {};
    }

    const std::string errorsOwner = Diagnostics3D::key(FormatNames3D::kLodErrors, owner);
    std::vector<float> errors = readFloats(*object, "errors", errorsOwner, node.lods.size());
    if (errors.empty() || std::ranges::any_of(errors, [](float error) { return !(error > 0.0F && error < 1.0F); })) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("errors", errorsOwner) + " needs one share of the size of the mesh above 0 and below 1 for each lower level of detail");
    }

    return errors;
}

GltfAnimation3D DocumentParser3D::readAnimation(const core::Json& object, const std::string& owner) {
    GltfAnimation3D animation;
    animation.name = readOptionalString(object, "name", owner).value_or("");
    const std::vector<const core::Json*> samplers = readList(object, "samplers", "sampler", owner, true);
    for (std::size_t index = 0; index < samplers.size(); ++index) {
        const core::Json& entry = *samplers[index];
        const std::string samplerOwner = Diagnostics3D::item("sampler", index, owner);
        GltfAnimation3D::Sampler sampler;
        sampler.input = readIndex(entry, "input", samplerOwner, counts.accessors, "accessor");
        sampler.output = readIndex(entry, "output", samplerOwner, counts.accessors, "accessor");
        if (const std::optional<std::string> interpolation = readOptionalString(entry, "interpolation", samplerOwner)) {
            const std::optional<animation::Interpolation> found = FormatNames3D::Interpolations::fromName(*interpolation);
            if (!found) {
                diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("interpolation", samplerOwner) + " holds \"" + *interpolation + "\", which is none of \"STEP\", \"LINEAR\" and \"CUBICSPLINE\"");
            }

            sampler.interpolation = *found;
        }

        sampler.extras = readExtras(entry);
        sampler.extensions = readExtensions(entry, samplerOwner);
        animation.samplers.push_back(std::move(sampler));
    }

    const std::vector<const core::Json*> channels = readList(object, "channels", "channel", owner, true);
    for (std::size_t index = 0; index < channels.size(); ++index) {
        const core::Json& entry = *channels[index];
        const std::string channelOwner = Diagnostics3D::item("channel", index, owner);
        GltfAnimation3D::Channel channel;
        channel.sampler = readIndex(entry, "sampler", channelOwner, animation.samplers.size(), "sampler");
        const std::string targetOwner = Diagnostics3D::key("target", channelOwner);
        const core::Json* target = findObject(entry, "target", channelOwner);
        if (target == nullptr) {
            diagnostics.invalid(Problem::MissingProperty, channelOwner + " lacks the key \"target\"");
        }

        channel.node = readOptionalIndex(*target, "node", targetOwner, counts.nodes, "node");
        const std::string path = readString(*target, "path", targetOwner);
        const std::optional<GltfAnimation3D::Path> found = FormatNames3D::Paths::fromName(path);
        channel.targetExtras = readExtras(*target);
        channel.targetExtensions = readExtensions(*target, targetOwner);
        channel.extras = readExtras(entry);
        channel.extensions = readExtensions(entry, channelOwner);

        // A path that neither glTF 2.0 nor `KHR_animation_pointer` defines belongs to another extension, whose channel stays out of the channels of the file.
        if (!found) {
            continue;
        }

        channel.path = *found;
        if (channel.path == GltfAnimation3D::Path::Pointer) {
            channel.pointer = readPointer(channel, targetOwner);
        }

        animation.channels.push_back(std::move(channel));
    }

    animation.extras = readExtras(object);
    animation.extensions = readExtensions(object, owner);
    return animation;
}

// A channel of `KHR_animation_pointer` names its property by the JSON pointer in the extension of its target, and no node.
std::string DocumentParser3D::readPointer(const GltfAnimation3D::Channel& channel, const std::string& owner) {
    if (channel.node) {
        diagnostics.invalid(Problem::InvalidValue, owner + " names a node and the path \"pointer\", whose property its pointer names alone");
    }

    const std::string extensionOwner = Diagnostics3D::key(FormatNames3D::kAnimationPointer, owner);
    const core::Json* extension = findExtension(channel.targetExtensions, FormatNames3D::kAnimationPointer, owner);
    if (extension == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, owner + " has the path \"pointer\" and lacks the extension \"KHR_animation_pointer\" that holds the pointer");
    }

    std::string pointer = readString(*extension, "pointer", extensionOwner);
    if (!pointer.starts_with('/')) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key("pointer", extensionOwner) + " holds \"" + pointer + "\", which is no JSON pointer that starts with a slash");
    }

    return pointer;
}

void DocumentParser3D::readAnimations() {
    const std::vector<const core::Json*> items = readList(root, "animations", "animation", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        document.animations.push_back(readAnimation(*items[index], Diagnostics3D::item("animation", index)));
    }
}

void DocumentParser3D::readScenes() {
    const std::vector<const core::Json*> items = readList(root, "scenes", "scene", "the document", false);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const core::Json& object = *items[index];
        const std::string owner = Diagnostics3D::item("scene", index);
        GltfScene3D scene;
        scene.name = readOptionalString(object, "name", owner).value_or("");
        scene.nodes = readIndices(object, "nodes", owner, counts.nodes, "node");
        scene.extras = readExtras(object);
        scene.extensions = readExtensions(object, owner);
        if (const core::Json* light = findExtension(scene.extensions, FormatNames3D::kImageLights, owner)) {
            scene.imageLight = readIndex(*light, "light", Diagnostics3D::key(FormatNames3D::kImageLights, owner), document.imageLights.size(), "image light");
        }

        if (const core::Json* audio = findExtension(scene.extensions, FormatNames3D::kAudioEmitter, owner)) {
            const std::string audioOwner = Diagnostics3D::key(FormatNames3D::kAudioEmitter, owner);
            scene.audioEmitters = readIndices(*audio, "emitters", audioOwner, counts.audioEmitters, "audio emitter");
            for (const std::size_t emitter : scene.audioEmitters) {
                if (document.audioEmitters[emitter].positional) {
                    diagnostics.invalid(Problem::InvalidValue, audioOwner + " names audio emitter " + std::to_string(emitter) + ", a positional one, which only a node places");
                }
            }
        }

        document.scenes.push_back(std::move(scene));
    }
}

std::vector<const core::Json*> DocumentParser3D::readList(const core::Json& owner, std::string_view key, std::string_view itemKind, const std::string& ownerName, bool required) {
    std::vector<const core::Json*> items;
    const core::Json* list = required ? &require(owner, key, ownerName) : find(owner, key);
    if (list == nullptr) {
        return items;
    }

    if (!list->is_array()) {
        wrongType(key, ownerName, "an array");
    }

    if (list->empty()) {
        diagnostics.invalid(Problem::EmptyElement, Diagnostics3D::key(key, ownerName) + " is an empty list");
    }

    countObjects(list->size());
    items.reserve(list->size());
    for (std::size_t index = 0; index < list->size(); ++index) {
        const core::Json& item = list->at(index);
        if (!item.is_object()) {
            diagnostics.invalid(Problem::WrongType, Diagnostics3D::item(itemKind, index) + " of " + ownerName + " holds " + std::string(describeType(item)) + " where an object belongs");
        }

        items.push_back(&item);
    }

    return items;
}

void DocumentParser3D::countObjects(std::size_t count) {
    if (count > limits.maxObjects - std::min(objects, limits.maxObjects)) {
        diagnostics.exceed("maxObjects", limits.maxObjects, "holds too many objects");
    }

    objects += count;
}

const core::Json* DocumentParser3D::find(const core::Json& object, std::string_view key) const {
    const auto found = object.find(key);
    return found == object.end() ? nullptr : &*found;
}

const core::Json& DocumentParser3D::require(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        diagnostics.invalid(Problem::MissingProperty, owner + " lacks the key \"" + std::string(key) + "\"");
    }

    return *value;
}

const core::Json* DocumentParser3D::findObject(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value != nullptr && !value->is_object()) {
        wrongType(key, owner, "an object");
    }

    return value;
}

std::string DocumentParser3D::readString(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json& value = require(object, key, owner);
    if (!value.is_string()) {
        wrongType(key, owner, "a string");
    }

    return value.get<std::string>();
}

std::optional<std::string> DocumentParser3D::readOptionalString(const core::Json& object, std::string_view key, const std::string& owner) const {
    if (find(object, key) == nullptr) {
        return std::nullopt;
    }

    return readString(object, key, owner);
}

bool DocumentParser3D::readBool(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return false;
    }

    if (!value->is_boolean()) {
        wrongType(key, owner, "true or false");
    }

    return value->get<bool>();
}

std::uint64_t DocumentParser3D::readInteger(const core::Json& value, std::string_view key, const std::string& owner, std::uint64_t minimum, std::uint64_t maximum) const {
    std::uint64_t number = 0;
    if (value.is_number_unsigned()) {
        number = value.get<std::uint64_t>();
    } else if (value.is_number_integer()) {
        if (value.get<std::int64_t>() < 0) {
            diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " is negative");
        }

        number = static_cast<std::uint64_t>(value.get<std::int64_t>());
    } else if (value.is_number_float()) {
        // A whole number may be written with a fraction of zero or an exponent.
        const double real = value.get<double>();
        if (!std::isfinite(real) || real != std::floor(real) || real < 0.0 || real >= 18446744073709551616.0) {
            diagnostics.invalid(Problem::WrongType, Diagnostics3D::key(key, owner) + " holds " + value.dump() + ", which is not a whole number that is not negative");
        }

        number = static_cast<std::uint64_t>(real);
    } else {
        wrongType(key, owner, "a whole number");
    }

    if (number < minimum || number > maximum) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds " + std::to_string(number) + ", outside the range from " + std::to_string(minimum) + " to " + std::to_string(maximum));
    }

    return number;
}

std::optional<std::uint64_t> DocumentParser3D::readOptionalInteger(const core::Json& object, std::string_view key, const std::string& owner, std::uint64_t minimum, std::uint64_t maximum) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    return readInteger(*value, key, owner, minimum, maximum);
}

std::size_t DocumentParser3D::readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const {
    const std::uint64_t index = readInteger(require(object, key, owner), key, owner, 0, std::numeric_limits<std::uint64_t>::max());
    requireIndex(index, key, owner, count, kind);
    return static_cast<std::size_t>(index);
}

void DocumentParser3D::requireIndex(std::uint64_t index, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const {
    if (index >= count) {
        diagnostics.invalid(Problem::InvalidIndex, Diagnostics3D::key(key, owner) + " names " + std::string(kind) + " " + std::to_string(index) + ", which the file lacks");
    }
}

std::optional<std::size_t> DocumentParser3D::readOptionalIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const {
    if (find(object, key) == nullptr) {
        return std::nullopt;
    }

    return readIndex(object, key, owner, count, kind);
}

std::vector<std::size_t> DocumentParser3D::readIndices(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) {
    std::vector<std::size_t> indices;
    const core::Json* list = find(object, key);
    if (list == nullptr) {
        return indices;
    }

    if (!list->is_array()) {
        wrongType(key, owner, "an array of indices");
    }

    if (list->empty()) {
        diagnostics.invalid(Problem::EmptyElement, Diagnostics3D::key(key, owner) + " is an empty list");
    }

    countObjects(list->size());
    std::set<std::size_t> seen;
    for (const core::Json& entry : *list) {
        const std::uint64_t index = readInteger(entry, key, owner, 0, std::numeric_limits<std::uint64_t>::max());
        requireIndex(index, key, owner, count, kind);

        if (!seen.insert(static_cast<std::size_t>(index)).second) {
            diagnostics.invalid(Problem::DuplicateElement, Diagnostics3D::key(key, owner) + " names " + std::string(kind) + " " + std::to_string(index) + " twice");
        }

        indices.push_back(static_cast<std::size_t>(index));
    }

    return indices;
}

double DocumentParser3D::readNumber(const core::Json& value, std::string_view key, const std::string& owner) const {
    if (!value.is_number()) {
        wrongType(key, owner, "a number");
    }

    const double number = value.get<double>();
    if (!std::isfinite(number)) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds a number that is not finite");
    }

    return number;
}

float DocumentParser3D::readFloat(const core::Json& value, std::string_view key, const std::string& owner) const {
    const double number = readNumber(value, key, owner);
    if (std::abs(number) > static_cast<double>(std::numeric_limits<float>::max())) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds the number " + value.dump() + ", which lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds");
    }

    return static_cast<float>(number);
}

std::optional<float> DocumentParser3D::readOptionalFloat(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    return readFloat(*value, key, owner);
}

std::vector<float> DocumentParser3D::readFloats(const core::Json& object, std::string_view key, const std::string& owner, std::optional<std::size_t> size) {
    const core::Json& list = require(object, key, owner);
    if (!list.is_array() || (size && list.size() != *size) || list.empty()) {
        diagnostics.invalid(Problem::WrongType, Diagnostics3D::key(key, owner) + " does not hold " + (size ? std::to_string(*size) + " numbers" : std::string("a list of numbers")));
    }

    countObjects(list.size());
    std::vector<float> values;
    values.reserve(list.size());
    for (const core::Json& entry : list) {
        values.push_back(readFloat(entry, key, owner));
    }

    return values;
}

core::Json DocumentParser3D::readExtras(const core::Json& object) const {
    const core::Json* extras = find(object, "extras");
    return extras == nullptr ? core::Json() : *extras;
}

core::Json DocumentParser3D::readExtensions(const core::Json& object, const std::string& owner) const {
    const core::Json* extensions = find(object, "extensions");
    if (extensions == nullptr) {
        return core::Json();
    }

    if (!extensions->is_object()) {
        wrongType("extensions", owner, "an object");
    }

    for (const auto& [name, value] : extensions->items()) {
        if (!isUsed(name)) {
            diagnostics.invalid(Problem::UndeclaredExtension, owner + " uses the extension \"" + name + "\", which the list \"extensionsUsed\" of the file lacks");
        }
    }

    return *extensions;
}

void DocumentParser3D::requireRange(double value, double minimum, double maximum, std::string_view key, const std::string& owner) const {
    if (value < minimum || value > maximum) {
        diagnostics.invalid(Problem::InvalidValue, Diagnostics3D::key(key, owner) + " holds " + core::Json(value).dump() + ", outside the range from " + core::Json(minimum).dump() + " to " + core::Json(maximum).dump());
    }
}

void DocumentParser3D::wrongType(std::string_view key, const std::string& owner, std::string_view expected) const {
    diagnostics.invalid(Problem::WrongType, Diagnostics3D::key(key, owner) + " does not hold " + std::string(expected));
}

std::string_view DocumentParser3D::describeType(const core::Json& value) noexcept {
    if (value.is_object()) {
        return "an object";
    }

    if (value.is_array()) {
        return "an array";
    }

    if (value.is_string()) {
        return "a string";
    }

    if (value.is_number()) {
        return "a number";
    }

    if (value.is_boolean()) {
        return "true or false";
    }

    return "null";
}

bool DocumentParser3D::isUsed(std::string_view extension) const noexcept {
    return usedNames.contains(extension);
}

bool DocumentParser3D::isRequired(std::string_view extension) const noexcept {
    return requiredNames.contains(extension);
}

} // namespace haylen::gltf
