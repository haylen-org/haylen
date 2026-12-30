#include "3d/graphics/GltfMaterialReader3D.hpp"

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

#include "3d/graphics/GltfPixels3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics3d {

GltfMaterialReader3D::Result GltfMaterialReader3D::read(const gltf::GltfDocument3D& document, const gpu::Device::Capabilities& device, gpu::Language language, const graphics::ImageDecoders& decoders, int proceduralSize, core::JobSystem* jobs) {
    GltfProcedurals3D procedurals(document, decoders, {.size = proceduralSize, .largestSide = device.maxTextureSize, .jobs = jobs});
    const Decoding decoding{.device = device, .language = language, .decoders = decoders, .procedurals = procedurals};
    Result result = GltfMaterialReader3D(document, &decoding).readMaterials();
    result.proceduralNotes = procedurals.takeNotes();
    return result;
}

GltfMaterialReader3D::Result GltfMaterialReader3D::readWithoutImages(const gltf::GltfDocument3D& document) {
    return GltfMaterialReader3D(document, nullptr).readMaterials();
}

GltfMaterialReader3D::Result GltfMaterialReader3D::readMaterials() {
    for (std::size_t material = 0; material < document.materials.size(); ++material) {
        result.materials.push_back(readMaterial(material));
    }

    return std::move(result);
}

ModelData3D::Material GltfMaterialReader3D::readMaterial(std::size_t material) {
    const gltf::GltfMaterial3D& source = document.materials[material];
    const std::string owner = std::format("material {} of the glTF file \"{}\"", material, document.file);
    current = material;
    coordinates = {};
    ModelData3D::Material made{.name = source.name.empty() ? std::format("material {}", material) : source.name};
    Material3D::Options& options = made.options;
    options.model = source.unlit ? Material3D::Model::Unlit : Material3D::Model::Lit;
    options.baseColor = math::Color::fromLinear({source.baseColorFactor.x, source.baseColorFactor.y, source.baseColorFactor.z, source.baseColorFactor.w});
    options.alphaCutoff = source.alphaCutoff;
    options.doubleSided = source.doubleSided;
    switch (source.alphaMode) {
    case gltf::GltfMaterial3D::AlphaMode::Opaque:
        options.alphaMode = Material3D::AlphaMode::Opaque;
        break;
    case gltf::GltfMaterial3D::AlphaMode::Mask:
        options.alphaMode = Material3D::AlphaMode::Mask;
        break;
    case gltf::GltfMaterial3D::AlphaMode::Blend:
        options.alphaMode = Material3D::AlphaMode::Blend;
        break;
    }

    if (source.shader && decoding != nullptr) {
        made.surface = readShader(*source.shader, owner);
        placeSets(made);
        return made;
    }

    if (source.baseColorTexture) {
        const Slot slot = readSlot(*source.baseColorTexture, graphics::Texture::ColorSpace::Srgb, owner, math::Color::black());
        made.baseColorTexture = slot.texture;
        options.baseColorTransform = slot.transform;
    }

    // An unlit surface shows its base color alone, so the file keeps the rest of the material for the renderers that do not draw it unlit.
    if (!source.unlit) {
        readSurface(source, made, owner);
        readLayers(source, made, owner);
    }

    if (source.impostor) {
        const gltf::GltfMaterial3D::Impostor& impostor = *source.impostor;
        const Slot slot = readSlot(impostor.normalDepthTexture, graphics::Texture::ColorSpace::Linear, owner, kFlatNormal);
        made.impostor = {.views = impostor.views, .hemisphere = impostor.hemisphere, .center = impostor.center, .radius = impostor.radius, .normalDepthTexture = slot.texture};
    }

    placeSets(made);
    return made;
}

// The shader draws the whole surface, so the graphs of the slots that it came from paint nothing.
ModelData3D::Surface GltfMaterialReader3D::readShader(const gltf::GltfMaterial3D::Shader& source, const std::string& owner) {
    const auto [place, fresh] = shaders.try_emplace(source.path);
    if (fresh) {
        place->second = graphics::Shader::load(*source.package, source.path, decoding->language);
    }

    ModelData3D::Surface made{.shader = place->second};
    for (const gltf::GltfMaterial3D::Shader::Texture& texture : source.textures) {
        const Slot slot = readSlot(texture.info, texture.isColor ? graphics::Texture::ColorSpace::Srgb : graphics::Texture::ColorSpace::Linear, owner);
        made.textures.push_back({.name = texture.name, .texture = slot.texture, .transform = slot.transform});
    }

    return made;
}

void GltfMaterialReader3D::placeSets(ModelData3D::Material& made) const {
    for (std::uint32_t place = 0; place < coordinates.size(); ++place) {
        made.coordinateSets[place] = coordinates[place].value_or(place);
    }
}

void GltfMaterialReader3D::readSurface(const gltf::GltfMaterial3D& source, ModelData3D::Material& made, const std::string& owner) {
    Material3D::Options& options = made.options;
    options.metallic = source.metallicFactor;
    options.roughness = source.roughnessFactor;
    options.normalScale = source.normalScale;
    options.occlusionStrength = source.occlusionStrength;
    options.emissiveColor = readColor(source.emissiveFactor);
    options.emissiveStrength = source.emissiveStrength.value_or(1.0F);
    options.ior = source.ior == 0.0F ? kMirrorIor : source.ior.value_or(1.5F);
    options.dispersion = source.dispersion.value_or(0.0F);
    if (source.metallicRoughnessTexture) {
        const Slot slot = readSlot(*source.metallicRoughnessTexture, graphics::Texture::ColorSpace::Linear, owner);
        made.metallicRoughnessTexture = slot.texture;
        options.metallicRoughnessTransform = slot.transform;
    }

    if (source.normalTexture) {
        const Slot slot = readSlot(*source.normalTexture, graphics::Texture::ColorSpace::Linear, owner, kFlatNormal);
        made.normalTexture = slot.texture;
        options.normalTransform = slot.transform;
    }

    if (source.occlusionTexture) {
        const Slot slot = readSlot(*source.occlusionTexture, graphics::Texture::ColorSpace::Linear, owner);
        made.occlusionTexture = slot.texture;
        options.occlusionTransform = slot.transform;
    }

    if (source.emissiveTexture) {
        const Slot slot = readSlot(*source.emissiveTexture, graphics::Texture::ColorSpace::Srgb, owner, math::Color::black());
        made.emissiveTexture = slot.texture;
        options.emissiveTransform = slot.transform;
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

// The maps of the layers of a material read the images of the file or the pictures that its procedural graphs paint, one layer of its map texture for each, which the maps of one image or painting share.
void GltfMaterialReader3D::readLayers(const gltf::GltfMaterial3D& source, ModelData3D::Material& made, const std::string& owner) {
    constexpr graphics::Texture::ColorSpace kValues = graphics::Texture::ColorSpace::Linear;
    constexpr graphics::Texture::ColorSpace kColor = graphics::Texture::ColorSpace::Srgb;
    Material3D::Options& options = made.options;
    std::vector<Layer> layers;
    if (source.clearcoat) {
        options.clearcoat = source.clearcoat->factor;
        options.clearcoatRoughness = source.clearcoat->roughnessFactor;
        options.clearcoatNormalScale = source.clearcoat->normalScale;
        options.clearcoatMap = readMap(source.clearcoat->texture, kValues, layers, owner);
        options.clearcoatRoughnessMap = readMap(source.clearcoat->roughnessTexture, kValues, layers, owner);
        options.clearcoatNormalMap = readMap(source.clearcoat->normalTexture, kValues, layers, owner);
    }

    if (source.specular) {
        options.specular = source.specular->factor;
        options.specularColor = readColor(source.specular->colorFactor);
        options.specularMap = readMap(source.specular->texture, kValues, layers, owner);
        options.specularColorMap = readMap(source.specular->colorTexture, kColor, layers, owner);
    }

    if (source.sheen) {
        options.sheenColor = readColor(source.sheen->colorFactor);
        options.sheenRoughness = source.sheen->roughnessFactor;
        options.sheenColorMap = readMap(source.sheen->colorTexture, kColor, layers, owner);
        options.sheenRoughnessMap = readMap(source.sheen->roughnessTexture, kValues, layers, owner);
    }

    if (source.iridescence) {
        options.iridescence = source.iridescence->factor;
        options.iridescenceIor = source.iridescence->ior;
        options.iridescenceThicknessMinimum = source.iridescence->thicknessMinimum;
        options.iridescenceThicknessMaximum = source.iridescence->thicknessMaximum;
        options.iridescenceMap = readMap(source.iridescence->texture, kValues, layers, owner);
        options.iridescenceThicknessMap = readMap(source.iridescence->thicknessTexture, kValues, layers, owner);
    }

    if (source.anisotropy) {
        options.anisotropy = source.anisotropy->strength;
        options.anisotropyRotation = source.anisotropy->rotation;
        options.anisotropyMap = readMap(source.anisotropy->texture, kValues, layers, owner);
    }

    if (source.diffuseTransmission) {
        options.diffuseTransmission = source.diffuseTransmission->factor;
        options.diffuseTransmissionColor = readColor(source.diffuseTransmission->colorFactor);
        options.diffuseTransmissionMap = readMap(source.diffuseTransmission->texture, kValues, layers, owner);
        options.diffuseTransmissionColorMap = readMap(source.diffuseTransmission->colorTexture, kColor, layers, owner);
    }

    // The scatter lights a volume as it lights a thin wall, as its draft lets a renderer without the paths of light through a volume do.
    if (source.scatter) {
        options.transmissionScatter = source.scatter->strengthFactor;
        options.transmissionScatterColor = readColor(source.scatter->multiscatterColorFactor);
        options.transmissionScatterAnisotropy = source.scatter->anisotropy;
        options.transmissionScatterMap = readMap(source.scatter->strengthTexture, kValues, layers, owner);
        options.transmissionScatterColorMap = readMap(source.scatter->multiscatterColorTexture, kColor, layers, owner);
    }

    if (source.retroreflection) {
        options.retroreflection = source.retroreflection->factor;
        options.retroreflectionMap = readMap(source.retroreflection->texture, kValues, layers, owner);
    }

    if (source.transmission) {
        options.transmissionMap = readMap(source.transmission->texture, kValues, layers, owner);
    }

    if (source.volume) {
        options.thicknessMap = readMap(source.volume->thicknessTexture, kValues, layers, owner);
    }

    if (source.lightMap) {
        options.lightMapRange = source.lightMap->range;
        options.lightMapMaxLod = kLightMapMaxLod;
        options.lightMapBicubic = source.lightMap->bicubic;
        options.lightMap = readMap(source.lightMap->texture, kValues, layers, owner);
        options.lightMapDirection = readMap(source.lightMap->directionTexture, kValues, layers, owner);
        options.shadowMask = readMap(source.lightMap->shadowMaskTexture, kValues, layers, owner);
    }

    if (!layers.empty() && decoding != nullptr) {
        made.maps = packLayers(layers);
    }
}

// The materials of a scene with baked light read few lightmaps between them, so the same images pack once.
std::shared_ptr<MapTexture3D::Layers> GltfMaterialReader3D::packLayers(const std::vector<Layer>& layers) {
    const auto found = std::ranges::find(packed, layers, &std::pair<std::vector<Layer>, std::shared_ptr<MapTexture3D::Layers>>::first);
    if (found != packed.end()) {
        return found->second;
    }

    std::vector<graphics::Image> decoded;
    decoded.reserve(layers.size());
    std::vector<const graphics::Image*> images;
    images.reserve(layers.size());
    for (const Layer& layer : layers) {
        images.push_back(layer.painting != nullptr ? &layer.painting->image : &decoded.emplace_back(GltfPixels3D::decode(document, *layer.image, decoding->decoders)));
    }

    return packed.emplace_back(layers, std::make_shared<MapTexture3D::Layers>(MapTexture3D::pack(images))).second;
}

Material3D::Map GltfMaterialReader3D::readMap(const std::optional<gltf::GltfMaterial3D::TextureInfo>& info, graphics::Texture::ColorSpace colorSpace, std::vector<Layer>& layers, const std::string& owner) {
    if (!info) {
        return {};
    }

    Layer source;
    Material3D::Map map;
    if (const GltfProcedurals3D::Painting* painting = findPainting(*info, colorSpace)) {
        source.painting = painting;
        map.transform = placePainting(*painting, owner);
        map.wrapU = painting->repeats[0] ? graphics::Texture::Wrap::Repeat : graphics::Texture::Wrap::Clamp;
        map.wrapV = painting->repeats[1] ? graphics::Texture::Wrap::Repeat : graphics::Texture::Wrap::Clamp;
    } else if (!readImageMap(*info, source, map, owner)) {
        return {};
    }

    const auto found = std::ranges::find(layers, source);
    map.layer = static_cast<int>(found - layers.begin());
    if (found == layers.end()) {
        layers.push_back(source);
    }

    return map;
}

bool GltfMaterialReader3D::readImageMap(const gltf::GltfMaterial3D::TextureInfo& info, Layer& source, Material3D::Map& map, const std::string& owner) {
    // The coordinates of the map still take their place among those of the meshes.
    map.transform = readTransform(info, owner);
    if (decoding == nullptr) {
        return false;
    }

    const gltf::GltfTexture3D& texture = document.textures[info.index];
    if (texture.video) {
        ++result.skippedVideos;
        if (!texture.getImage()) {
            return false;
        }
    }

    source.image = findImage(info.index, owner);
    const std::optional<std::size_t> sampler = texture.sampler;
    map.wrapU = readWrap(sampler ? document.samplers[*sampler].wrapS : gltf::GltfSampler3D::Wrap::Repeat);
    map.wrapV = readWrap(sampler ? document.samplers[*sampler].wrapT : gltf::GltfSampler3D::Wrap::Repeat);
    return true;
}

GltfMaterialReader3D::Slot GltfMaterialReader3D::readSlot(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral) {
    if (const GltfProcedurals3D::Painting* painting = findPainting(info, colorSpace)) {
        return {.texture = addPainting(*painting, colorSpace), .transform = placePainting(*painting, owner)};
    }

    const std::optional<std::size_t> texture = readTexture(info, colorSpace, owner, neutral);
    return {.texture = texture, .transform = readTransform(info, owner)};
}

const GltfProcedurals3D::Painting* GltfMaterialReader3D::findPainting(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace) {
    return decoding != nullptr ? decoding->procedurals.paint(info, current, colorSpace) : nullptr;
}

std::size_t GltfMaterialReader3D::addPainting(const GltfProcedurals3D::Painting& painting, graphics::Texture::ColorSpace colorSpace) {
    const auto [place, fresh] = paintings.try_emplace(&painting, result.textures.size());
    if (fresh) {
        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = true};
        options.wrapU = painting.repeats[0] ? graphics::Texture::Wrap::Repeat : graphics::Texture::Wrap::Clamp;
        options.wrapV = painting.repeats[1] ? graphics::Texture::Wrap::Repeat : graphics::Texture::Wrap::Clamp;
        options.colorSpace = colorSpace;
        result.textures.push_back({.image = graphics::TextureImage::prepare(painting.image, options), .options = options, .label = std::format("{} painting {}", document.file, paintings.size() - 1)});
    }

    return place->second;
}

// The graph places its own coordinates, so the transform only leads the coordinates of the mesh to the part of them that the painting covers.
Material3D::TextureTransform GltfMaterialReader3D::placePainting(const GltfProcedurals3D::Painting& painting, const std::string& owner) {
    Material3D::TextureTransform transform;
    transform.scale = {1.0F / painting.size.x, 1.0F / painting.size.y};
    transform.offset = -painting.corner * transform.scale;
    transform.texCoord = placeCoordinates(painting.coordinates, owner);
    return transform;
}

std::optional<std::size_t> GltfMaterialReader3D::readTexture(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral) {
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
    const gltf::GltfImage3D& source = document.images[image];
    std::string label = source.name.empty() ? std::format("{} image {}", document.file, image) : source.name;
    // The sampler decodes the colors of sRGB of a KTX2 image, and the values of a map stay as they are.
    const auto sampling = colorSpace == graphics::Texture::ColorSpace::Srgb ? graphics::TextureImage::Sampling::Decoded : graphics::TextureImage::Sampling::Encoded;
    result.textures.push_back({.image = decodeTexture(source, document.getImageBytes(image), options, label, sampling), .options = options, .label = std::move(label)});
    textures.emplace(key, result.textures.size() - 1);
    return result.textures.size() - 1;
}

// An image that the reader left in its file streams its levels from there, unless it has none past the small ones.
graphics::TextureImage GltfMaterialReader3D::decodeTexture(const gltf::GltfImage3D& image, std::span<const std::uint8_t> bytes, const graphics::Texture::Options& options, const std::string& label, graphics::TextureImage::Sampling sampling) const {
    if (!image.place) {
        return graphics::TextureImage::decode(bytes, options, decoding->device, decoding->decoders, label, sampling);
    }

    const gltf::GltfImage3D::Place& place = *image.place;
    if (std::optional<graphics::TextureImage> streamed = graphics::TextureImage::stream(place.file, place.offset, place.length, options, decoding->device, label, sampling)) {
        return std::move(*streamed);
    }

    return graphics::TextureImage::decode(place.file->readRange(place.offset, place.length), options, decoding->device, decoding->decoders, label, sampling);
}

// A video in a file beside the document streams from the package, and one inside the document plays from a copy of its bytes, since the document goes once the model is read. The name of those bytes keeps the extension that decoders know the container by.
ModelData3D::Video GltfMaterialReader3D::readVideo(std::size_t texture, math::Color neutral) const {
    const gltf::GltfTexture3D& source = document.textures[texture];
    const gltf::GltfVideo3D& video = document.videos[source.video->source];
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
    made.poster = image ? GltfPixels3D::decode(document, *image, decoding->decoders) : graphics::Image(1, 1, neutral);
    return made;
}

// The reader checked that the image exists.
std::size_t GltfMaterialReader3D::findImage(std::size_t texture, const std::string& owner) const {
    const std::optional<std::size_t> image = document.textures[texture].getImage();
    if (!image) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::TextureSource, std::format("The texture {} that the {} reads names no image that Haylen reads. Give the texture a PNG, JPEG, WebP or KTX2 image in the tool that made the file.", texture, owner));
    }

    return *image;
}

Material3D::TextureTransform GltfMaterialReader3D::readTransform(const gltf::GltfMaterial3D::TextureInfo& info, const std::string& owner) {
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

int GltfMaterialReader3D::placeCoordinates(std::uint32_t set, const std::string& owner) {
    if (const auto found = std::ranges::find(coordinates, set); found != coordinates.end()) {
        return static_cast<int>(found - coordinates.begin());
    }

    const std::size_t wanted = std::min<std::size_t>(set, 1);
    const std::size_t place = coordinates[wanted] ? 1 - wanted : wanted;
    if (coordinates[place]) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::TextureCoordinates, std::format("The textures of the {} read the sets {}, {} and {} of texture coordinates, while a mesh of Haylen holds two sets for each material. Bring the textures of the material to two sets in the tool that made the file.", owner, *coordinates[0], *coordinates[1], set));
    }

    coordinates[place] = set;
    return static_cast<int>(place);
}

// The sampler of glTF names the filter of a texture drawn larger, the one of a texture drawn smaller and the blend between its mipmaps, and a sampler without a filter, like a texture without a sampler, filters linearly with mipmaps and repeats, as glTF says.
graphics::Texture::Options GltfMaterialReader3D::readSampling(std::optional<std::size_t> sampler) const {
    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = true};
    options.setWrap(graphics::Texture::Wrap::Repeat);
    if (!sampler) {
        return options;
    }

    const gltf::GltfSampler3D& source = document.samplers[*sampler];
    if (source.magFilter == gltf::GltfSampler3D::Filter::Nearest) {
        options.filter = graphics::Texture::Filter::Nearest;
    }

    const gltf::GltfSampler3D::Filter shrink = source.minFilter.value_or(gltf::GltfSampler3D::Filter::LinearMipmapLinear);
    const bool nearest = shrink == gltf::GltfSampler3D::Filter::Nearest || shrink == gltf::GltfSampler3D::Filter::NearestMipmapNearest || shrink == gltf::GltfSampler3D::Filter::NearestMipmapLinear;
    const bool blended = shrink == gltf::GltfSampler3D::Filter::NearestMipmapLinear || shrink == gltf::GltfSampler3D::Filter::LinearMipmapLinear;
    options.minFilter = nearest ? graphics::Texture::Filter::Nearest : graphics::Texture::Filter::Linear;
    options.mipFilter = blended ? graphics::Texture::Filter::Linear : graphics::Texture::Filter::Nearest;
    options.mipmaps = shrink != gltf::GltfSampler3D::Filter::Nearest && shrink != gltf::GltfSampler3D::Filter::Linear;
    options.wrapU = readWrap(source.wrapS);
    options.wrapV = readWrap(source.wrapT);
    return options;
}

graphics::Texture::Wrap GltfMaterialReader3D::readWrap(gltf::GltfSampler3D::Wrap wrap) noexcept {
    switch (wrap) {
    case gltf::GltfSampler3D::Wrap::ClampToEdge:
        return graphics::Texture::Wrap::Clamp;
    case gltf::GltfSampler3D::Wrap::MirroredRepeat:
        return graphics::Texture::Wrap::Mirror;
    case gltf::GltfSampler3D::Wrap::Repeat:
        return graphics::Texture::Wrap::Repeat;
    }

    return graphics::Texture::Wrap::Repeat;
}

// The colors of glTF are linear, and the colors of a material are sRGB.
math::Color GltfMaterialReader3D::readColor(math::Vec3 linear) noexcept {
    return math::Color::fromLinear({linear.x, linear.y, linear.z, 1.0F});
}

} // namespace haylen::graphics3d
