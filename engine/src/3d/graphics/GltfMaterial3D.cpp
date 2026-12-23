#include "3d/graphics/GltfMaterial3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/io/MemoryReader.hpp"

namespace haylen::graphics3d {

GltfMaterial3D::Result GltfMaterial3D::read(const gltf::Document& document, const gpu::Device::Capabilities& device, const graphics::ImageDecoders& decoders) {
    const Decoding decoding{.device = device, .decoders = decoders};
    return GltfMaterial3D(document, &decoding).readMaterials();
}

GltfMaterial3D::Result GltfMaterial3D::readWithoutImages(const gltf::Document& document) {
    return GltfMaterial3D(document, nullptr).readMaterials();
}

GltfMaterial3D::Result GltfMaterial3D::readMaterials() {
    for (std::size_t material = 0; material < document.materials.size(); ++material) {
        result.materials.push_back(readMaterial(material));
    }

    return std::move(result);
}

ModelData3D::Material GltfMaterial3D::readMaterial(std::size_t material) {
    const gltf::Material& source = document.materials[material];
    const std::string owner = std::format("material {} of the glTF file \"{}\"", material, document.file);
    coordinates = {};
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
        made.baseColorTexture = readTexture(*source.baseColorTexture, graphics::Texture::ColorSpace::Srgb, owner, math::Color::black());
        options.baseColorTransform = readTransform(*source.baseColorTexture, owner);
    }

    // An unlit surface shows its base color alone, so the file keeps the rest of the material for the renderers that do not draw it unlit.
    if (!source.unlit) {
        readSurface(source, made, owner);
        readLayers(source, made, owner);
    }

    for (std::uint32_t place = 0; place < coordinates.size(); ++place) {
        made.coordinateSets[place] = coordinates[place].value_or(place);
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
        made.normalTexture = readTexture(*source.normalTexture, graphics::Texture::ColorSpace::Linear, owner, kFlatNormal);
        options.normalTransform = readTransform(*source.normalTexture, owner);
    }

    if (source.occlusionTexture) {
        made.occlusionTexture = readTexture(*source.occlusionTexture, graphics::Texture::ColorSpace::Linear, owner);
        options.occlusionTransform = readTransform(*source.occlusionTexture, owner);
    }

    if (source.emissiveTexture) {
        made.emissiveTexture = readTexture(*source.emissiveTexture, graphics::Texture::ColorSpace::Srgb, owner, math::Color::black());
        options.emissiveTransform = readTransform(*source.emissiveTexture, owner);
    }

    if (source.transmission && source.transmission->factor > 0.0F) {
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

    // The scatter lights a volume as it lights a thin wall, as its draft lets a renderer without the paths of light through a volume do.
    if (source.scatter) {
        options.transmissionScatter = source.scatter->strengthFactor;
        options.transmissionScatterColor = readColor(source.scatter->multiscatterColorFactor);
        options.transmissionScatterAnisotropy = source.scatter->anisotropy;
        options.transmissionScatterMap = readMap(source.scatter->strengthTexture, images, owner);
        options.transmissionScatterColorMap = readMap(source.scatter->multiscatterColorTexture, images, owner);
    }

    if (source.retroreflection) {
        options.retroreflection = source.retroreflection->factor;
        options.retroreflectionMap = readMap(source.retroreflection->texture, images, owner);
    }

    if (source.transmission) {
        options.transmissionMap = readMap(source.transmission->texture, images, owner);
    }

    if (source.volume) {
        options.thicknessMap = readMap(source.volume->thicknessTexture, images, owner);
    }

    if (images.empty() || decoding == nullptr) {
        return;
    }

    std::vector<graphics::Image> decoded;
    decoded.reserve(images.size());
    for (const std::size_t image : images) {
        decoded.push_back(decodePixels(image));
    }

    std::vector<const graphics::Image*> layers;
    layers.reserve(decoded.size());
    for (const graphics::Image& image : decoded) {
        layers.push_back(&image);
    }

    made.maps = MapTexture3D::pack(layers);
}

// The maps of the layers pack the pixels of their images, and a video starts from those of its image, so a KTX2 image of Basis Universal transcodes to its pixels whatever the device samples.
graphics::Image GltfMaterial3D::decodePixels(std::size_t image) const {
    if (document.images[image].mimeType != "image/ktx2") {
        return document.decodeImage(image, graphics::Image::kMaxSide, decoding->decoders);
    }

    const std::string label = std::format("image {} of {}", image, document.file);
    const graphics::TextureImage texture = graphics::TextureImage::decode(document.getImageBytes(image), {}, gpu::Device::Capabilities{}, decoding->decoders, label);
    if (texture.getFormat() != gpu::Device::PixelFormat::Rgba8 || texture.getType() != gpu::Device::TextureType::Flat) {
        throw gltf::ReadError(gltf::ReadError::Problem::TextureSource, std::format("The KTX2 image {} of the glTF file \"{}\" is a map of a layer of a material or the picture of a texture before its video plays, which takes the pixels of one flat image of low dynamic range. Give it a PNG, JPEG or WebP image, or a KTX2 image of ETC1S or UASTC, in the tool that made the file.", image, document.file));
    }

    const std::vector<std::byte>& level = texture.getFileLevels().front();
    const auto* first = reinterpret_cast<const std::uint8_t*>(level.data());
    return {texture.getWidth(), texture.getHeight(), std::vector<std::uint8_t>(first, first + level.size())};
}

Material3D::Map GltfMaterial3D::readMap(const std::optional<gltf::Material::TextureInfo>& info, std::vector<std::size_t>& images, const std::string& owner) {
    if (!info) {
        return {};
    }

    // The coordinates of the map still take their place among those of the meshes.
    const Material3D::TextureTransform transform = readTransform(*info, owner);
    if (decoding == nullptr) {
        return {};
    }

    const gltf::Texture& texture = document.textures[info->index];
    if (texture.video) {
        ++result.skippedVideos;
        if (!texture.getImage()) {
            return {};
        }
    }

    const std::size_t image = findImage(info->index, owner);
    const auto found = std::ranges::find(images, image);
    const auto layer = static_cast<int>(found - images.begin());
    if (found == images.end()) {
        images.push_back(image);
    }

    const std::optional<std::size_t> sampler = texture.sampler;
    const gltf::Sampler::Wrap wrapS = sampler ? document.samplers[*sampler].wrapS : gltf::Sampler::Wrap::Repeat;
    const gltf::Sampler::Wrap wrapT = sampler ? document.samplers[*sampler].wrapT : gltf::Sampler::Wrap::Repeat;
    return {.layer = layer, .transform = transform, .wrapU = readWrap(wrapS), .wrapV = readWrap(wrapT)};
}

std::optional<std::size_t> GltfMaterial3D::readTexture(const gltf::Material::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral) {
    if (decoding == nullptr) {
        return std::nullopt;
    }

    if (document.textures[info.index].video) {
        const auto [place, fresh] = videoTextures.try_emplace({info.index, colorSpace}, result.textures.size());
        if (fresh) {
            graphics::Texture::Options options = readSampling(document.textures[info.index].sampler);
            options.colorSpace = colorSpace;
            const std::string& name = document.textures[info.index].name;
            result.textures.push_back({.video = readVideo(info.index, neutral), .options = options, .label = name.empty() ? std::format("{} texture {}", document.file, info.index) : name});
        }

        return place->second;
    }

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
    // The sampler decodes the colors of sRGB of a KTX2 image, and the values of a map stay as they are.
    const auto sampling = colorSpace == graphics::Texture::ColorSpace::Srgb ? graphics::TextureImage::Sampling::Decoded : graphics::TextureImage::Sampling::Encoded;
    graphics::TextureImage decoded = graphics::TextureImage::decode(document.getImageBytes(image), options, decoding->device, decoding->decoders, label, sampling);
    result.textures.push_back({.image = std::move(decoded), .options = options, .label = std::move(label)});
    textures.emplace(key, result.textures.size() - 1);
    return result.textures.size() - 1;
}

// A video in a file beside the document streams from the package, and one inside the document plays from a copy of its bytes, since the document goes once the model is read. The name of those bytes keeps the extension that decoders know the container by.
ModelData3D::Video GltfMaterial3D::readVideo(std::size_t texture, math::Color neutral) const {
    const gltf::Texture& source = document.textures[texture];
    const gltf::Video& video = document.videos[source.video->source];
    ModelData3D::Video made{.texture = texture, .playhead = source.video->playhead, .autoplay = source.video->autoplay, .loop = source.video->loop};
    if (video.path.empty()) {
        const std::span<const std::uint8_t> bytes = document.getVideoBytes(source.video->source);
        const std::string_view extension = video.mimeType.starts_with("video/webm") ? "webm" : "mp4";
        auto content = std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(), bytes.end());
        made.file = std::make_shared<graphics::VideoFile>(std::format("{}/video-{}.{}", document.file, source.video->source, extension), std::make_shared<io::MemoryReader>(std::move(content)));
    } else {
        made.file = std::make_shared<graphics::VideoFile>(video.path);
    }

    const std::optional<std::size_t> image = source.getImage();
    made.poster = image ? decodePixels(*image) : graphics::Image(1, 1, neutral);
    return made;
}

// The reader checked that the image exists.
std::size_t GltfMaterial3D::findImage(std::size_t texture, const std::string& owner) const {
    const std::optional<std::size_t> image = document.textures[texture].getImage();
    if (!image) {
        throw gltf::ReadError(gltf::ReadError::Problem::TextureSource, std::format("The texture {} that the {} reads names no image that Haylen reads. Give the texture a PNG, JPEG, WebP or KTX2 image in the tool that made the file.", texture, owner));
    }

    return *image;
}

Material3D::TextureTransform GltfMaterial3D::readTransform(const gltf::Material::TextureInfo& info, const std::string& owner) {
    Material3D::TextureTransform transform;
    std::uint32_t texCoord = info.texCoord;
    if (info.transform) {
        transform.offset = info.transform->offset;
        transform.rotation = info.transform->rotation;
        transform.scale = info.transform->scale;
        texCoord = info.transform->texCoord.value_or(texCoord);
    }

    transform.texCoord = placeCoordinates(texCoord, owner);
    return transform;
}

int GltfMaterial3D::placeCoordinates(std::uint32_t set, const std::string& owner) {
    if (const auto found = std::ranges::find(coordinates, set); found != coordinates.end()) {
        return static_cast<int>(found - coordinates.begin());
    }

    const std::size_t wanted = std::min<std::size_t>(set, 1);
    const std::size_t place = coordinates[wanted] ? 1 - wanted : wanted;
    if (coordinates[place]) {
        throw gltf::ReadError(gltf::ReadError::Problem::TextureCoordinates, std::format("The textures of the {} read the sets {}, {} and {} of texture coordinates, while a mesh of Haylen holds two sets for each material. Bring the textures of the material to two sets in the tool that made the file.", owner, *coordinates[0], *coordinates[1], set));
    }

    coordinates[place] = set;
    return static_cast<int>(place);
}

// The sampler of glTF names the filter of a texture drawn larger, the one of a texture drawn smaller and the blend between its mipmaps, and a sampler without a filter, like a texture without a sampler, filters linearly with mipmaps and repeats, as glTF says.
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

    const gltf::Sampler::Filter shrink = source.minFilter.value_or(gltf::Sampler::Filter::LinearMipmapLinear);
    const bool nearest = shrink == gltf::Sampler::Filter::Nearest || shrink == gltf::Sampler::Filter::NearestMipmapNearest || shrink == gltf::Sampler::Filter::NearestMipmapLinear;
    const bool blended = shrink == gltf::Sampler::Filter::NearestMipmapLinear || shrink == gltf::Sampler::Filter::LinearMipmapLinear;
    options.minFilter = nearest ? graphics::Texture::Filter::Nearest : graphics::Texture::Filter::Linear;
    options.mipFilter = blended ? graphics::Texture::Filter::Linear : graphics::Texture::Filter::Nearest;
    options.mipmaps = shrink != gltf::Sampler::Filter::Nearest && shrink != gltf::Sampler::Filter::Linear;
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
