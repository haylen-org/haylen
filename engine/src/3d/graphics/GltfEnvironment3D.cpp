#include "3d/graphics/GltfEnvironment3D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The lower levels of the reflection of the file are left out, since the renderer filters the sharp level by roughness with its own filter.
std::optional<ModelData3D::Environment> GltfEnvironment3D::read(const gltf::Document& document, const graphics::ImageDecoders& decoders, std::vector<ModelData3D::Texture>& textures) {
    const std::optional<std::size_t> found = findLight(document);
    if (!found) {
        return std::nullopt;
    }

    const gltf::ImageLight& light = document.imageLights[*found];
    ModelData3D::Environment environment;
    environment.intensity = light.intensity;
    environment.rotation = light.rotation.getNormalized();
    environment.resolution = std::clamp(light.specularImageSize, lighting3d::Environment3D::kMinResolution, lighting3d::Environment3D::kMaxResolution);
    for (std::size_t index = 0; index < environment.harmonics.size(); ++index) {
        environment.harmonics[index] = light.irradianceCoefficients[index] / kCosineLobes[index];
    }

    environment.faces = readFaces(document, decoders, light.specularImages.front(), light.specularImageSize, textures);
    return environment;
}

std::array<std::size_t, 6> GltfEnvironment3D::readFaces(const gltf::Document& document, const graphics::ImageDecoders& decoders, const std::array<std::size_t, 6>& images, int side, std::vector<ModelData3D::Texture>& textures) {
    std::array<std::size_t, 6> faces{};
    for (std::size_t face = 0; face < faces.size(); ++face) {
        faces[face] = textures.size();
        textures.push_back(readFace(document, decoders, images[face], side));
    }

    return faces;
}

std::optional<std::size_t> GltfEnvironment3D::findLight(const gltf::Document& document) {
    if (document.scenes.empty()) {
        return std::nullopt;
    }

    return document.scenes[document.scene.value_or(0)].imageLight;
}

// A face of a PNG with alpha holds light of high dynamic range as RGBD, its color in the curve of sRGB divided by its alpha, while a face without alpha, whose alpha is whole, holds its colors as they are.
std::vector<float> GltfEnvironment3D::readFaceLight(const gltf::Document& document, const graphics::ImageDecoders& decoders, std::size_t image, int side) {
    const graphics::Image decoded = document.decodeImage(image, graphics::Image::kMaxSide, decoders);
    if (decoded.getWidth() != side || decoded.getHeight() != side) {
        throw gltf::ReadError(gltf::ReadError::Problem::InvalidImage, std::format("The image {} of the glTF file \"{}\" is a face of an image-based light whose faces are squares of {} pixels, but it is {} by {} pixels. Make the faces of the light in the tool that made the file again.", image, document.file, side, decoded.getWidth(), decoded.getHeight()));
    }

    std::array<float, 256> linear{};
    for (std::size_t value = 0; value < linear.size(); ++value) {
        linear[value] = math::Color{static_cast<float>(value) / 255.0F, 0.0F, 0.0F, 1.0F}.getLinear().r;
    }

    const std::span<const std::uint8_t> pixels = decoded.getPixels();
    std::vector<float> light(pixels.size());
    for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
        const float divisor = static_cast<float>(pixels[pixel + 3]) / 255.0F;
        const float scale = divisor > 0.0F ? 1.0F / divisor : 0.0F;
        light[pixel] = linear[pixels[pixel]] * scale;
        light[pixel + 1] = linear[pixels[pixel + 1]] * scale;
        light[pixel + 2] = linear[pixels[pixel + 2]] * scale;
        light[pixel + 3] = 1.0F;
    }

    return light;
}

ModelData3D::Texture GltfEnvironment3D::readFace(const gltf::Document& document, const graphics::ImageDecoders& decoders, std::size_t image, int side) {
    std::vector<float> light = readFaceLight(document, decoders, image, side);
    const graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear};
    const std::string label = std::format("image {} of {}", image, document.file);
    return {.image = graphics::TextureImage::fromLight(side, side, std::move(light), options), .options = options, .label = label};
}

} // namespace haylen::graphics3d
