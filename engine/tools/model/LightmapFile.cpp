#include "model/LightmapFile.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <string>

#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "model/MeshRepacker.hpp"

namespace haylen::tools::model {

LightmapFile::Written LightmapFile::write(const gltf::GltfDocument3D& document, core::Json json, const Content& content) {
    LightmapFile file(document, std::move(json), content);
    file.addPages();
    file.collectOutside();
    file.addMeshes();
    file.addPlaces();
    file.moveLights();
    file.copyAnimations();
    GltfRepacker::nameScene(file.repacker.getJson(), document);
    file.addGrids();
    file.addReflections();
    GltfRepacker::markExtension(file.repacker.getJson(), gltf::FormatNames3D::kLightmap, false);
    return {.file = file.repacker.write(file.written, false), .droppedExtensions = file.repacker.getDroppedExtensions()};
}

LightmapFile::LightmapFile(const gltf::GltfDocument3D& source, core::Json json, const Content& bake) : document(source), content(bake), repacker(source, std::move(json)) {}

void LightmapFile::addPages() {
    core::Json& json = repacker.getJson();
    const std::size_t sampler = json["samplers"].size();
    json["samplers"].push_back({{"magFilter", 9729}, {"minFilter", 9729}, {"wrapS", 33071}, {"wrapT", 33071}});
    for (std::size_t page = 0; page < content.pages.size(); ++page) {
        const Page& images = content.pages[page];
        core::Json layer{{"lightMapTexture", addTexture(std::format("Lightmap {}", page), images.light, sampler)}, {"range", images.range}};
        if (!images.directions.empty()) {
            layer["directionTexture"] = addTexture(std::format("Light directions {}", page), images.directions, sampler);
        }

        if (!images.masks.empty()) {
            layer["shadowMaskTexture"] = addTexture(std::format("Shadow masks {}", page), images.masks, sampler);
        }

        if (content.bicubic) {
            layer["bicubic"] = true;
        }

        layers.push_back(std::move(layer));
    }
}

core::Json LightmapFile::addTexture(const std::string& name, const std::vector<std::uint8_t>& image, std::size_t sampler) {
    core::Json& json = repacker.getJson();
    const std::size_t texture = json["textures"].size();
    json["textures"].push_back({{"source", addImage(name, image)}, {"sampler", sampler}});
    return {{"index", texture}, {"texCoord", 1}};
}

std::size_t LightmapFile::addImage(const std::string& name, const std::vector<std::uint8_t>& image) {
    core::Json& images = repacker.getJson()["images"];
    const std::size_t place = images.size();
    images.push_back({{"name", name}});
    repacker.replaceImage(place, image, "image/png");
    return place;
}

// A mesh that no node draws may show once an app names it, so it keeps its materials too.
void LightmapFile::collectOutside() {
    std::vector<std::size_t> placed(document.meshes.size());
    for (const LightmapCopies::Node& node : content.nodes) {
        ++placed[content.meshes[node.mesh].source];
    }

    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        const auto users = static_cast<std::size_t>(std::ranges::count(document.nodes, std::optional(mesh), &gltf::GltfNode3D::mesh));
        if (placed[mesh] > 0 && placed[mesh] == users) {
            continue;
        }

        outsideMeshes.insert(mesh);
        for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[mesh].primitives) {
            if (primitive.material) {
                outsideMaterials.insert(*primitive.material);
            }

            for (const gltf::GltfMesh3D::Primitive::VariantMaterial& variant : primitive.variantMaterials) {
                outsideMaterials.insert(variant.material);
            }
        }
    }
}

// The meshes of several pages share the data of their vertices and triangles, so each page adds only the names of its materials.
void LightmapFile::addMeshes() {
    core::Json& json = repacker.getJson();
    for (std::size_t place = 0; place < content.meshes.size(); ++place) {
        const LightmapCopies::Mesh& mesh = content.meshes[place];
        core::Json shared = json["meshes"][mesh.source];
        const core::Json attributes = MeshRepacker::writeAttributes(repacker, mesh.data, false);
        const bool manifold = document.meshes[mesh.source].manifold.has_value();
        shared["primitives"] = MeshRepacker::writePrimitives(repacker, shared, mesh.data, mesh.data.getSubmeshes(), attributes, core::Json::array(), manifold ? GltfRepacker::Use::OrderedIndices : GltfRepacker::Use::Triangles);
        if (manifold) {
            MeshRepacker::writeManifold(repacker, shared, mesh.data, attributes["POSITION"].get<std::size_t>());
        }

        bool taken = outsideMeshes.contains(mesh.source);
        for (std::size_t node = 0; node < content.nodes.size(); ++node) {
            const std::pair key{place, content.layout.groupPages[node]};
            if (content.nodes[node].mesh != place || meshes.contains(key)) {
                continue;
            }

            const std::size_t index = taken ? json["meshes"].size() : mesh.source;
            taken = true;
            json["meshes"][index] = shared;
            setMaterials(json["meshes"][index], key.second);
            written.insert(index);
            meshes.emplace(key, index);
        }
    }
}

void LightmapFile::setMaterials(core::Json& mesh, std::size_t page) {
    for (core::Json& primitive : mesh["primitives"]) {
        setMaterial(primitive, page);
        if (!primitive.contains("extensions") || !primitive["extensions"].contains("KHR_materials_variants")) {
            continue;
        }

        for (core::Json& mapping : primitive["extensions"]["KHR_materials_variants"]["mappings"]) {
            setMaterial(mapping, page);
        }
    }
}

// A material that takes no light shows no lightmap either.
void LightmapFile::setMaterial(core::Json& owner, std::size_t page) {
    const std::optional<std::size_t> material = owner.contains("material") ? std::optional(owner["material"].get<std::size_t>()) : std::nullopt;
    if (!material || !document.materials[*material].unlit) {
        owner["material"] = getMaterial(material, page);
    }
}

std::size_t LightmapFile::getMaterial(std::optional<std::size_t> material, std::size_t page) {
    const auto found = materials.find({material, page});
    if (found != materials.end()) {
        return found->second;
    }

    core::Json& list = repacker.getJson()["materials"];
    const bool keeps = material && !outsideMaterials.contains(*material) && takenMaterials.insert(*material).second;
    const std::size_t index = keeps ? *material : list.size();
    if (!keeps) {
        list.push_back(material ? core::Json(list[*material]) : core::Json::object());
    }

    list[index]["extensions"][gltf::FormatNames3D::kLightmap] = layers[page];
    materials.emplace(Owner{material, page}, index);
    return index;
}

math::Vec4 LightmapFile::getPlace(std::size_t node, std::size_t copy) const {
    const LightmapPages::Size region = content.nodes[node].copies[copy].size;
    if (region.width == 0) {
        return {};
    }

    const LightmapPages::Place place = content.layout.places[node][copy];
    const LightmapPages::Size page = content.layout.pages[content.layout.groupPages[node]];
    const auto width = static_cast<float>(page.width);
    const auto height = static_cast<float>(page.height);
    return {static_cast<float>(place.x) / width, static_cast<float>(place.y) / height, static_cast<float>(region.width) / width, static_cast<float>(region.height) / height};
}

void LightmapFile::addPlaces() {
    core::Json& json = repacker.getJson();
    for (std::size_t node = 0; node < content.nodes.size(); ++node) {
        const std::size_t source = content.nodes[node].source;
        json["nodes"][source]["mesh"] = meshes.at({content.nodes[node].mesh, content.layout.groupPages[node]});
        if (document.nodes[source].instanceAttributes.empty()) {
            const math::Vec4 place = getPlace(node, 0);
            json["nodes"][source]["extensions"][gltf::FormatNames3D::kLightmap] = {{"place", {place.x, place.y, place.z, place.w}}};
            continue;
        }

        std::vector<math::Vec4> places;
        for (std::size_t copy = 0; copy < content.nodes[node].copies.size(); ++copy) {
            places.push_back(getPlace(node, copy));
        }

        GltfRepacker::Data data{.type = gltf::GltfAccessor3D::Type::Vec4, .count = places.size(), .bytes = std::vector<std::uint8_t>(places.size() * sizeof(math::Vec4))};
        std::memcpy(data.bytes.data(), places.data(), data.bytes.size());
        repacker.addCopyAttribute(source, gltf::GltfNode3D::kLightMapPlaces, std::move(data));
    }
}

// The lights stay among those of the file, where a program finds what the pages hold. A mixed light also stays on its node, which names the channel of its shadows.
void LightmapFile::moveLights() {
    core::Json& json = repacker.getJson();
    core::Json baked = core::Json::array();
    for (const std::size_t node : content.lights) {
        core::Json light{{"node", node}, {"mode", "baked"}};
        core::Json& extensions = json["nodes"][node]["extensions"];
        for (const char* extension : {"KHR_lights_punctual", "EXT_lights_ies"}) {
            if (extensions.contains(extension)) {
                light["extensions"][extension] = extensions[extension];
                extensions.erase(extension);
            }
        }

        if (extensions.empty()) {
            json["nodes"][node].erase("extensions");
        }

        baked.push_back(std::move(light));
    }

    for (const ShadowChannels::Light& light : content.mixed) {
        json["nodes"][light.node]["extensions"][gltf::FormatNames3D::kLightmap]["shadowMask"] = light.channel;
        baked.push_back({{"node", light.node}, {"mode", "mixed"}});
    }

    json["extensions"][gltf::FormatNames3D::kLightmap] = {{"lights", std::move(baked)}};
}

void LightmapFile::copyAnimations() {
    core::Json& json = repacker.getJson();
    if (!json.contains("animations")) {
        return;
    }

    for (core::Json& animation : json["animations"]) {
        core::Json added = core::Json::array();
        for (const core::Json& channel : animation["channels"]) {
            const core::Json& target = channel["target"];
            if (!target.contains("extensions") || !target["extensions"].contains("KHR_animation_pointer")) {
                continue;
            }

            const std::string pointer = target["extensions"]["KHR_animation_pointer"]["pointer"].get<std::string>();
            for (const auto& [owner, copy] : materials) {
                const std::string prefix = owner.first ? std::format("/materials/{}/", *owner.first) : std::string();
                if (prefix.empty() || copy == *owner.first || !pointer.starts_with(prefix)) {
                    continue;
                }

                core::Json moved = channel;
                moved["target"]["extensions"]["KHR_animation_pointer"]["pointer"] = std::format("/materials/{}/{}", copy, pointer.substr(prefix.size()));
                added.push_back(std::move(moved));
            }
        }

        for (core::Json& channel : added) {
            animation["channels"].push_back(std::move(channel));
        }
    }
}

void LightmapFile::addGrids() {
    for (const ProbeBaker::Grid& grid : content.grids) {
        constexpr std::size_t kFloats = lighting3d::LightHarmonics3D::kCount * 3;
        std::vector<float> values;
        values.reserve(grid.harmonics.size() * kFloats);
        for (const lighting3d::LightHarmonics3D& probe : grid.harmonics) {
            for (const math::Vec3& color : probe.colors) {
                values.insert(values.end(), {color.x, color.y, color.z});
            }
        }

        core::Json value{{"size", toJson(grid.room.size)}, {"counts", grid.counts}, {"harmonics", addFloats(gltf::GltfAccessor3D::Type::Vec3, values.size() / 3, values)}};
        if (!grid.weights.empty()) {
            value["weights"] = addFloats(gltf::GltfAccessor3D::Type::Scalar, grid.weights.size(), grid.weights);
        }

        addRoom("Light probes", grid.room, gltf::FormatNames3D::kLightProbes, std::move(value));
    }
}

std::size_t LightmapFile::addFloats(gltf::GltfAccessor3D::Type type, std::size_t count, const std::vector<float>& values) {
    GltfRepacker::Data data{.type = type, .count = count, .bytes = std::vector<std::uint8_t>(values.size() * sizeof(float))};
    std::memcpy(data.bytes.data(), values.data(), data.bytes.size());
    return repacker.add(std::move(data));
}

void LightmapFile::addReflections() {
    for (const ProbeBaker::Reflection& reflection : content.reflections) {
        std::array<std::size_t, 6> faces{};
        for (std::size_t face = 0; face < faces.size(); ++face) {
            faces[face] = addImage(std::format("Reflection {} of {}", face, reflection.room.name.empty() ? std::string_view("the scene") : std::string_view(reflection.room.name)), reflection.faces[face]);
        }

        core::Json value{{"size", toJson(reflection.room.size)}, {"captureOffset", toJson(reflection.room.eye)}, {"resolution", reflection.resolution}, {"faces", faces}, {"intensity", reflection.intensity}};
        addRoom("Reflection probe", reflection.room, gltf::FormatNames3D::kReflectionProbe, std::move(value));
    }
}

void LightmapFile::addRoom(std::string_view kind, const ProbeRooms::Room& room, std::string_view extension, core::Json value) {
    core::Json& json = repacker.getJson();
    if (room.blendDistance) {
        value["blendDistance"] = *room.blendDistance;
    }

    core::Json node{{"name", room.name.empty() ? std::string(kind) : std::format("{} of {}", kind, room.name)}, {"translation", toJson(room.center)}, {"rotation", {room.rotation.x, room.rotation.y, room.rotation.z, room.rotation.w}}};
    node["extensions"][extension] = std::move(value);
    json["scenes"][document.scene.value_or(0)]["nodes"].push_back(json["nodes"].size());
    json["nodes"].push_back(std::move(node));
    GltfRepacker::markExtension(json, extension, false);
}

core::Json LightmapFile::toJson(math::Vec3 value) {
    return {value.x, value.y, value.z};
}

} // namespace haylen::tools::model
