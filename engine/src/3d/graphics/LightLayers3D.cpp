#include "3d/graphics/LightLayers3D.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

LightLayers3D::LightLayers3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int layerWidth, int layerHeight) noexcept : device(graphics), composer(frames), shaders(packages), width(layerWidth), height(layerHeight) {}

// An image that another one replaces before its layers were copied held nothing yet, so the image before it stays the one to copy from.
void LightLayers3D::prepare(int pages) {
    const int shadowLayers = shadows ? kShadowLayers : 0;
    const int kept = pages == 0 ? 0 : std::max(pages, current.pages);
    if (current.shadows == shadowLayers && current.pages == kept) {
        return;
    }

    if (!previous.texture.isValid()) {
        previous = std::move(current);
    }

    current = {.shadows = shadowLayers, .pages = kept};
    if (shadowLayers + kept == 0) {
        previous = {};
        return;
    }

    current.texture = device.createAttachment({.type = gpu::Device::TextureType::Array, .width = width, .height = height, .layers = shadowLayers + kept, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-light-layers3d"}, "3D shadow moments, transmittance and reflection probes");
}

void LightLayers3D::render() {
    if (!previous.texture.isValid()) {
        return;
    }

    for (int layer = 0; layer < std::min(previous.shadows, current.shadows); ++layer) {
        copy(layer, layer);
    }

    for (int page = 0; page < std::min(previous.pages, current.pages); ++page) {
        copy(previous.shadows + page, current.shadows + page);
    }

    previous = {};
}

void LightLayers3D::releaseShadows() noexcept {
    shadows = false;
    if (current.pages == 0) {
        current = {};
        previous = {};
    }
}

void LightLayers3D::forget() noexcept {
    previous = {};
}

gpu::Device::Image LightLayers3D::getImage() const {
    const graphics::Texture& texture = current.texture.isValid() ? current.texture : device.getWhiteTexture(gpu::Device::TextureType::Array);
    return texture.getResource()->getImage();
}

void LightLayers3D::copy(int from, int into) {
    if (!shader) {
        shader = shaders.get("probe3d");
    }

    gpu::Device::Bindings bindings;
    bindings.textures[0] = previous.texture.getResource()->getImage();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(composer, *shader, kProgram, kFormat, gpu::Device::ColorMask::All);
    const std::array<float, 4> settings{static_cast<float>(from), 0.0F, 0.0F, 0.0F};
    const gpu::Device::ColorAttachment target{.image = current.texture.getResource()->getImage(), .layer = into, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, target, width, height, pipeline, bindings, std::as_bytes(std::span(settings)), "haylen-light-layers3d-copy");
}

} // namespace haylen::graphics3d
