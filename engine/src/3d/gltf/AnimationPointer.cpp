#include "haylen/3d/gltf/AnimationPointer.hpp"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "3d/gltf/FormatNames.hpp"

namespace haylen::gltf {

std::optional<AnimationPointer> AnimationPointer::parse(std::string_view pointer) {
    constexpr std::string_view kNodes = "/nodes/";
    constexpr std::string_view kMeshes = "/meshes/";
    constexpr std::string_view kCameras = "/cameras/";
    constexpr std::string_view kLights = "/extensions/KHR_lights_punctual/lights/";
    constexpr std::string_view kMaterials = "/materials/";
    std::string_view rest = pointer;
    std::optional<Object> object;
    for (const auto& [prefix, kind] : {std::pair{kNodes, Object::Node}, std::pair{kMeshes, Object::Mesh}, std::pair{kCameras, Object::Camera}, std::pair{kLights, Object::Light}, std::pair{kMaterials, Object::Material}}) {
        if (rest.starts_with(prefix)) {
            rest.remove_prefix(prefix.size());
            object = kind;
            break;
        }
    }

    if (!object) {
        return std::nullopt;
    }

    const std::optional<std::size_t> index = readIndex(rest);
    if (!index) {
        return std::nullopt;
    }

    std::optional<Property> property;
    switch (*object) {
    case Object::Node:
        property = FormatNames::PointerNodePaths::fromName(rest);
        break;
    case Object::Mesh:
        property = FormatNames::PointerMeshPaths::fromName(rest);
        break;
    case Object::Camera:
        property = FormatNames::PointerCameraPaths::fromName(rest);
        break;
    case Object::Light:
        property = FormatNames::PointerLightPaths::fromName(rest);
        break;
    case Object::Material:
        return parseMaterial(*index, rest);
    }

    if (!property) {
        return std::nullopt;
    }

    return AnimationPointer{.object = *object, .index = *index, .property = *property};
}

// A pointer into a texture of a material names a property of its texture transform after the path of the texture.
std::optional<AnimationPointer> AnimationPointer::parseMaterial(std::size_t index, std::string_view path) noexcept {
    if (const std::optional<Property> property = FormatNames::PointerMaterialPaths::fromName(path)) {
        return AnimationPointer{.object = Object::Material, .index = index, .property = *property};
    }

    for (const auto& [texturePath, texture] : FormatNames::PointerTexturePaths::kNames) {
        if (path.size() <= texturePath.size() || !path.starts_with(texturePath) || path[texturePath.size()] != '/') {
            continue;
        }

        const std::optional<Property> property = FormatNames::PointerTransformPaths::fromName(path.substr(texturePath.size() + 1));
        if (!property) {
            return std::nullopt;
        }

        return AnimationPointer{.object = Object::Material, .index = index, .property = *property, .texture = texture};
    }

    return std::nullopt;
}

std::optional<std::size_t> AnimationPointer::readIndex(std::string_view& rest) noexcept {
    const std::size_t slash = rest.find('/');
    if (slash == 0 || slash == std::string_view::npos || (slash > 1 && rest.front() == '0')) {
        return std::nullopt;
    }

    std::size_t index = 0;
    const auto [end, error] = std::from_chars(rest.data(), rest.data() + slash, index);
    if (error != std::errc() || end != rest.data() + slash) {
        return std::nullopt;
    }

    rest.remove_prefix(slash + 1);
    return index;
}

Accessor::Type AnimationPointer::getType() const noexcept {
    switch (property) {
    case Property::Translation:
    case Property::Scale:
    case Property::Color:
    case Property::EmissiveFactor:
    case Property::AttenuationColor:
    case Property::SpecularColorFactor:
    case Property::SheenColorFactor:
    case Property::DiffuseTransmissionColorFactor:
    case Property::MultiscatterColorFactor:
        return Accessor::Type::Vec3;
    case Property::Rotation:
    case Property::BaseColorFactor:
        return Accessor::Type::Vec4;
    case Property::TextureOffset:
    case Property::TextureScale:
        return Accessor::Type::Vec2;
    default:
        return Accessor::Type::Scalar;
    }
}

bool AnimationPointer::isBoolean() const noexcept {
    return property == Property::Visible || property == Property::Selectable || property == Property::Hoverable;
}

} // namespace haylen::gltf
