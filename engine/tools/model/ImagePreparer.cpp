#include "model/ImagePreparer.hpp"

#include <array>
#include <format>
#include <utility>

#include "3d/procedural/TextureGraphParser3D.hpp"

namespace haylen::tools::model {

void ImagePreparer::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("ModelImagePreparation");
    type.field<&Options::textureQuality>("textureQuality", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}, .hint = "The quality of the encoding of the images, from 0 for the smallest file or the fastest search to 1 for the closest image."});
    type.field<&Options::textureMaxSize>("textureMaxSize", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 1.0, .max = graphics::Image::kMaxSide, .step = 1.0}, .unit = "pixels", .hint = "The longest side of each image, which a larger image halves to fit."});
    type.defaults();
}

std::vector<ImagePreparer::Image> ImagePreparer::prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Options& options) {
    ImagePreparer preparer(repacker, document);
    preparer.findUses();
    std::vector<Image> images;
    std::set<std::size_t> encoded;
    for (const auto& [index, uses] : preparer.uses) {
        const gltf::GltfImage3D& source = document.images[index];
        if (source.storage == gltf::GltfBuffer3D::Storage::File) {
            continue;
        }

        if (source.mimeType == "image/ktx2") {
            images.push_back({.image = index, .width = 0, .height = 0, .encoding = {}, .kept = "it is a KTX2 texture already"});
            continue;
        }

        if (uses.pixels) {
            images.push_back({.image = index, .width = 0, .height = 0, .encoding = {}, .kept = "the engine reads its pixels for a layer of a material, a light, a procedural graph or the start of a video"});
            continue;
        }

        const TextureEncoder::Options encoding{
            .quality = options.textureQuality,
            .mipmaps = true,
            .maxSize = options.textureMaxSize,
            .normalMap = uses.directions && !uses.colors && !uses.values,
            .colorSpace = uses.colors ? TextureEncoder::ColorSpace::Srgb : TextureEncoder::ColorSpace::Linear,
        };
        TextureEncoder::Result texture = TextureEncoder::encode(document.getImageBytes(index), options.formats, encoding, graphics::Image::kMaxSide, std::format("image {} of {}", index, document.file));
        images.push_back({.image = index, .width = texture.width, .height = texture.height, .encoding = std::move(texture.encoding), .kept = {}});
        repacker.replaceImage(index, std::move(texture.file), "image/ktx2");
        encoded.insert(index);
    }

    if (!encoded.empty()) {
        preparer.nameTextures(encoded);
    }

    return images;
}

// The maps of the layers of a material, the lightmaps, the reflection probes and the image-based lights reach the GPU through their pixels, a procedural graph paints from the pixels of the images it reads, a video starts from the pixels of the image of its texture, and the other maps of a surface reach the GPU as the textures they are.
void ImagePreparer::findUses() {
    for (const gltf::GltfMaterial3D& material : document.materials) {
        addUse(material.baseColorTexture, &Uses::colors);
        addUse(material.emissiveTexture, &Uses::colors);
        addUse(material.metallicRoughnessTexture, &Uses::values);
        addUse(material.occlusionTexture, &Uses::values);
        addUse(material.normalTexture, &Uses::directions);
        if (material.impostor) {
            addUse(material.impostor->normalDepthTexture, &Uses::values);
        }
        if (material.lightMap) {
            addUse(material.lightMap->texture, &Uses::pixels);
            addUse(material.lightMap->directionTexture, &Uses::pixels);
            addUse(material.lightMap->shadowMaskTexture, &Uses::pixels);
        }

        if (material.clearcoat) {
            addUse(material.clearcoat->texture, &Uses::pixels);
            addUse(material.clearcoat->roughnessTexture, &Uses::pixels);
            addUse(material.clearcoat->normalTexture, &Uses::pixels);
        }

        if (material.specular) {
            addUse(material.specular->texture, &Uses::pixels);
            addUse(material.specular->colorTexture, &Uses::pixels);
        }

        if (material.sheen) {
            addUse(material.sheen->colorTexture, &Uses::pixels);
            addUse(material.sheen->roughnessTexture, &Uses::pixels);
        }

        if (material.iridescence) {
            addUse(material.iridescence->texture, &Uses::pixels);
            addUse(material.iridescence->thicknessTexture, &Uses::pixels);
        }

        if (material.anisotropy) {
            addUse(material.anisotropy->texture, &Uses::pixels);
        }

        if (material.diffuseTransmission) {
            addUse(material.diffuseTransmission->texture, &Uses::pixels);
            addUse(material.diffuseTransmission->colorTexture, &Uses::pixels);
        }

        if (material.scatter) {
            addUse(material.scatter->strengthTexture, &Uses::pixels);
            addUse(material.scatter->multiscatterColorTexture, &Uses::pixels);
        }

        if (material.retroreflection) {
            addUse(material.retroreflection->texture, &Uses::pixels);
        }

        if (material.transmission) {
            addUse(material.transmission->texture, &Uses::pixels);
        }

        if (material.volume) {
            addUse(material.volume->thicknessTexture, &Uses::pixels);
        }
    }

    for (const gltf::GltfImageLight3D& light : document.imageLights) {
        for (const std::array<std::size_t, 6>& level : light.specularImages) {
            for (const std::size_t image : level) {
                uses[image].pixels = true;
            }
        }
    }

    for (const gltf::GltfNode3D& node : document.nodes) {
        if (!node.reflectionProbe) {
            continue;
        }

        for (const std::size_t image : node.reflectionProbe->faces) {
            uses[image].pixels = true;
        }
    }

    const core::Json* procedurals = document.extensions.is_object() && document.extensions.contains("KHR_texture_procedurals") ? &document.extensions["KHR_texture_procedurals"] : nullptr;
    if (procedurals == nullptr) {
        return;
    }

    for (const std::size_t texture : procedural3d::TextureGraphParser3D::findTextures(*procedurals)) {
        const std::optional<std::size_t> image = texture < document.textures.size() ? findImage(repacker.getJson()["textures"][texture]) : std::nullopt;
        if (image) {
            uses[*image].pixels = true;
        }
    }
}

void ImagePreparer::addUse(const std::optional<gltf::GltfMaterial3D::TextureInfo>& map, bool Uses::* use) {
    if (!map) {
        return;
    }

    const std::optional<std::size_t> image = findImage(repacker.getJson()["textures"][map->index]);
    if (image) {
        uses[*image].*(document.textures[map->index].video ? &Uses::pixels : use) = true;
    }
}

// A texture that shows an encoded image names it as its KTX2 image alone, and a texture that shows another image loses an encoded one as its fallback, which only a PNG, JPEG or WebP image can be.
void ImagePreparer::nameTextures(const std::set<std::size_t>& encoded) {
    core::Json& json = repacker.getJson();
    const std::set<std::size_t> before = findNamed();
    bool webp = false;
    for (core::Json& texture : json["textures"]) {
        const std::optional<std::size_t> image = findImage(texture);
        if (image && encoded.contains(*image)) {
            texture.erase("source");
            if (texture.contains("extensions")) {
                texture["extensions"].erase("EXT_texture_webp");
            }

            texture["extensions"]["KHR_texture_basisu"] = {{"source", *image}};
            continue;
        }

        if (texture.contains("source") && encoded.contains(texture["source"].get<std::size_t>())) {
            texture.erase("source");
        }

        if (texture.contains("extensions") && texture["extensions"].contains("EXT_texture_webp")) {
            const bool lost = encoded.contains(texture["extensions"]["EXT_texture_webp"]["source"].get<std::size_t>());
            if (lost) {
                texture["extensions"].erase("EXT_texture_webp");
            }

            webp = webp || !lost;
        }
    }

    GltfRepacker::markExtension(json, "KHR_texture_basisu", true);
    if (!webp) {
        GltfRepacker::unmarkExtension(json, "EXT_texture_webp");
    }

    // The fallbacks that no texture names any longer would only make the file larger, unless a light reads them.
    const std::set<std::size_t> after = findNamed();
    std::set<std::size_t> dropped;
    for (const std::size_t image : before) {
        if (!after.contains(image) && !uses.contains(image)) {
            dropped.insert(image);
        }
    }
    repacker.dropImages(dropped);
}

std::set<std::size_t> ImagePreparer::findNamed() const {
    std::set<std::size_t> named;
    for (const core::Json& texture : repacker.getJson()["textures"]) {
        if (texture.contains("source")) {
            named.insert(texture["source"].get<std::size_t>());
        }

        for (const char* extension : {"KHR_texture_basisu", "EXT_texture_webp"}) {
            if (texture.contains("extensions") && texture["extensions"].contains(extension)) {
                named.insert(texture["extensions"][extension]["source"].get<std::size_t>());
            }
        }
    }

    return named;
}

std::optional<std::size_t> ImagePreparer::findImage(const core::Json& texture) {
    for (const char* extension : {"KHR_texture_basisu", "EXT_texture_webp"}) {
        if (texture.contains("extensions") && texture["extensions"].contains(extension)) {
            return texture["extensions"][extension]["source"].get<std::size_t>();
        }
    }

    if (texture.contains("source")) {
        return texture["source"].get<std::size_t>();
    }

    return std::nullopt;
}

} // namespace haylen::tools::model
