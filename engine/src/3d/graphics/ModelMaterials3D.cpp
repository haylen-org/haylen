#include "3d/graphics/ModelMaterials3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

std::size_t ModelMaterials3D::add(const Material3D& material, const math::Color& tint) {
    const std::pair key{material.getId(), TintKey{tint.r, tint.g, tint.b, tint.a}};
    if (const auto found = materials.find(key); found != materials.end()) {
        return found->second;
    }

    const std::size_t place = plan.document.materials.size();
    plan.document.materials.push_back(write(material, tint));
    materials.emplace(key, place);
    return place;
}

std::vector<ModelMaterials3D::Shown> ModelMaterials3D::find(const Material3D& material) const {
    std::vector<Shown> shown;
    for (const auto& [key, place] : materials) {
        const TintKey& tint = key.second;
        if (key.first == material.getId()) {
            shown.push_back({.material = place, .tint = math::Color{tint[0], tint[1], tint[2], tint[3]}.getLinear()});
        }
    }

    return shown;
}

gltf::GltfMaterial3D ModelMaterials3D::write(const Material3D& material, const math::Color& tint) {
    const Material3D::Options& options = material.getOptions();
    warn(material);

    gltf::GltfMaterial3D result;
    const math::Color base = options.baseColor.getLinear();
    const math::Color shade = tint.getLinear();
    result.baseColorFactor = {std::clamp(base.r * shade.r, 0.0F, 1.0F), std::clamp(base.g * shade.g, 0.0F, 1.0F), std::clamp(base.b * shade.b, 0.0F, 1.0F), std::clamp(base.a * shade.a, 0.0F, 1.0F)};
    result.baseColorTexture = addTexture(options.baseColorTexture, options.baseColorTransform, true);
    result.alphaCutoff = options.alphaCutoff;
    result.doubleSided = options.doubleSided;
    switch (options.alphaMode) {
    case Material3D::AlphaMode::Opaque:
        result.alphaMode = gltf::GltfMaterial3D::AlphaMode::Opaque;
        break;
    case Material3D::AlphaMode::Mask:
        result.alphaMode = gltf::GltfMaterial3D::AlphaMode::Mask;
        break;
    case Material3D::AlphaMode::Hashed:
    case Material3D::AlphaMode::Blend:
        result.alphaMode = gltf::GltfMaterial3D::AlphaMode::Blend;
        break;
    }

    // A program that does not know unlit surfaces shows them as rough ones that no metal tints, as the extension asks.
    if (options.model == Material3D::Model::Unlit) {
        result.unlit = true;
        result.metallicFactor = 0.0F;
        return result;
    }

    writeSurface(options, result);
    writeReflection(options, result);
    writeTransmission(options, result);
    writeLightMap(options, result);
    return result;
}

void ModelMaterials3D::writeSurface(const Material3D::Options& options, gltf::GltfMaterial3D& result) {
    result.metallicFactor = options.metallic;
    result.roughnessFactor = options.roughness;
    result.metallicRoughnessTexture = addTexture(options.metallicRoughnessTexture, options.metallicRoughnessTransform, false);
    result.normalTexture = addTexture(options.normalTexture, options.normalTransform, false);
    result.normalScale = options.normalScale;
    result.occlusionTexture = addTexture(options.occlusionTexture, options.occlusionTransform, false);
    result.occlusionStrength = options.occlusionStrength;
    result.emissiveTexture = addTexture(options.emissiveTexture, options.emissiveTransform, true);

    // The factor of the emission goes up to 1, so the strength takes what a brighter color holds above it.
    const math::Vec3 emissive = getLinear(options.emissiveColor);
    const float brightest = std::max({1.0F, emissive.x, emissive.y, emissive.z});
    const float strength = options.emissiveStrength * brightest;
    result.emissiveFactor = emissive * (1.0F / brightest);
    if (strength != 1.0F) {
        result.emissiveStrength = strength;
    }

    if (options.ior != 1.5F) {
        result.ior = options.ior;
    }
}

void ModelMaterials3D::writeReflection(const Material3D::Options& options, gltf::GltfMaterial3D& result) {
    gltf::GltfMaterial3D::Clearcoat coat{.factor = options.clearcoat, .texture = addMap(options, options.clearcoatMap), .roughnessFactor = options.clearcoatRoughness, .roughnessTexture = addMap(options, options.clearcoatRoughnessMap), .normalTexture = addMap(options, options.clearcoatNormalMap), .normalScale = options.clearcoatNormalScale};
    if (coat.factor > 0.0F || coat.texture || coat.roughnessTexture || coat.normalTexture) {
        result.clearcoat = std::move(coat);
    }

    gltf::GltfMaterial3D::Specular specular{.factor = options.specular, .texture = addMap(options, options.specularMap), .colorFactor = getLinear(options.specularColor), .colorTexture = addMap(options, options.specularColorMap)};
    if (specular.factor != 1.0F || !isWhite(options.specularColor) || specular.texture || specular.colorTexture) {
        result.specular = std::move(specular);
    }

    gltf::GltfMaterial3D::Sheen sheen{.colorFactor = getLinear(options.sheenColor), .colorTexture = addMap(options, options.sheenColorMap), .roughnessFactor = options.sheenRoughness, .roughnessTexture = addMap(options, options.sheenRoughnessMap)};
    if (!isBlack(options.sheenColor) || sheen.colorTexture || sheen.roughnessTexture) {
        result.sheen = std::move(sheen);
    }

    gltf::GltfMaterial3D::Iridescence film{.factor = options.iridescence, .texture = addMap(options, options.iridescenceMap), .ior = options.iridescenceIor, .thicknessMinimum = options.iridescenceThicknessMinimum, .thicknessMaximum = options.iridescenceThicknessMaximum, .thicknessTexture = addMap(options, options.iridescenceThicknessMap)};
    if (film.factor > 0.0F || film.texture || film.thicknessTexture) {
        result.iridescence = std::move(film);
    }

    gltf::GltfMaterial3D::Anisotropy stretch{.strength = options.anisotropy, .rotation = options.anisotropyRotation, .texture = addMap(options, options.anisotropyMap)};
    if (stretch.strength != 0.0F || stretch.texture) {
        result.anisotropy = std::move(stretch);
    }

    gltf::GltfMaterial3D::Retroreflection back{.factor = options.retroreflection, .texture = addMap(options, options.retroreflectionMap)};
    if (back.factor > 0.0F || back.texture) {
        result.retroreflection = std::move(back);
    }
}

void ModelMaterials3D::writeTransmission(const Material3D::Options& options, gltf::GltfMaterial3D& result) {
    gltf::GltfMaterial3D::DiffuseTransmission diffuse{.factor = options.diffuseTransmission, .texture = addMap(options, options.diffuseTransmissionMap), .colorFactor = getLinear(options.diffuseTransmissionColor), .colorTexture = addMap(options, options.diffuseTransmissionColorMap)};
    if (diffuse.factor > 0.0F || diffuse.texture || diffuse.colorTexture) {
        result.diffuseTransmission = std::move(diffuse);
    }

    gltf::GltfMaterial3D::Scatter scatter{.strengthFactor = options.transmissionScatter, .strengthTexture = addMap(options, options.transmissionScatterMap), .multiscatterColorFactor = getLinear(options.transmissionScatterColor), .multiscatterColorTexture = addMap(options, options.transmissionScatterColorMap), .anisotropy = options.transmissionScatterAnisotropy};
    if (scatter.strengthFactor > 0.0F || scatter.strengthTexture || scatter.multiscatterColorTexture) {
        result.scatter = std::move(scatter);
    }

    gltf::GltfMaterial3D::Transmission transmission{.factor = options.transmission, .texture = addMap(options, options.transmissionMap)};
    if (transmission.factor > 0.0F || transmission.texture) {
        result.transmission = std::move(transmission);
    }

    gltf::GltfMaterial3D::Volume volume{.thicknessFactor = options.thickness, .thicknessTexture = addMap(options, options.thicknessMap), .attenuationDistance = options.attenuationDistance, .attenuationColor = getLinear(options.attenuationColor)};
    if (volume.thicknessFactor > 0.0F || volume.thicknessTexture || std::isfinite(volume.attenuationDistance)) {
        result.volume = std::move(volume);
    }

    if (options.dispersion > 0.0F) {
        result.dispersion = options.dispersion;
    }
}

void ModelMaterials3D::writeLightMap(const Material3D::Options& options, gltf::GltfMaterial3D& result) {
    const std::optional<gltf::GltfMaterial3D::TextureInfo> light = addMap(options, options.lightMap, true);
    if (light) {
        result.lightMap = gltf::GltfMaterial3D::LightMap{.texture = *light, .range = options.lightMapRange, .directionTexture = addMap(options, options.lightMapDirection, true), .shadowMaskTexture = addMap(options, options.shadowMask, true), .bicubic = options.lightMapBicubic};
    }
}

void ModelMaterials3D::warn(const Material3D& material) {
    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        plan.warnings.insert("A glTF file holds no shaders, so a material with a shader of its own keeps only its options.");
    }

    if (options.model != Material3D::Model::Lit && options.model != Material3D::Model::Unlit) {
        plan.warnings.insert(std::format("A glTF file holds lit and unlit materials, so a material of the model \"{}\" becomes a lit one.", core::EnumNames<Material3D::Model>::name(options.model)));
    }

    const std::array<std::pair<bool, std::string_view>, 16> lost{{
        {options.projection != Material3D::Projection::Uv, "projection"},
        {options.blend != Material3D::Blend::Normal, "blend"},
        {options.normalSpace != Material3D::NormalSpace::Tangent, "normalSpace"},
        {options.shells > 1, "shells"},
        {options.contourWidth > 0.0F, "contourWidth"},
        {options.flakes > 0.0F, "flakes"},
        {options.wireframeWidth > 0.0F, "wireframeWidth"},
        {options.subsurface > 0.0F, "subsurface"},
        {options.reflectionEnvironment.has_value(), "reflectionEnvironment"},
        {options.alphaMap.layer >= 0, "alphaMap"},
        {options.heightMap.layer >= 0, "heightMap"},
        {options.detailColorMap.layer >= 0, "detailColorMap"},
        {options.detailNormalMap.layer >= 0, "detailNormalMap"},
        {options.bumpMap.layer >= 0, "bumpMap"},
        {options.displacementMap.layer >= 0, "displacementMap"},
        {options.environmentMapping != Material3D::EnvironmentMapping::None, "environmentMapping"},
    }};
    for (const auto& [used, name] : lost) {
        if (used) {
            plan.warnings.insert(std::format("A glTF file does not hold the option \"{}\" of a material, so the export leaves it out.", name));
        }
    }
}

std::optional<gltf::GltfMaterial3D::TextureInfo> ModelMaterials3D::addTexture(const graphics::Texture& texture, const Material3D::TextureTransform& transform, bool color) {
    if (!texture.isValid()) {
        return std::nullopt;
    }

    if (texture.getType() != gpu::Device::TextureType::Flat) {
        plan.warnings.insert(std::format("The materials of a glTF file read flat images, so the export leaves out a texture of the type \"{}\".", graphics::Texture::typeName(texture.getType())));
        return std::nullopt;
    }

    if (gpu::ImageInfo::isDepth(texture.getFormat())) {
        plan.warnings.insert("The materials of a glTF file read colors, so the export leaves out a texture that holds the depth of a render target.");
        return std::nullopt;
    }

    const std::size_t image = addImage(texture, 0, color && texture.getColorSpace() == graphics::Texture::ColorSpace::Linear);
    return place(addSampled(image, getSampler(texture)), transform);
}

// The layers of a map texture hold the bytes of their images as glTF reads them, the colors with the curve of sRGB.
std::optional<gltf::GltfMaterial3D::TextureInfo> ModelMaterials3D::addMap(const Material3D::Options& options, const Material3D::Map& map, bool keepsValues) {
    if (map.layer < 0 || !options.mapTexture.isValid()) {
        return std::nullopt;
    }

    gltf::GltfSampler3D sampler = getSampler(options.mapTexture);
    sampler.wrapS = getWrap(map.wrapU);
    sampler.wrapT = getWrap(map.wrapV);
    const std::size_t image = addImage(options.mapTexture, map.layer, false);
    plan.images[image].keepsValues = plan.images[image].keepsValues || keepsValues;
    return place(addSampled(image, sampler), map.transform);
}

std::size_t ModelMaterials3D::addImage(const graphics::Texture& texture, int layer, bool encodes) {
    const ImageKey key{texture.getId(), layer, encodes};
    if (const auto found = layers.find(key); found != layers.end()) {
        return found->second;
    }

    // The image takes its media type once its pixels are encoded, but for KTX2, which holds whole flat textures.
    const bool whole = images == ModelExport3D::Images::Ktx2 && !encodes && texture.getType() == gpu::Device::TextureType::Flat;
    const std::size_t place = plan.document.images.size();
    gltf::GltfImage3D image;
    image.name = layer == 0 ? std::string(texture.getLabel()) : std::string();
    image.mimeType = whole ? "image/ktx2" : "image/png";
    plan.document.images.push_back(std::move(image));
    plan.images.push_back({.texture = texture, .layer = layer, .encodes = encodes});
    layers.emplace(key, place);
    return place;
}

std::size_t ModelMaterials3D::addSampled(std::size_t image, const gltf::GltfSampler3D& sampler) {
    const std::tuple key{image, static_cast<int>(*sampler.magFilter), static_cast<int>(*sampler.minFilter), static_cast<int>(sampler.wrapS), static_cast<int>(sampler.wrapT)};
    if (const auto found = textures.find(key); found != textures.end()) {
        return found->second;
    }

    gltf::GltfDocument3D& document = plan.document;
    // clang-format off
    const auto same = std::ranges::find_if(document.samplers, [&sampler](const gltf::GltfSampler3D& other) {
        return other.magFilter == sampler.magFilter && other.minFilter == sampler.minFilter && other.wrapS == sampler.wrapS && other.wrapT == sampler.wrapT;
    });
    // clang-format on
    const auto samplerPlace = static_cast<std::size_t>(same - document.samplers.begin());
    if (same == document.samplers.end()) {
        document.samplers.push_back(sampler);
    }

    gltf::GltfTexture3D made;
    made.sampler = samplerPlace;
    if (document.images[image].mimeType == "image/ktx2") {
        made.extensions = core::Json{{"KHR_texture_basisu", {{"source", image}}}};
    } else {
        made.source = image;
    }

    document.textures.push_back(std::move(made));
    textures.emplace(key, document.textures.size() - 1);
    return document.textures.size() - 1;
}

gltf::GltfMaterial3D::TextureInfo ModelMaterials3D::place(std::size_t texture, const Material3D::TextureTransform& transform) {
    gltf::GltfMaterial3D::TextureInfo info;
    info.index = texture;
    info.texCoord = static_cast<std::uint32_t>(transform.texCoord);
    if (transform.offset != math::Vec2{} || transform.rotation != 0.0F || transform.scale != math::Vec2{1.0F, 1.0F}) {
        gltf::GltfMaterial3D::TextureTransform& moved = info.transform.emplace(gltf::GltfMaterial3D::TextureTransform{});
        moved.offset = transform.offset;
        moved.rotation = transform.rotation;
        moved.scale = transform.scale;
    }

    return info;
}

gltf::GltfSampler3D ModelMaterials3D::getSampler(const graphics::Texture& texture) {
    using Filter = gltf::GltfSampler3D::Filter;
    const graphics::Texture::Options options = texture.getOptions();
    const bool smooth = options.getMinFilter() != graphics::Texture::Filter::Nearest;
    const bool blended = options.getMipFilter() != graphics::Texture::Filter::Nearest;
    gltf::GltfSampler3D sampler;
    sampler.magFilter = options.filter == graphics::Texture::Filter::Nearest ? Filter::Nearest : Filter::Linear;
    sampler.wrapS = getWrap(options.wrapU);
    sampler.wrapT = getWrap(options.wrapV);
    if (texture.getMipLevels() == 1) {
        sampler.minFilter = smooth ? Filter::Linear : Filter::Nearest;
    } else if (blended) {
        sampler.minFilter = smooth ? Filter::LinearMipmapLinear : Filter::NearestMipmapLinear;
    } else {
        sampler.minFilter = smooth ? Filter::LinearMipmapNearest : Filter::NearestMipmapNearest;
    }

    return sampler;
}

// A glTF file knows no border color, so a border becomes the edge of the image.
gltf::GltfSampler3D::Wrap ModelMaterials3D::getWrap(graphics::Texture::Wrap wrap) noexcept {
    switch (wrap) {
    case graphics::Texture::Wrap::Repeat:
        return gltf::GltfSampler3D::Wrap::Repeat;
    case graphics::Texture::Wrap::Mirror:
        return gltf::GltfSampler3D::Wrap::MirroredRepeat;
    case graphics::Texture::Wrap::Clamp:
    case graphics::Texture::Wrap::Border:
        break;
    }

    return gltf::GltfSampler3D::Wrap::ClampToEdge;
}

math::Vec3 ModelMaterials3D::getLinear(const math::Color& color) noexcept {
    const math::Color linear = color.getLinear();
    return {linear.r, linear.g, linear.b};
}

bool ModelMaterials3D::isWhite(const math::Color& color) noexcept {
    return color.r == 1.0F && color.g == 1.0F && color.b == 1.0F;
}

bool ModelMaterials3D::isBlack(const math::Color& color) noexcept {
    return color.r == 0.0F && color.g == 0.0F && color.b == 0.0F;
}

} // namespace haylen::graphics3d
