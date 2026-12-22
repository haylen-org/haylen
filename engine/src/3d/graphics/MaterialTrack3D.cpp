#include "3d/graphics/MaterialTrack3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// A value that changes nothing leaves the material as it is, so a clip that holds a property still makes no new version of the material.
void MaterialTrack3D::apply(const animation::TrackClient::Sample& sample) {
    const std::optional<gltf::AnimationPointer> pointer = gltf::AnimationPointer::parse(sample.target);
    if (!pointer || pointer->object != gltf::AnimationPointer::Object::Material) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of a property of a material of a glTF file, such as \"/materials/0/pbrMetallicRoughness/baseColorFactor\".", sample.target, animation3d::Clip3D::kMaterialTrack));
    }

    Material3D material = copies.getAnimatedMaterial(sample.node, pointer->index);
    Material3D::Options options = material.getOptions();
    write(options, *pointer, sample.value);
    if (options != material.getOptions()) {
        material.setOptions(options);
    }
}

void MaterialTrack3D::write(Material3D::Options& options, const gltf::AnimationPointer& pointer, math::Vec4 value) {
    using Property = gltf::AnimationPointer::Property;
    const math::Color color = math::Color::fromLinear({.r = value.x, .g = value.y, .b = value.z, .a = 1.0F});
    switch (pointer.property) {
    case Property::BaseColorFactor:
        options.baseColor = math::Color::fromLinear({.r = value.x, .g = value.y, .b = value.z, .a = value.w});
        return;
    case Property::MetallicFactor:
        options.metallic = value.x;
        return;
    case Property::RoughnessFactor:
        options.roughness = value.x;
        return;
    case Property::AlphaCutoff:
        options.alphaCutoff = value.x;
        return;
    case Property::EmissiveFactor:
        options.emissiveColor = color;
        return;
    case Property::NormalScale:
        options.normalScale = value.x;
        return;
    case Property::OcclusionStrength:
        options.occlusionStrength = value.x;
        return;
    case Property::EmissiveStrength:
        options.emissiveStrength = value.x;
        return;
    case Property::Ior:
        options.ior = value.x;
        return;
    case Property::Dispersion:
        options.dispersion = value.x;
        return;
    case Property::TransmissionFactor:
        options.transmission = value.x;
        return;
    case Property::ThicknessFactor:
        options.thickness = value.x;
        return;
    case Property::AttenuationDistance:
        options.attenuationDistance = value.x;
        return;
    case Property::AttenuationColor:
        options.attenuationColor = color;
        return;
    case Property::ClearcoatFactor:
        options.clearcoat = value.x;
        return;
    case Property::ClearcoatRoughnessFactor:
        options.clearcoatRoughness = value.x;
        return;
    case Property::ClearcoatNormalScale:
        options.clearcoatNormalScale = value.x;
        return;
    case Property::SpecularFactor:
        options.specular = value.x;
        return;
    case Property::SpecularColorFactor:
        options.specularColor = color;
        return;
    case Property::SheenColorFactor:
        options.sheenColor = color;
        return;
    case Property::SheenRoughnessFactor:
        options.sheenRoughness = value.x;
        return;
    case Property::IridescenceFactor:
        options.iridescence = value.x;
        return;
    case Property::IridescenceIor:
        options.iridescenceIor = value.x;
        return;
    case Property::IridescenceThicknessMinimum:
        options.iridescenceThicknessMinimum = value.x;
        return;
    case Property::IridescenceThicknessMaximum:
        options.iridescenceThicknessMaximum = value.x;
        return;
    case Property::AnisotropyStrength:
        options.anisotropy = value.x;
        return;
    case Property::AnisotropyRotation:
        options.anisotropyRotation = value.x;
        return;
    case Property::DiffuseTransmissionFactor:
        options.diffuseTransmission = value.x;
        return;
    case Property::DiffuseTransmissionColorFactor:
        options.diffuseTransmissionColor = color;
        return;
    case Property::RetroreflectionFactor:
        options.retroreflection = value.x;
        return;
    case Property::TextureOffset:
        findTransform(options, pointer.texture).offset = {value.x, value.y};
        return;
    case Property::TextureRotation:
        findTransform(options, pointer.texture).rotation = value.x;
        return;
    case Property::TextureScale:
        findTransform(options, pointer.texture).scale = {value.x, value.y};
        return;
    default:
        return;
    }
}

Material3D::TextureTransform& MaterialTrack3D::findTransform(Material3D::Options& options, gltf::AnimationPointer::Texture texture) {
    using Texture = gltf::AnimationPointer::Texture;
    switch (texture) {
    case Texture::BaseColor:
        return options.baseColorTransform;
    case Texture::MetallicRoughness:
        return options.metallicRoughnessTransform;
    case Texture::Normal:
        return options.normalTransform;
    case Texture::Occlusion:
        return options.occlusionTransform;
    case Texture::Emissive:
        return options.emissiveTransform;
    case Texture::Clearcoat:
        return options.clearcoatMap.transform;
    case Texture::ClearcoatRoughness:
        return options.clearcoatRoughnessMap.transform;
    case Texture::ClearcoatNormal:
        return options.clearcoatNormalMap.transform;
    case Texture::Specular:
        return options.specularMap.transform;
    case Texture::SpecularColor:
        return options.specularColorMap.transform;
    case Texture::SheenColor:
        return options.sheenColorMap.transform;
    case Texture::SheenRoughness:
        return options.sheenRoughnessMap.transform;
    case Texture::Iridescence:
        return options.iridescenceMap.transform;
    case Texture::IridescenceThickness:
        return options.iridescenceThicknessMap.transform;
    case Texture::Anisotropy:
        return options.anisotropyMap.transform;
    case Texture::DiffuseTransmission:
        return options.diffuseTransmissionMap.transform;
    case Texture::DiffuseTransmissionColor:
        return options.diffuseTransmissionColorMap.transform;
    case Texture::Transmission:
        return options.transmissionMap.transform;
    case Texture::Thickness:
        return options.thicknessMap.transform;
    case Texture::Retroreflection:
        return options.retroreflectionMap.transform;
    case Texture::None:
        break;
    }

    throw std::logic_error("Haylen hit an internal error while it animated a texture of a material. Please report it.");
}

} // namespace haylen::graphics3d
