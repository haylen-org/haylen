#include "3d/graphics/MaterialTrack3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// A value that changes nothing leaves the material as it is, so a clip that holds a property still makes no new version of the material.
void MaterialTrack3D::apply(const animation::TrackClient::Sample& sample) {
    const gltf::AnimationPointer pointer = parse(sample.target);
    Material3D material = copies.getAnimatedMaterial(sample.node, pointer.index);
    Material3D::Options options = material.getOptions();
    write(options, pointer, sample.value);
    if (options != material.getOptions()) {
        material.setOptions(options);
    }
}

math::Vec4 MaterialTrack3D::getRest(std::uint64_t node, std::string_view target) {
    const gltf::AnimationPointer pointer = parse(target);
    const Material3D material = copies.getFileMaterial(node, pointer.index);
    return read(material.getOptions(), pointer);
}

gltf::AnimationPointer MaterialTrack3D::parse(std::string_view target) {
    const std::optional<gltf::AnimationPointer> pointer = gltf::AnimationPointer::parse(target);
    if (!pointer || pointer->object != gltf::AnimationPointer::Object::Material) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of a property of a material of a glTF file, such as \"/materials/0/pbrMetallicRoughness/baseColorFactor\".", target, animation3d::Clip3D::kMaterialTrack));
    }

    return *pointer;
}

// The options are those of a material or a copy of them that the track writes, so the transform it returns is as constant as they are.
template <typename Options> auto& MaterialTrack3D::findTransform(Options& options, gltf::AnimationPointer::Texture texture) {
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
    case Texture::ScatterStrength:
        return options.transmissionScatterMap.transform;
    case Texture::MultiscatterColor:
        return options.transmissionScatterColorMap.transform;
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

// The inverse of `write`, which reads the colors of a material as the linear colors of glTF.
math::Vec4 MaterialTrack3D::read(const Material3D::Options& options, const gltf::AnimationPointer& pointer) {
    using Property = gltf::AnimationPointer::Property;
    const auto scalar = [](float value) { return math::Vec4{value, 0.0F, 0.0F, 0.0F}; };
    // clang-format off
    const auto linear = [](const math::Color& color) {
        const math::Color value = color.getLinear();
        return math::Vec4{value.r, value.g, value.b, value.a};
    };
    // clang-format on
    switch (pointer.property) {
    case Property::BaseColorFactor:
        return linear(options.baseColor);
    case Property::MetallicFactor:
        return scalar(options.metallic);
    case Property::RoughnessFactor:
        return scalar(options.roughness);
    case Property::AlphaCutoff:
        return scalar(options.alphaCutoff);
    case Property::EmissiveFactor:
        return linear(options.emissiveColor);
    case Property::NormalScale:
        return scalar(options.normalScale);
    case Property::OcclusionStrength:
        return scalar(options.occlusionStrength);
    case Property::EmissiveStrength:
        return scalar(options.emissiveStrength);
    case Property::Ior:
        return scalar(options.ior);
    case Property::Dispersion:
        return scalar(options.dispersion);
    case Property::TransmissionFactor:
        return scalar(options.transmission);
    case Property::ThicknessFactor:
        return scalar(options.thickness);
    case Property::AttenuationDistance:
        return scalar(options.attenuationDistance);
    case Property::AttenuationColor:
        return linear(options.attenuationColor);
    case Property::ClearcoatFactor:
        return scalar(options.clearcoat);
    case Property::ClearcoatRoughnessFactor:
        return scalar(options.clearcoatRoughness);
    case Property::ClearcoatNormalScale:
        return scalar(options.clearcoatNormalScale);
    case Property::SpecularFactor:
        return scalar(options.specular);
    case Property::SpecularColorFactor:
        return linear(options.specularColor);
    case Property::SheenColorFactor:
        return linear(options.sheenColor);
    case Property::SheenRoughnessFactor:
        return scalar(options.sheenRoughness);
    case Property::IridescenceFactor:
        return scalar(options.iridescence);
    case Property::IridescenceIor:
        return scalar(options.iridescenceIor);
    case Property::IridescenceThicknessMinimum:
        return scalar(options.iridescenceThicknessMinimum);
    case Property::IridescenceThicknessMaximum:
        return scalar(options.iridescenceThicknessMaximum);
    case Property::AnisotropyStrength:
        return scalar(options.anisotropy);
    case Property::AnisotropyRotation:
        return scalar(options.anisotropyRotation);
    case Property::DiffuseTransmissionFactor:
        return scalar(options.diffuseTransmission);
    case Property::DiffuseTransmissionColorFactor:
        return linear(options.diffuseTransmissionColor);
    case Property::ScatterStrengthFactor:
        return scalar(options.transmissionScatter);
    case Property::MultiscatterColorFactor:
        return linear(options.transmissionScatterColor);
    case Property::ScatterAnisotropy:
        return scalar(options.transmissionScatterAnisotropy);
    case Property::RetroreflectionFactor:
        return scalar(options.retroreflection);
    case Property::TextureOffset: {
        const math::Vec2 offset = findTransform(options, pointer.texture).offset;
        return {offset.x, offset.y, 0.0F, 0.0F};
    }
    case Property::TextureRotation:
        return scalar(findTransform(options, pointer.texture).rotation);
    case Property::TextureScale: {
        const math::Vec2 scale = findTransform(options, pointer.texture).scale;
        return {scale.x, scale.y, 0.0F, 0.0F};
    }
    default:
        return {};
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
    case Property::ScatterStrengthFactor:
        options.transmissionScatter = value.x;
        return;
    case Property::MultiscatterColorFactor:
        options.transmissionScatterColor = color;
        return;
    case Property::ScatterAnisotropy:
        options.transmissionScatterAnisotropy = value.x;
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

} // namespace haylen::graphics3d
