#include "model/GltfRepacker.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/gltf/AccessorView3D.hpp"
#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/gltf/GltfWriter3D.hpp"
#include "haylen/io/Path.hpp"
#include "model/OutputFile.hpp"

namespace haylen::tools::model {

// The reader refuses a file that requires an extension it does not know, so such an extension only adds to what the file shows without it.
GltfRepacker::GltfRepacker(const gltf::GltfDocument3D& source, core::Json text) : document(source), json(std::move(text)) {
    for (const std::string& extension : document.extensionsUsed) {
        const bool known = std::ranges::find(gltf::GltfReader3D::kSupportedExtensions, extension) != gltf::GltfReader3D::kSupportedExtensions.end();
        if (!known && holdsNumbers(json, extension)) {
            eraseExtension(json, extension);
            unmarkExtension(json, extension);
            droppedExtensions.push_back(extension);
        }
    }
}

bool GltfRepacker::holdsNumbers(const core::Json& part, const std::string& extension) {
    if (part.is_array()) {
        return std::ranges::any_of(part, [&extension](const core::Json& item) { return holdsNumbers(item, extension); });
    }
    if (!part.is_object()) {
        return false;
    }

    const auto extensions = part.find("extensions");
    if (extensions != part.end() && extensions->contains(extension) && holdsNumber(extensions->at(extension))) {
        return true;
    }

    for (const auto& [key, value] : part.items()) {
        if (key != "extras" && holdsNumbers(value, extension)) {
            return true;
        }
    }
    return false;
}

bool GltfRepacker::holdsNumber(const core::Json& value) {
    return value.is_number_integer() || (value.is_structured() && std::ranges::any_of(value, &GltfRepacker::holdsNumber));
}

void GltfRepacker::eraseExtension(core::Json& part, const std::string& extension) {
    if (part.is_object() && part.contains("extensions") && part["extensions"].is_object()) {
        part["extensions"].erase(extension);
        if (part["extensions"].empty()) {
            part.erase("extensions");
        }
    }
    if (part.is_array()) {
        for (core::Json& item : part) {
            eraseExtension(item, extension);
        }
    } else if (part.is_object()) {
        for (auto& [key, value] : part.items()) {
            if (key != "extras") {
                eraseExtension(value, extension);
            }
        }
    }
}

std::size_t GltfRepacker::add(Data data) {
    const std::uint32_t stride = getStride(data);
    views.push_back({.bytes = spread(data, stride), .stride = stride, .count = data.count, .use = data.use, .resource = false});
    describedAccessors.push_back(describe(data, views.size() - 1, 0));
    return describedAccessors.size() - 1;
}

std::vector<std::size_t> GltfRepacker::addShared(std::vector<Data> parts) {
    if (parts.empty()) {
        return {};
    }

    const Data& first = parts.front();
    const std::uint32_t stride = getStride(first);
    View view{.bytes = {}, .stride = stride, .count = 0, .use = first.use, .resource = false};
    std::vector<std::size_t> indices;
    for (const Data& part : parts) {
        if (part.componentType != first.componentType || part.type != first.type || part.use != first.use) {
            throw std::invalid_argument("The accessors of one buffer view need one component type, one type and one use.");
        }

        const std::vector<std::uint8_t> bytes = spread(part, stride);
        describedAccessors.push_back(describe(part, views.size(), view.bytes.size()));
        indices.push_back(describedAccessors.size() - 1);
        view.bytes.insert(view.bytes.end(), bytes.begin(), bytes.end());
        view.count += part.count;
    }

    views.push_back(std::move(view));
    return indices;
}

void GltfRepacker::addCopyAttribute(std::size_t node, std::string_view attribute, Data data) {
    copyAttributes.push_back({.node = node, .name = std::string(attribute), .accessor = add(std::move(data))});
}

std::size_t GltfRepacker::addResource(std::vector<std::uint8_t> bytes) {
    views.push_back({.bytes = std::move(bytes), .stride = 0, .count = 0, .use = Use::Other, .resource = true});
    return views.size() - 1;
}

void GltfRepacker::replacePrimitive(std::size_t mesh, std::size_t primitive) {
    replacedPrimitives.emplace(mesh, primitive);
}

void GltfRepacker::replaceImage(std::size_t image, std::vector<std::uint8_t> bytes, std::string_view mimeType) {
    core::Json& replaced = json["images"][image];
    replaced.erase("uri");
    replaced["bufferView"] = addResource(std::move(bytes));
    replaced["mimeType"] = mimeType;
    replacedImages.insert(image);
}

void GltfRepacker::dropImages(const std::set<std::size_t>& images) {
    droppedImages.insert(images.begin(), images.end());
}

void GltfRepacker::replaceAnimations(core::Json animations) {
    json["animations"] = std::move(animations);
    animationsReplaced = true;
}

// The meshes that a preparation wrote already name their new accessors, and every other reference names an accessor or a resource of the document, which the written file holds once for each use.
GltfRepacker::File GltfRepacker::write(const std::set<std::size_t>& written, bool compress) {
    renameMeshes(written);
    renameSkins();
    renameAnimations();
    renameInstances();
    renameProbes();
    renameImages();
    renameResources("KHR_texture_video", "videos");
    renameResources("KHR_audio_emitter", "audio");
    renameResources("EXT_lights_ies", "lights");

    // The data that the document decoded is plain now, so the extensions that compressed it go, and the buffers are those of the written file alone.
    File file;
    std::uint64_t fallback = 0;
    json["bufferViews"] = writeViews(compress, file.binary, fallback);
    json["accessors"] = describedAccessors;
    json["buffers"] = core::Json::array();
    if (!file.binary.empty()) {
        json["buffers"].push_back({{"byteLength", file.binary.size()}});
    }
    if (fallback > 0) {
        json["buffers"].push_back({{"byteLength", fallback}, {"extensions", {{gltf::MeshoptEncoder3D::kExtension, {{"fallback", true}}}}}});
    }

    for (const std::string_view extension : kDecodedExtensions) {
        unmarkExtension(json, extension);
    }
    if (fallback > 0) {
        markExtension(json, gltf::MeshoptEncoder3D::kExtension, true);
    }

    // The format takes no empty lists of these.
    for (const char* list : {"bufferViews", "accessors", "buffers", "images", "animations"}) {
        if (json.contains(list) && json[list].empty()) {
            json.erase(list);
        }
    }

    file.json = json;
    return file;
}

std::size_t GltfRepacker::keep(std::size_t accessor, Use use) {
    const auto found = kept.find({accessor, use});
    if (found != kept.end()) {
        return found->second;
    }

    // An accessor without data, such as those of compressed splats, tells its count and its bounds alone.
    const gltf::GltfAccessor3D& source = document.accessors.at(accessor);
    std::size_t index = describedAccessors.size();
    if (source.bufferView || source.sparse) {
        index = add(readAccessor(accessor, use));
    } else {
        describedAccessors.push_back(describe({.componentType = source.componentType, .type = source.type, .normalized = source.normalized, .count = source.count, .bytes = {}, .min = source.min, .max = source.max, .use = use}));
    }

    kept.emplace(std::pair{accessor, use}, index);
    return index;
}

std::size_t GltfRepacker::keepResource(std::size_t view) {
    const auto found = keptResources.find(view);
    if (found != keptResources.end()) {
        return found->second;
    }

    const gltf::GltfBufferView3D& source = document.bufferViews.at(view);
    const std::vector<std::uint8_t>& data = document.buffers.at(source.buffer).data;
    const auto first = data.begin() + static_cast<std::ptrdiff_t>(source.byteOffset);
    const std::size_t index = addResource({first, first + static_cast<std::ptrdiff_t>(source.byteLength)});
    keptResources.emplace(view, index);
    return index;
}

void GltfRepacker::renameMeshes(const std::set<std::size_t>& written) {
    if (!json.contains("meshes")) {
        return;
    }

    for (std::size_t mesh = 0; mesh < json["meshes"].size(); ++mesh) {
        if (written.contains(mesh)) {
            continue;
        }

        core::Json& primitives = json["meshes"][mesh]["primitives"];
        for (std::size_t primitive = 0; primitive < primitives.size(); ++primitive) {
            if (!replacedPrimitives.contains({mesh, primitive})) {
                renamePrimitive(primitives[primitive], document.meshes[mesh].manifold.has_value());
            }
        }

        if (document.meshes[mesh].manifold) {
            renameManifold(json["meshes"][mesh]);
        }
    }
}

// The points of an octree and compressed splats keep the buffer view that they take whole beside their attributes.
void GltfRepacker::renamePrimitive(core::Json& primitive, bool manifold) {
    core::Json extensions = primitive.value("extensions", core::Json::object());
    const bool octree = extensions.contains(gltf::FormatNames3D::kPointOctree);
    const Use use = octree ? Use::Points : Use::Vertices;
    renameAttributes(primitive["attributes"], use);
    if (primitive.contains("targets")) {
        for (core::Json& target : primitive["targets"]) {
            renameAttributes(target, use);
        }
    }

    const bool triangles = primitive.value("mode", 4) == 4;
    if (primitive.contains("indices") && !manifold) {
        primitive["indices"] = keep(primitive["indices"].get<std::size_t>(), triangles ? Use::Triangles : Use::Other);
    }

    if (extensions.empty()) {
        return;
    }

    if (octree) {
        renameView(extensions[gltf::FormatNames3D::kPointOctree]);
    }

    const core::Json::json_pointer spz = core::Json::json_pointer() / std::string(gltf::FormatNames3D::kGaussianSplatting) / "extensions" / std::string(gltf::FormatNames3D::kSpzCompression);
    if (extensions.contains(spz)) {
        renameView(extensions[spz]);
    }

    extensions.erase("KHR_draco_mesh_compression");
    primitive["extensions"] = std::move(extensions);
}

void GltfRepacker::renameView(core::Json& holder) {
    holder["bufferView"] = keepResource(holder["bufferView"].get<std::size_t>());
}

// The indices of the primitives of a manifold mesh lie in one buffer view, in the widest component type among them, in the exact order that the merges of its manifold name, and the manifold names the positions that its primitives share.
void GltfRepacker::renameManifold(core::Json& mesh) {
    std::vector<Data> parts;
    gltf::GltfAccessor3D::ComponentType widest = gltf::GltfAccessor3D::ComponentType::UnsignedByte;
    for (const core::Json& primitive : mesh["primitives"]) {
        parts.push_back(readAccessor(primitive["indices"].get<std::size_t>(), Use::OrderedIndices));
        if (gltf::GltfAccessor3D::getComponentSize(parts.back().componentType) > gltf::GltfAccessor3D::getComponentSize(widest)) {
            widest = parts.back().componentType;
        }
    }

    for (Data& part : parts) {
        part = widen(std::move(part), widest);
    }

    const std::vector<std::size_t> indices = addShared(std::move(parts));
    for (std::size_t primitive = 0; primitive < indices.size(); ++primitive) {
        mesh["primitives"][primitive]["indices"] = indices[primitive];
    }

    core::Json& manifold = mesh["extensions"]["EXT_mesh_manifold"];
    renameAttributes(manifold["manifoldPrimitive"]["attributes"], Use::Vertices);
    manifold["manifoldPrimitive"]["indices"] = keep(manifold["manifoldPrimitive"]["indices"].get<std::size_t>(), Use::OrderedIndices);
    for (const char* merges : {"mergeIndices", "mergeValues"}) {
        if (manifold.contains(merges)) {
            manifold[merges] = keep(manifold[merges].get<std::size_t>(), Use::Other);
        }
    }
}

void GltfRepacker::renameSkins() {
    if (!json.contains("skins")) {
        return;
    }

    for (core::Json& skin : json["skins"]) {
        if (skin.contains("inverseBindMatrices")) {
            skin["inverseBindMatrices"] = keep(skin["inverseBindMatrices"].get<std::size_t>(), Use::Other);
        }
    }
}

void GltfRepacker::renameAnimations() {
    if (!json.contains("animations") || animationsReplaced) {
        return;
    }

    for (core::Json& animation : json["animations"]) {
        for (core::Json& sampler : animation["samplers"]) {
            sampler["input"] = keep(sampler["input"].get<std::size_t>(), Use::Other);
            sampler["output"] = keep(sampler["output"].get<std::size_t>(), Use::Other);
        }
    }
}

void GltfRepacker::renameInstances() {
    if (!json.contains("nodes")) {
        return;
    }

    for (core::Json& node : json["nodes"]) {
        if (node.contains("extensions") && node["extensions"].contains("EXT_mesh_gpu_instancing")) {
            renameAttributes(node["extensions"]["EXT_mesh_gpu_instancing"]["attributes"], Use::Other);
        }
    }

    for (const CopyAttribute& attribute : copyAttributes) {
        json["nodes"][attribute.node]["extensions"]["EXT_mesh_gpu_instancing"]["attributes"][attribute.name] = attribute.accessor;
    }
}

void GltfRepacker::renameProbes() {
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (!document.nodes[node].lightProbes) {
            continue;
        }

        core::Json& probes = json["nodes"][node]["extensions"][gltf::FormatNames3D::kLightProbes];
        probes["harmonics"] = keep(probes["harmonics"].get<std::size_t>(), Use::Other);
        if (probes.contains("weights")) {
            probes["weights"] = keep(probes["weights"].get<std::size_t>(), Use::Other);
        }
    }
}

// The images that a preparation leaves out move the others up, so the textures and the cubes of light name the new places.
void GltfRepacker::renameImages() {
    if (!json.contains("images")) {
        return;
    }

    std::vector<std::size_t> places;
    core::Json images = core::Json::array();
    for (std::size_t index = 0; index < json["images"].size(); ++index) {
        places.push_back(images.size());
        if (droppedImages.contains(index)) {
            continue;
        }

        core::Json image = json["images"][index];
        if (image.contains("bufferView") && !replacedImages.contains(index)) {
            image["bufferView"] = keepResource(image["bufferView"].get<std::size_t>());
        }
        images.push_back(std::move(image));
    }
    json["images"] = std::move(images);
    if (droppedImages.empty()) {
        return;
    }

    for (core::Json& texture : json["textures"]) {
        if (texture.contains("source")) {
            texture["source"] = places[texture["source"].get<std::size_t>()];
        }

        for (const gltf::FormatNames3D::ImageSource& kind : gltf::FormatNames3D::kImageSources) {
            const std::string extension(kind.extension);
            if (texture.contains("extensions") && texture["extensions"].contains(extension)) {
                core::Json& source = texture["extensions"][extension]["source"];
                source = places[source.get<std::size_t>()];
            }
        }
    }

    renameFaces(places);
}

void GltfRepacker::renameFaces(const std::vector<std::size_t>& places) {
    // clang-format off
    const auto rename = [&places](core::Json& faces) {
        for (core::Json& image : faces) {
            image = places[image.get<std::size_t>()];
        }
    };
    // clang-format on
    if (!document.imageLights.empty()) {
        for (core::Json& light : json["extensions"]["EXT_lights_image_based"]["lights"]) {
            std::ranges::for_each(light["specularImages"], rename);
        }
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (document.nodes[node].reflectionProbe) {
            rename(json["nodes"][node]["extensions"][gltf::FormatNames3D::kReflectionProbe]["faces"]);
        }
    }
}

void GltfRepacker::renameResources(std::string_view extension, std::string_view list) {
    if (!json.contains("extensions") || !json["extensions"].contains(extension) || !json["extensions"][extension].contains(list)) {
        return;
    }

    for (core::Json& item : json["extensions"][extension][list]) {
        if (item.contains("bufferView")) {
            renameView(item);
        }
    }
}

void GltfRepacker::renameAttributes(core::Json& attributes, Use use) {
    for (auto& [name, accessor] : attributes.items()) {
        accessor = keep(accessor.get<std::size_t>(), use);
    }
}

// Each element keeps the numbers it stores, so integers stay exact, and the values of a sparse part take their places.
GltfRepacker::Data GltfRepacker::readAccessor(std::size_t accessor, Use use) const {
    const gltf::AccessorView3D view(document, accessor);
    const gltf::GltfAccessor3D& source = view.getAccessor();
    const std::size_t size = gltf::GltfAccessor3D::getComponentSize(source.componentType);
    const std::size_t components = view.getComponents();
    const bool matrix = source.type == gltf::GltfAccessor3D::Type::Mat2 || source.type == gltf::GltfAccessor3D::Type::Mat3 || source.type == gltf::GltfAccessor3D::Type::Mat4;
    if (matrix && size < 4) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" holds matrices of small integers in accessor {}, which a preparation does not write.", document.file, accessor));
    }

    Data data{.componentType = source.componentType, .type = source.type, .normalized = source.normalized, .count = source.count, .bytes = std::vector<std::uint8_t>(source.count * components * size), .min = source.min, .max = source.max, .use = use};
    std::uint8_t* out = data.bytes.data();
    // clang-format off
    view.forEach([&](std::uint64_t, const std::array<double, gltf::AccessorView3D::kMaxComponents>& values) {
        for (std::size_t component = 0; component < components; ++component) {
            storeComponent(source.componentType, values[component], out);
            out += size;
        }
    });
    // clang-format on
    return data;
}

void GltfRepacker::storeComponent(gltf::GltfAccessor3D::ComponentType componentType, double value, std::uint8_t* out) {
    switch (componentType) {
    case gltf::GltfAccessor3D::ComponentType::Byte:
        storeAs<std::int8_t>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::UnsignedByte:
        storeAs<std::uint8_t>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::Short:
        storeAs<std::int16_t>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::UnsignedShort:
        storeAs<std::uint16_t>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::UnsignedInt:
        storeAs<std::uint32_t>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::Float:
        storeAs<float>(value, out);
        return;
    case gltf::GltfAccessor3D::ComponentType::Double:
        storeAs<double>(value, out);
        return;
    }
}

core::Json GltfRepacker::describe(const Data& data, std::size_t view, std::size_t byteOffset) {
    core::Json described = describe(data);
    described["bufferView"] = view;
    if (byteOffset > 0) {
        described["byteOffset"] = byteOffset;
    }
    return described;
}

core::Json GltfRepacker::describe(const Data& data) {
    core::Json described{{"componentType", gltf::FormatNames3D::getComponentTypeCode(data.componentType)}, {"count", data.count}, {"type", gltf::FormatNames3D::AccessorTypes::name(data.type)}};
    if (data.normalized) {
        described["normalized"] = true;
    }
    if (!data.min.empty()) {
        described["min"] = data.min;
        described["max"] = data.max;
    }
    return described;
}

// The elements of unsigned integers keep their values in a wider component type.
GltfRepacker::Data GltfRepacker::widen(Data data, gltf::GltfAccessor3D::ComponentType componentType) {
    const std::size_t from = gltf::GltfAccessor3D::getComponentSize(data.componentType);
    const std::size_t to = gltf::GltfAccessor3D::getComponentSize(componentType);
    if (from == to) {
        return data;
    }

    std::vector<std::uint8_t> bytes(data.bytes.size() / from * to);
    for (std::size_t element = 0; element < data.bytes.size() / from; ++element) {
        std::uint32_t value = 0;
        for (std::size_t byte = 0; byte < from; ++byte) {
            value |= static_cast<std::uint32_t>(data.bytes[element * from + byte]) << (8U * byte);
        }
        storeComponent(componentType, value, bytes.data() + element * to);
    }

    data.bytes = std::move(bytes);
    data.componentType = componentType;
    return data;
}

// Every element of the attribute of a vertex starts on four bytes, as the format asks of the views of vertices, and the elements of every other accessor lie tightly.
std::uint32_t GltfRepacker::getStride(const Data& data) {
    const auto size = static_cast<std::uint32_t>(gltf::GltfAccessor3D::getComponentSize(data.componentType) * gltf::GltfAccessor3D::getComponentCount(data.type));
    return data.use == Use::Vertices || data.use == Use::Points ? (size + 3U) / 4U * 4U : size;
}

std::vector<std::uint8_t> GltfRepacker::spread(const Data& data, std::uint32_t stride) {
    const std::size_t size = data.count == 0 ? 0 : data.bytes.size() / data.count;
    if (size == stride) {
        return data.bytes;
    }

    std::vector<std::uint8_t> bytes(data.count * stride);
    for (std::uint64_t element = 0; element < data.count; ++element) {
        std::memcpy(bytes.data() + element * stride, data.bytes.data() + element * size, size);
    }
    return bytes;
}

gltf::MeshoptEncoder3D::Mode GltfRepacker::getMode(Use use) noexcept {
    switch (use) {
    case Use::Triangles:
        return gltf::MeshoptEncoder3D::Mode::Triangles;
    case Use::OrderedIndices:
        return gltf::MeshoptEncoder3D::Mode::Indices;
    case Use::Vertices:
    case Use::Points:
    case Use::Other:
        break;
    }

    return gltf::MeshoptEncoder3D::Mode::Attributes;
}

bool GltfRepacker::compresses(const View& view) noexcept {
    return !view.resource && view.use != Use::Points && gltf::MeshoptEncoder3D::accepts(getMode(view.use), view.count, view.stride);
}

// A compressed view keeps its plain bytes at their place in the fallback buffer, which holds none, and its stream in the binary chunk, and every view starts on four bytes.
core::Json GltfRepacker::writeViews(bool compress, std::vector<std::uint8_t>& binary, std::uint64_t& fallback) const {
    core::Json described = core::Json::array();
    for (const View& view : views) {
        core::Json entry{{"buffer", 0}};
        if (compress && compresses(view)) {
            const std::vector<std::uint8_t> encoded = gltf::MeshoptEncoder3D::encode(getMode(view.use), view.bytes, view.stride);
            entry = {{"buffer", 1}, {"byteOffset", fallback}, {"byteLength", view.bytes.size()}};
            entry["extensions"][gltf::MeshoptEncoder3D::kExtension] = {{"buffer", 0}, {"byteOffset", binary.size()}, {"byteLength", encoded.size()}, {"byteStride", view.stride}, {"count", view.count}, {"mode", gltf::FormatNames3D::CompressionModes::name(getMode(view.use))}};
            binary.insert(binary.end(), encoded.begin(), encoded.end());
            fallback += (view.bytes.size() + 3U) / 4U * 4U;
        } else {
            entry["byteOffset"] = binary.size();
            entry["byteLength"] = view.bytes.size();
            binary.insert(binary.end(), view.bytes.begin(), view.bytes.end());
        }

        if (view.use == Use::Vertices || view.use == Use::Points) {
            entry["byteStride"] = view.stride;
        }
        pad(binary, 0);
        described.push_back(std::move(entry));
    }
    return described;
}

void GltfRepacker::markExtension(core::Json& json, std::string_view extension, bool required) {
    for (const char* list : {"extensionsUsed", "extensionsRequired"}) {
        if (std::string_view(list) == "extensionsRequired" && !required) {
            continue;
        }

        const std::string name(extension);
        if (!json.contains(list)) {
            json[list] = core::Json::array();
        }
        if (std::ranges::find(json[list], core::Json(name)) == json[list].end()) {
            json[list].push_back(name);
        }
    }
}

void GltfRepacker::nameScene(core::Json& json, const gltf::GltfDocument3D& document) {
    if (!document.scenes.empty()) {
        return;
    }

    core::Json roots = core::Json::array();
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (!document.nodes[node].parent) {
            roots.push_back(node);
        }
    }

    json["scenes"][0]["nodes"] = std::move(roots);
}

void GltfRepacker::unmarkExtension(core::Json& json, std::string_view extension) {
    for (const char* list : {"extensionsUsed", "extensionsRequired"}) {
        if (!json.contains(list)) {
            continue;
        }

        std::erase(json[list].get_ref<core::Json::array_t&>(), core::Json(extension));
        if (json[list].empty()) {
            json.erase(list);
        }
    }
}

void GltfRepacker::pad(std::vector<std::uint8_t>& bytes, std::uint8_t value) {
    bytes.resize((bytes.size() + 3U) / 4U * 4U, value);
}

// The buffer is whole on the disk before the file that names it.
std::size_t GltfRepacker::save(GltfRepacker::File file, const std::filesystem::path& output) {
    if (io::Path::lowercaseExtension(output.generic_string()) == ".glb") {
        const std::vector<std::uint8_t> bytes = gltf::GltfWriter3D::pack(file.json, file.binary);
        OutputFile::write(output, bytes);
        return bytes.size();
    }

    if (!file.binary.empty()) {
        const std::u8string name = output.filename().u8string() + u8".bin";
        file.json["buffers"][0]["uri"] = toUri(std::string(name.begin(), name.end()));
        OutputFile::write(output.parent_path() / name, file.binary);
    }

    const std::string text = file.json.dump(2) + "\n";
    const std::vector<std::uint8_t> bytes(text.begin(), text.end());
    OutputFile::write(output, bytes);
    return bytes.size() + file.binary.size();
}

std::string GltfRepacker::toUri(std::string_view name) {
    std::string uri;
    for (const char character : name) {
        const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9');
        if (letter || std::string_view("-._~").find(character) != std::string_view::npos) {
            uri += character;
        } else {
            uri += std::format("%{:02X}", static_cast<unsigned char>(character));
        }
    }
    return uri;
}

} // namespace haylen::tools::model
