#include "3d/graphics/GltfMaterial3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureImage.hpp"

namespace haylen::graphics3d {

GltfMaterial3D::Result GltfMaterial3D::read(const gltf::Document& document) {
    GltfMaterial3D reader(document);
    for (std::size_t material = 0; material < document.materials.size(); ++material) {
        reader.result.materials.push_back(reader.readMaterial(material));
    }

    return std::move(reader.result);
}

ModelData3D::Material GltfMaterial3D::readMaterial(std::size_t material) {
    const gltf::Material& source = document.materials[material];
    const std::string owner = std::format("material {} of the glTF file \"{}\"", material, document.file);
    ModelData3D::Material made;
    Material3D::Options& options = made.options;
    options.model = source.unlit ? Material3D::Model::Unlit : Material3D::Model::Lit;
    options.baseColor = math::Color::fromLinear({source.baseColorFactor.x, source.baseColorFactor.y, source.baseColorFactor.z, source.baseColorFactor.w});
    options.alphaCutoff = source.alphaCutoff;
    options.doubleSided = source.doubleSided;
    switch (source.alphaMode) {
    case gltf::Material::AlphaMode::Opaque:
        options.alphaMode = Material3D::AlphaMode::Opaque;
        break;
    case gltf::Material::AlphaMode::Mask:
        options.alphaMode = Material3D::AlphaMode::Mask;
        break;
    case gltf::Material::AlphaMode::Blend:
        options.alphaMode = Material3D::AlphaMode::Blend;
        break;
    }

    if (source.baseColorTexture) {
        made.baseColorTexture = readTexture(*source.baseColorTexture, graphics::Texture::ColorSpace::Srgb, owner);
        options.baseColorTransform = readTransform(*source.baseColorTexture, owner);
    }

    // An unlit surface shows its base color alone, so the file keeps the rest of the material for the renderers that do not draw it unlit.
    if (!source.unlit) {
        readSurface(source, made, owner);
        readLayers(source, made, owner);
    }

    return made;
}

void GltfMaterial3D::readSurface(const gltf::Material& source, ModelData3D::Material& made, const std::string& owner) {
    Material3D::Options& options = made.options;
    options.metallic = source.metallicFactor;
    options.roughness = source.roughnessFactor;
    options.normalScale = source.normalScale;
    options.occlusionStrength = source.occlusionStrength;
    options.emissiveColor = readColor(source.emissiveFactor);
    options.emissiveStrength = source.emissiveStrength.value_or(1.0F);
    options.ior = source.ior.value_or(1.5F);
    options.dispersion = source.dispersion.value_or(0.0F);
    if (source.metallicRoughnessTexture) {
        made.metallicRoughnessTexture = readTexture(*source.metallicRoughnessTexture, graphics::Texture::ColorSpace::Linear, owner);
        options.metallicRoughnessTransform = readTransform(*source.metallicRoughnessTexture, owner);
    }

    if (source.normalTexture) {
        made.normalTexture = readTexture(*source.normalTexture, graphics::Texture::ColorSpace::Linear, owner);
        options.normalTransform = readTransform(*source.normalTexture, owner);
    }

    if (source.occlusionTexture) {
        made.occlusionTexture = readTexture(*source.occlusionTexture, graphics::Texture::ColorSpace::Linear, owner);
        options.occlusionTransform = readTransform(*source.occlusionTexture, owner);
    }

    if (source.emissiveTexture) {
        made.emissiveTexture = readTexture(*source.emissiveTexture, graphics::Texture::ColorSpace::Srgb, owner);
        options.emissiveTransform = readTransform(*source.emissiveTexture, owner);
    }

    if (source.transmission && source.transmission->factor > 0.0F) {
        if (source.alphaMode == gltf::Material::AlphaMode::Mask) {
            throw gltf::ReadError(gltf::ReadError::Problem::MaterialConflict, std::format("The {} both masks its alpha and lets light through, which Haylen does not draw together. Give the material the alpha mode \"OPAQUE\" or \"BLEND\" in the tool that made it.", owner));
        }

        options.transmission = source.transmission->factor;
    }

    // The volume of glTF bends the light through a body as thick as its thickness, which the closed shapes that files give a volume, such as a glass or a gem, fit best as a round body.
    if (source.volume) {
        options.thickness = source.volume->thicknessFactor;
        options.refraction = source.volume->thicknessFactor > 0.0F ? Material3D::Refraction::Sphere : Material3D::Refraction::Thin;
        options.attenuationDistance = source.volume->attenuationDistance;
        options.attenuationColor = readColor(source.volume->attenuationColor);
    }
}

// The maps of the layers of a material read the images of the file, one layer of its map texture for each image, which the maps of one image share.
void GltfMaterial3D::readLayers(const gltf::Material& source, ModelData3D::Material& made, const std::string& owner) {
    Material3D::Options& options = made.options;
    std::vector<std::size_t> images;
    if (source.clearcoat) {
        options.clearcoat = source.clearcoat->factor;
        options.clearcoatRoughness = source.clearcoat->roughnessFactor;
        options.clearcoatNormalScale = source.clearcoat->normalScale;
        options.clearcoatMap = readMap(source.clearcoat->texture, images, owner);
        options.clearcoatRoughnessMap = readMap(source.clearcoat->roughnessTexture, images, owner);
        options.clearcoatNormalMap = readMap(source.clearcoat->normalTexture, images, owner);
    }

    if (source.specular) {
        options.specular = source.specular->factor;
        options.specularColor = readColor(source.specular->colorFactor);
        options.specularMap = readMap(source.specular->texture, images, owner);
        options.specularColorMap = readMap(source.specular->colorTexture, images, owner);
    }

    if (source.sheen) {
        options.sheenColor = readColor(source.sheen->colorFactor);
        options.sheenRoughness = source.sheen->roughnessFactor;
        options.sheenColorMap = readMap(source.sheen->colorTexture, images, owner);
        options.sheenRoughnessMap = readMap(source.sheen->roughnessTexture, images, owner);
    }

    if (source.iridescence) {
        options.iridescence = source.iridescence->factor;
        options.iridescenceIor = source.iridescence->ior;
        options.iridescenceThicknessMinimum = source.iridescence->thicknessMinimum;
        options.iridescenceThicknessMaximum = source.iridescence->thicknessMaximum;
        options.iridescenceMap = readMap(source.iridescence->texture, images, owner);
        options.iridescenceThicknessMap = readMap(source.iridescence->thicknessTexture, images, owner);
    }

    if (source.anisotropy) {
        options.anisotropy = source.anisotropy->strength;
        options.anisotropyRotation = source.anisotropy->rotation;
        options.anisotropyMap = readMap(source.anisotropy->texture, images, owner);
    }

    if (source.diffuseTransmission) {
        options.diffuseTransmission = source.diffuseTransmission->factor;
        options.diffuseTransmissionColor = readColor(source.diffuseTransmission->colorFactor);
        options.diffuseTransmissionMap = readMap(source.diffuseTransmission->texture, images, owner);
        options.diffuseTransmissionColorMap = readMap(source.diffuseTransmission->colorTexture, images, owner);
    }

    if (images.empty()) {
        return;
    }

    std::vector<graphics::Image> decoded;
    decoded.reserve(images.size());
    for (const std::size_t image : images) {
        decoded.push_back(document.decodeImage(image, graphics::Image::kMaxSide));
    }

    std::vector<const graphics::Image*> layers;
    layers.reserve(decoded.size());
    for (const graphics::Image& image : decoded) {
        layers.push_back(&image);
    }

    made.maps = MapTexture3D::pack(layers);
}

Material3D::Map GltfMaterial3D::readMap(const std::optional<gltf::Material::TextureInfo>& info, std::vector<std::size_t>& images, const std::string& owner) const {
    if (!info) {
        return {};
    }

    const std::size_t image = findImage(info->index, owner);
    const auto found = std::ranges::find(images, image);
    const auto layer = static_cast<int>(found - images.begin());
    if (found == images.end()) {
        images.push_back(image);
    }

    const std::optional<std::size_t> sampler = document.textures[info->index].sampler;
    const gltf::Sampler::Wrap wrapS = sampler ? document.samplers[*sampler].wrapS : gltf::Sampler::Wrap::Repeat;
    const gltf::Sampler::Wrap wrapT = sampler ? document.samplers[*sampler].wrapT : gltf::Sampler::Wrap::Repeat;
    return {.layer = layer, .transform = readTransform(*info, owner), .wrapU = readWrap(wrapS), .wrapV = readWrap(wrapT)};
}

std::size_t GltfMaterial3D::readTexture(const gltf::Material::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner) {
    const std::size_t image = findImage(info.index, owner);
    const std::optional<std::size_t> sampler = document.textures[info.index].sampler;
    const TextureKey key{image, sampler, colorSpace};
    if (const auto found = textures.find(key); found != textures.end()) {
        return found->second;
    }

    graphics::Texture::Options options = readSampling(sampler);
    options.colorSpace = colorSpace;
    const gltf::Image& source = document.images[image];
    std::string label = source.name.empty() ? std::format("{} image {}", document.file, image) : source.name;
    graphics::TextureImage decoded = graphics::TextureImage::decode(document.getImageBytes(image), options, label);
    result.textures.push_back({.image = std::move(decoded), .options = options, .label = std::move(label)});
    textures.emplace(key, result.textures.size() - 1);
    return result.textures.size() - 1;
}

// A texture of the extension `EXT_texture_webp` reads its WebP image, which Haylen decodes on every platform, in place of its fallback, and the reader checked that the image exists.
std::size_t GltfMaterial3D::findImage(std::size_t texture, const std::string& owner) const {
    const gltf::Texture& source = document.textures[texture];
    if (source.extensions.is_object() && source.extensions.contains("EXT_texture_webp")) {
        return source.extensions.at("EXT_texture_webp").at("source").get<std::size_t>();
    }

    if (!source.source) {
        throw gltf::ReadError(gltf::ReadError::Problem::TextureSource, std::format("The texture {} that the {} reads names no image that Haylen reads. Give the texture a PNG, JPEG or WebP image in the tool that made the file.", texture, owner));
    }

    return *source.source;
}

Material3D::TextureTransform GltfMaterial3D::readTransform(const gltf::Material::TextureInfo& info, const std::string& owner) const {
    Material3D::TextureTransform transform;
    std::uint32_t texCoord = info.texCoord;
    if (info.transform) {
        transform.offset = info.transform->offset;
        transform.rotation = info.transform->rotation;
        transform.scale = info.transform->scale;
        texCoord = info.transform->texCoord.value_or(texCoord);
    }

    if (texCoord > 1) {
        throw gltf::ReadError(gltf::ReadError::Problem::TextureCoordinates, std::format("A texture of the {} reads the texture coordinates {}, while Haylen reads the first two sets of a mesh. Move the texture to the coordinates 0 or 1 in the tool that made the file.", owner, texCoord));
    }

    transform.texCoord = static_cast<int>(texCoord);
    return transform;
}

// The sampler of glTF filters by its magnification filter and keeps mipmaps unless its minification filter reads none, and a texture without a sampler filters linearly with mipmaps and repeats, as glTF says.
graphics::Texture::Options GltfMaterial3D::readSampling(std::optional<std::size_t> sampler) const {
    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = true};
    options.setWrap(graphics::Texture::Wrap::Repeat);
    if (!sampler) {
        return options;
    }

    const gltf::Sampler& source = document.samplers[*sampler];
    if (source.magFilter == gltf::Sampler::Filter::Nearest) {
        options.filter = graphics::Texture::Filter::Nearest;
    }

    options.mipmaps = source.minFilter != gltf::Sampler::Filter::Nearest && source.minFilter != gltf::Sampler::Filter::Linear;
    options.wrapU = readWrap(source.wrapS);
    options.wrapV = readWrap(source.wrapT);
    return options;
}

graphics::Texture::Wrap GltfMaterial3D::readWrap(gltf::Sampler::Wrap wrap) noexcept {
    switch (wrap) {
    case gltf::Sampler::Wrap::ClampToEdge:
        return graphics::Texture::Wrap::Clamp;
    case gltf::Sampler::Wrap::MirroredRepeat:
        return graphics::Texture::Wrap::Mirror;
    case gltf::Sampler::Wrap::Repeat:
        return graphics::Texture::Wrap::Repeat;
    }

    return graphics::Texture::Wrap::Repeat;
}

// The colors of glTF are linear, and the colors of a material are sRGB.
math::Color GltfMaterial3D::readColor(math::Vec3 linear) noexcept {
    return math::Color::fromLinear({linear.x, linear.y, linear.z, 1.0F});
}

} // namespace haylen::graphics3d
