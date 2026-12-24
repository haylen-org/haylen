#include "3d/graphics/ModelObjects3D.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"

namespace haylen::graphics3d {

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::find(const gltf::GltfDocument3D& document, std::string_view pointer) {
    for (const auto part : {&findInLists, &findInNode, &findInMesh, &findInScene, &findInSkin, &findInAsset}) {
        if (const std::optional<Value> value = part(document, pointer)) {
            return value;
        }
    }

    Indices at{};
    const bool doubleSided = matches(pointer, "/materials/#/doubleSided", at) && at[0] < document.materials.size();
    return doubleSided ? std::optional(Value::fromBool(document.materials[at[0]].doubleSided)) : std::nullopt;
}

bool ModelObjects3D::matches(std::string_view pointer, std::string_view pattern, Indices& indices) noexcept {
    std::size_t found = 0;
    for (const char letter : pattern) {
        if (letter != '#') {
            if (pointer.empty() || pointer.front() != letter) {
                return false;
            }

            pointer.remove_prefix(1);
            continue;
        }

        std::size_t index = 0;
        const auto [end, error] = std::from_chars(pointer.data(), pointer.data() + pointer.size(), index);
        const auto length = static_cast<std::size_t>(end - pointer.data());
        if (error != std::errc() || (pointer.front() == '0' && length > 1) || found == indices.size()) {
            return false;
        }

        indices[found++] = index;
        pointer.remove_prefix(length);
    }

    return pointer.empty();
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInLists(const gltf::GltfDocument3D& document, std::string_view pointer) {
    const std::array<List, 10> lists{{
        {"/animations", Kind::Animation, document.animations.size()},
        {"/cameras", Kind::Camera, document.cameras.size()},
        {"/materials", Kind::Material, document.materials.size()},
        {"/meshes", Kind::Mesh, document.meshes.size()},
        {"/nodes", Kind::Node, document.nodes.size()},
        {"/scenes", Kind::Scene, document.scenes.size()},
        {"/skins", Kind::Skin, document.skins.size()},
        {"/extensions/KHR_lights_punctual/lights", Kind::Light, document.lights.size()},
        {"/extensions/EXT_lights_ies/lights", Kind::LightProfile, document.lightProfiles.size()},
        {"/extensions/EXT_lights_image_based/lights", Kind::Environment, document.imageLights.size()},
    }};
    for (const List& list : lists) {
        if (!pointer.starts_with(list.pointer)) {
            continue;
        }

        const std::string_view rest = pointer.substr(list.pointer.size());
        if (rest == ".length") {
            return count(list.length);
        }

        Indices at{};
        if (matches(rest, "/#", at) && at[0] < list.length) {
            return refer(list.kind, at[0]);
        }
    }

    return std::nullopt;
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInNode(const gltf::GltfDocument3D& document, std::string_view pointer) {
    constexpr std::string_view kNodes = "/nodes/";
    const std::size_t end = pointer.find('/', kNodes.size());
    Indices at{};
    if (end == std::string_view::npos || !matches(pointer.substr(0, end), "/nodes/#", at) || at[0] >= document.nodes.size()) {
        return std::nullopt;
    }

    const gltf::GltfNode3D& node = document.nodes[at[0]];
    const std::string_view name = pointer.substr(end + 1);
    constexpr std::string_view kChildren = "children";
    if (name.starts_with(kChildren)) {
        return findNode(node.children, name.substr(kChildren.size()));
    }

    if (name == "weights.length") {
        return count(node.mesh ? document.meshes[*node.mesh].getTargetCount() : 0);
    }

    if (name == "camera") {
        return refer(Kind::Camera, node.camera);
    }

    if (name == "mesh") {
        return refer(Kind::Mesh, node.mesh);
    }

    if (name == "parent") {
        return refer(Kind::Node, node.parent);
    }

    if (name == "skin") {
        return refer(Kind::Skin, node.skin);
    }

    if (name == "extensions/KHR_lights_punctual/light") {
        return refer(Kind::Light, node.light);
    }

    const bool profile = name == "extensions/EXT_lights_ies/light" && node.profileLight;
    return profile ? refer(Kind::LightProfile, node.profileLight->profile) : std::nullopt;
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInMesh(const gltf::GltfDocument3D& document, std::string_view pointer) {
    Indices at{};
    if (matches(pointer, "/meshes/#/primitives.length", at) && at[0] < document.meshes.size()) {
        return count(document.meshes[at[0]].primitives.size());
    }

    const bool ofPrimitive = matches(pointer, "/meshes/#/primitives/#", at);
    const bool ofMaterial = !ofPrimitive && matches(pointer, "/meshes/#/primitives/#/material", at);
    if ((!ofPrimitive && !ofMaterial) || at[0] >= document.meshes.size() || at[1] >= document.meshes[at[0]].primitives.size()) {
        return std::nullopt;
    }

    if (ofMaterial) {
        return refer(Kind::Material, document.meshes[at[0]].primitives[at[1]].material);
    }

    return Value::fromReference(nodes3d::BehaviorReference3D::fromPrimitive(static_cast<std::uint32_t>(at[0]), static_cast<std::uint32_t>(at[1])));
}

// A file that names no scene to show leaves the reference to it out.
std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInScene(const gltf::GltfDocument3D& document, std::string_view pointer) {
    if (pointer == "/scene") {
        return refer(Kind::Scene, document.scene);
    }

    Indices at{};
    if (matches(pointer, "/scenes/#/extensions/EXT_lights_image_based/light", at) && at[0] < document.scenes.size()) {
        return refer(Kind::Environment, document.scenes[at[0]].imageLight);
    }

    if (matches(pointer, "/scenes/#/nodes.length", at) && at[0] < document.scenes.size()) {
        return count(document.scenes[at[0]].nodes.size());
    }

    const bool holds = matches(pointer, "/scenes/#/nodes/#", at) && at[0] < document.scenes.size() && at[1] < document.scenes[at[0]].nodes.size();
    return holds ? refer(Kind::Node, document.scenes[at[0]].nodes[at[1]]) : std::nullopt;
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInSkin(const gltf::GltfDocument3D& document, std::string_view pointer) {
    Indices at{};
    if (matches(pointer, "/skins/#/skeleton", at) && at[0] < document.skins.size()) {
        return refer(Kind::Node, document.skins[at[0]].skeleton);
    }

    if (matches(pointer, "/skins/#/joints.length", at) && at[0] < document.skins.size()) {
        return count(document.skins[at[0]].joints.size());
    }

    const bool holds = matches(pointer, "/skins/#/joints/#", at) && at[0] < document.skins.size() && at[1] < document.skins[at[0]].joints.size();
    return holds ? refer(Kind::Node, document.skins[at[0]].joints[at[1]]) : std::nullopt;
}

// The reader reads every file of glTF 2 as glTF 2.0, the newest version there is.
std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findInAsset(const gltf::GltfDocument3D& document, std::string_view pointer) {
    constexpr std::string_view kAsset = "/extensions/KHR_interactivity/asset/";
    if (!pointer.starts_with(kAsset)) {
        return std::nullopt;
    }

    const std::string_view name = pointer.substr(kAsset.size());
    if (name == "majorVersion" || name == "minorVersion") {
        return Value::fromInt(name == "majorVersion" ? 2 : 0);
    }

    constexpr std::string_view kExtensions = "extensions/";
    constexpr std::string_view kEnabled = "/enabled";
    if (name.size() <= kExtensions.size() + kEnabled.size() || !name.starts_with(kExtensions) || !name.ends_with(kEnabled)) {
        return std::nullopt;
    }

    const std::string_view extension = name.substr(kExtensions.size(), name.size() - kExtensions.size() - kEnabled.size());
    const bool used = std::ranges::find(document.extensionsUsed, extension) != document.extensionsUsed.end();
    const bool read = std::ranges::find(gltf::GltfReader3D::kSupportedExtensions, extension) != gltf::GltfReader3D::kSupportedExtensions.end();
    return used && read ? std::optional(Value::fromBool(true)) : std::nullopt;
}

nodes3d::BehaviorValue3D ModelObjects3D::count(std::size_t length) noexcept {
    return Value::fromInt(static_cast<std::int32_t>(std::min<std::size_t>(length, std::numeric_limits<std::int32_t>::max())));
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::refer(Kind kind, std::optional<std::size_t> index) noexcept {
    return index ? std::optional(Value::fromReference({.kind = kind, .id = *index})) : std::nullopt;
}

std::optional<nodes3d::BehaviorValue3D> ModelObjects3D::findNode(std::span<const std::size_t> nodes, std::string_view rest) {
    if (rest == ".length") {
        return count(nodes.size());
    }

    Indices at{};
    return matches(rest, "/#", at) && at[0] < nodes.size() ? refer(Kind::Node, nodes[at[0]]) : std::nullopt;
}

} // namespace haylen::graphics3d
