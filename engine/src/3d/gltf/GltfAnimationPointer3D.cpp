#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"

namespace haylen::gltf {

std::optional<GltfAnimationPointer3D> GltfAnimationPointer3D::parse(std::string_view pointer) {
    constexpr std::string_view kNodes = "/nodes/";
    constexpr std::string_view kMeshes = "/meshes/";
    constexpr std::string_view kCameras = "/cameras/";
    constexpr std::string_view kLights = "/extensions/KHR_lights_punctual/lights/";
    constexpr std::string_view kMaterials = "/materials/";
    constexpr std::string_view kTextures = "/textures/";
    constexpr std::string_view kAudioGraphs = "/extensions/KHR_audio_graph/graphs/";
    constexpr std::string_view kAudioNodes = "nodes/";
    constexpr std::string_view kAudioSources = "/extensions/KHR_audio_emitter/sources/";
    std::string_view rest = pointer;
    std::optional<Object> object;
    for (const auto& [prefix, kind] : {std::pair{kNodes, Object::Node}, std::pair{kMeshes, Object::Mesh}, std::pair{kCameras, Object::Camera}, std::pair{kLights, Object::Light}, std::pair{kMaterials, Object::Material}, std::pair{kTextures, Object::Texture}, std::pair{kAudioGraphs, Object::AudioNode}, std::pair{kAudioSources, Object::AudioSource}}) {
        if (rest.starts_with(prefix)) {
            rest.remove_prefix(prefix.size());
            object = kind;
            break;
        }
    }

    if (!object) {
        return std::nullopt;
    }

    std::size_t graph = 0;
    std::optional<std::size_t> index = readIndex(rest);
    if (index && *object == Object::AudioNode) {
        graph = *index;
        index.reset();
        if (rest.starts_with(kAudioNodes)) {
            rest.remove_prefix(kAudioNodes.size());
            index = readIndex(rest);
        }
    }

    if (!index) {
        return std::nullopt;
    }

    std::optional<Property> property;
    switch (*object) {
    case Object::Node:
        property = FormatNames3D::PointerNodePaths::fromName(rest);
        break;
    case Object::Mesh:
        property = FormatNames3D::PointerMeshPaths::fromName(rest);
        break;
    case Object::Camera:
        property = FormatNames3D::PointerCameraPaths::fromName(rest);
        break;
    case Object::Light:
        property = FormatNames3D::PointerLightPaths::fromName(rest);
        break;
    case Object::Texture:
        property = FormatNames3D::PointerVideoPaths::fromName(rest);
        break;
    case Object::AudioNode:
        property = FormatNames3D::PointerAudioNodePaths::fromName(rest);
        break;
    case Object::AudioSource:
        property = FormatNames3D::PointerAudioSourcePaths::fromName(rest);
        break;
    case Object::Material:
        return parseMaterial(*index, rest);
    }

    if (!property) {
        return std::nullopt;
    }

    return GltfAnimationPointer3D{.object = *object, .index = *index, .property = *property, .graph = graph};
}

// A pointer into a texture of a material names a property of its texture transform after the path of the texture.
std::optional<GltfAnimationPointer3D> GltfAnimationPointer3D::parseMaterial(std::size_t index, std::string_view path) noexcept {
    if (const std::optional<Property> property = FormatNames3D::PointerMaterialPaths::fromName(path)) {
        return GltfAnimationPointer3D{.object = Object::Material, .index = index, .property = *property};
    }

    for (const auto& [texturePath, texture] : FormatNames3D::PointerTexturePaths::kNames) {
        if (path.size() <= texturePath.size() || !path.starts_with(texturePath) || path[texturePath.size()] != '/') {
            continue;
        }

        const std::optional<Property> property = FormatNames3D::PointerTransformPaths::fromName(path.substr(texturePath.size() + 1));
        if (!property) {
            return std::nullopt;
        }

        return GltfAnimationPointer3D{.object = Object::Material, .index = index, .property = *property, .texture = texture};
    }

    return std::nullopt;
}

std::optional<std::size_t> GltfAnimationPointer3D::readIndex(std::string_view& rest) noexcept {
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

GltfAccessor3D::Type GltfAnimationPointer3D::getType() const noexcept {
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
        return GltfAccessor3D::Type::Vec3;
    case Property::Rotation:
    case Property::BaseColorFactor:
        return GltfAccessor3D::Type::Vec4;
    case Property::TextureOffset:
    case Property::TextureScale:
        return GltfAccessor3D::Type::Vec2;
    default:
        return GltfAccessor3D::Type::Scalar;
    }
}

bool GltfAnimationPointer3D::isBoolean() const noexcept {
    return property == Property::Visible || property == Property::Selectable || property == Property::Hoverable || property == Property::VideoLoop || property == Property::AudioBypass;
}

template <typename Held> auto GltfAnimationPointer3D::findTexture(Held& material, Texture slot) noexcept -> decltype(&material.baseColorTexture) {
    switch (slot) {
    case Texture::BaseColor:
        return &material.baseColorTexture;
    case Texture::MetallicRoughness:
        return &material.metallicRoughnessTexture;
    case Texture::Normal:
        return &material.normalTexture;
    case Texture::Occlusion:
        return &material.occlusionTexture;
    case Texture::Emissive:
        return &material.emissiveTexture;
    case Texture::Clearcoat:
        return material.clearcoat ? &material.clearcoat->texture : nullptr;
    case Texture::ClearcoatRoughness:
        return material.clearcoat ? &material.clearcoat->roughnessTexture : nullptr;
    case Texture::ClearcoatNormal:
        return material.clearcoat ? &material.clearcoat->normalTexture : nullptr;
    case Texture::Specular:
        return material.specular ? &material.specular->texture : nullptr;
    case Texture::SpecularColor:
        return material.specular ? &material.specular->colorTexture : nullptr;
    case Texture::SheenColor:
        return material.sheen ? &material.sheen->colorTexture : nullptr;
    case Texture::SheenRoughness:
        return material.sheen ? &material.sheen->roughnessTexture : nullptr;
    case Texture::Iridescence:
        return material.iridescence ? &material.iridescence->texture : nullptr;
    case Texture::IridescenceThickness:
        return material.iridescence ? &material.iridescence->thicknessTexture : nullptr;
    case Texture::Anisotropy:
        return material.anisotropy ? &material.anisotropy->texture : nullptr;
    case Texture::DiffuseTransmission:
        return material.diffuseTransmission ? &material.diffuseTransmission->texture : nullptr;
    case Texture::DiffuseTransmissionColor:
        return material.diffuseTransmission ? &material.diffuseTransmission->colorTexture : nullptr;
    case Texture::ScatterStrength:
        return material.scatter ? &material.scatter->strengthTexture : nullptr;
    case Texture::MultiscatterColor:
        return material.scatter ? &material.scatter->multiscatterColorTexture : nullptr;
    case Texture::Transmission:
        return material.transmission ? &material.transmission->texture : nullptr;
    case Texture::Thickness:
        return material.volume ? &material.volume->thicknessTexture : nullptr;
    case Texture::Retroreflection:
        return material.retroreflection ? &material.retroreflection->texture : nullptr;
    case Texture::None:
        break;
    }

    return nullptr;
}

const GltfMaterial3D::TextureInfo* GltfAnimationPointer3D::getTexture(const GltfMaterial3D& material, Texture slot) noexcept {
    const std::optional<GltfMaterial3D::TextureInfo>* info = findTexture(material, slot);
    return info != nullptr && info->has_value() ? &**info : nullptr;
}

// A property of a layer of a material exists once the material has the extension of the layer, and a texture transform once the texture has one.
bool GltfAnimationPointer3D::isHeldBy(const GltfMaterial3D& material) const noexcept {
    if (texture != Texture::None) {
        const GltfMaterial3D::TextureInfo* info = getTexture(material, texture);
        return info != nullptr && info->transform.has_value();
    }

    switch (property) {
    case Property::NormalScale:
        return material.normalTexture.has_value();
    case Property::OcclusionStrength:
        return material.occlusionTexture.has_value();
    case Property::EmissiveStrength:
        return material.emissiveStrength.has_value();
    case Property::Ior:
        return material.ior.has_value();
    case Property::Dispersion:
        return material.dispersion.has_value();
    case Property::TransmissionFactor:
        return material.transmission.has_value();
    case Property::ThicknessFactor:
    case Property::AttenuationDistance:
    case Property::AttenuationColor:
        return material.volume.has_value();
    case Property::ClearcoatFactor:
    case Property::ClearcoatRoughnessFactor:
        return material.clearcoat.has_value();
    case Property::ClearcoatNormalScale:
        return material.clearcoat.has_value() && material.clearcoat->normalTexture.has_value();
    case Property::SpecularFactor:
    case Property::SpecularColorFactor:
        return material.specular.has_value();
    case Property::SheenColorFactor:
    case Property::SheenRoughnessFactor:
        return material.sheen.has_value();
    case Property::IridescenceFactor:
    case Property::IridescenceIor:
    case Property::IridescenceThicknessMinimum:
    case Property::IridescenceThicknessMaximum:
        return material.iridescence.has_value();
    case Property::AnisotropyStrength:
    case Property::AnisotropyRotation:
        return material.anisotropy.has_value();
    case Property::DiffuseTransmissionFactor:
    case Property::DiffuseTransmissionColorFactor:
        return material.diffuseTransmission.has_value();
    case Property::ScatterStrengthFactor:
    case Property::MultiscatterColorFactor:
    case Property::ScatterAnisotropy:
        return material.scatter.has_value();
    case Property::RetroreflectionFactor:
        return material.retroreflection.has_value();
    default:
        return true;
    }
}

void GltfAnimationPointer3D::hold(GltfMaterial3D& material) const {
    if (isHeldBy(material)) {
        return;
    }

    if (texture != Texture::None) {
        std::optional<GltfMaterial3D::TextureInfo>* info = findTexture(material, texture);
        if (info != nullptr && info->has_value()) {
            (*info)->transform = GltfMaterial3D::TextureTransform{};
        }

        return;
    }

    switch (property) {
    case Property::EmissiveStrength:
        material.emissiveStrength = 1.0F;
        break;
    case Property::Ior:
        material.ior = 1.5F;
        break;
    case Property::Dispersion:
        material.dispersion = 0.0F;
        break;
    case Property::TransmissionFactor:
        material.transmission = GltfMaterial3D::Transmission{};
        break;
    case Property::ThicknessFactor:
    case Property::AttenuationDistance:
    case Property::AttenuationColor:
        material.volume = GltfMaterial3D::Volume{};
        break;
    case Property::ClearcoatFactor:
    case Property::ClearcoatRoughnessFactor:
        material.clearcoat = GltfMaterial3D::Clearcoat{};
        break;
    case Property::SpecularFactor:
    case Property::SpecularColorFactor:
        material.specular = GltfMaterial3D::Specular{};
        break;
    case Property::SheenColorFactor:
    case Property::SheenRoughnessFactor:
        material.sheen = GltfMaterial3D::Sheen{};
        break;
    case Property::IridescenceFactor:
    case Property::IridescenceIor:
    case Property::IridescenceThicknessMinimum:
    case Property::IridescenceThicknessMaximum:
        material.iridescence = GltfMaterial3D::Iridescence{};
        break;
    case Property::AnisotropyStrength:
    case Property::AnisotropyRotation:
        material.anisotropy = GltfMaterial3D::Anisotropy{};
        break;
    case Property::DiffuseTransmissionFactor:
    case Property::DiffuseTransmissionColorFactor:
        material.diffuseTransmission = GltfMaterial3D::DiffuseTransmission{};
        break;
    case Property::ScatterStrengthFactor:
    case Property::MultiscatterColorFactor:
    case Property::ScatterAnisotropy:
        material.scatter = GltfMaterial3D::Scatter{};
        break;
    case Property::RetroreflectionFactor:
        material.retroreflection = GltfMaterial3D::Retroreflection{};
        break;
    default:
        break;
    }
}

} // namespace haylen::gltf
