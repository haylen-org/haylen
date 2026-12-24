#include "3d/graphics/DecalAtlas3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

DecalAtlas3D::DecalAtlas3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int layerSide) : device(graphics), composer(frames), shaders(packages), side(layerSide), levels(std::countr_zero(static_cast<unsigned>(layerSide)) + 1) {}

DecalAtlas3D::Layers DecalAtlas3D::request(const RenderWorld3D::DecalOptions& decal, std::uint64_t frame) {
    return {
        .baseColor = find(decal.baseColorTexture, Content::BaseColor, frame),
        .normal = find(decal.normalTexture, Content::Values, frame),
        .orm = find(decal.ormTexture, Content::Values, frame),
        .emissive = find(decal.emissiveTexture, Content::Color, frame),
    };
}

int DecalAtlas3D::requestCookie(const graphics::Texture& cookie, std::uint64_t frame) {
    return find(cookie, Content::Color, frame);
}

// The layer of a texture waits for a copy when the texture is new to it and when its pixels changed since the last one, while `render` finds what the GPU drew into it, up to the passes of the same frame.
int DecalAtlas3D::find(const graphics::Texture& texture, Content content, std::uint64_t frame) {
    if (!texture.isValid()) {
        return 0;
    }

    const graphics::TextureResource& resource = *texture.getResource();
    const auto found = std::ranges::find_if(layers, [&](const Layer& layer) { return layer.texture == texture && layer.content == content; });
    const bool held = found != layers.end();
    Layer& layer = held ? *found : takeLayer(frame);
    if (!held) {
        layer = {.texture = texture, .content = content, .waits = true};
    }

    if (layer.revision != resource.getRevision()) {
        layer.revision = resource.getRevision();
        layer.waits = true;
    }

    layer.usedFrame = frame;
    device.requestLevels(texture, static_cast<float>(side));
    return static_cast<int>(&layer - layers.data()) + 1;
}

DecalAtlas3D::Layer& DecalAtlas3D::takeLayer(std::uint64_t frame) {
    const auto free = std::ranges::find_if(layers, [](const Layer& layer) { return !layer.texture.isValid(); });
    if (free != layers.end()) {
        return *free;
    }

    if (layers.size() < static_cast<std::size_t>(kMaxLayers)) {
        return layers.emplace_back();
    }

    Layer& oldest = *std::ranges::min_element(layers, {}, &Layer::usedFrame);
    if (oldest.usedFrame == frame) {
        throw std::length_error(std::format("The decals and the cookies of the lights around the cameras of a frame draw more than {} different textures. Share the textures of the decals and the lights, or put several pictures in one image and name the part of each decal with its region.", kMaxLayers));
    }

    return oldest;
}

void DecalAtlas3D::render(std::uint64_t frame) {
    if (renderedFrame == frame) {
        return;
    }

    renderedFrame = frame;
    bool waiting = false;
    for (Layer& layer : layers) {
        layer.waits = layer.waits || (layer.usedFrame == frame && layer.lastWrite != device.getLastWrite(layer.texture));
        waiting = waiting || layer.waits;
    }

    if (!waiting) {
        return;
    }

    prepareImage();
    for (std::size_t place = 0; place < layers.size(); ++place) {
        Layer& layer = layers[place];
        if (layer.waits) {
            copy(layer, place);
            layer.waits = false;
            layer.lastWrite = device.getLastWrite(layer.texture);
        }
    }
}

void DecalAtlas3D::endFrame(std::uint64_t frame) {
    for (Layer& layer : layers) {
        if (layer.texture.isValid() && layer.usedFrame + kKeptFrames < frame) {
            layer = {};
        }
    }

    const bool kept = std::ranges::any_of(layers, [](const Layer& layer) { return layer.texture.isValid(); });
    if (!kept) {
        layers.clear();
        image = {};
        imageLayers = 0;
    }
}

void DecalAtlas3D::forgetCopies() noexcept {
    for (Layer& layer : layers) {
        layer.waits = layer.texture.isValid();
    }
}

// An array that grows copies the texture of every layer again, since its images hold nothing yet.
void DecalAtlas3D::prepareImage() {
    if (layers.size() <= imageLayers) {
        return;
    }

    imageLayers = std::min(std::bit_ceil(std::max(layers.size(), static_cast<std::size_t>(kFirstLayers))), static_cast<std::size_t>(kMaxLayers));
    image = device.makeImage({.type = gpu::Device::TextureType::Array, .width = side, .height = side, .layers = static_cast<int>(imageLayers), .mipLevels = levels, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-decals3d"});
    for (Layer& layer : layers) {
        layer.waits = layer.texture.isValid();
    }
}

void DecalAtlas3D::copy(const Layer& layer, std::size_t place) {
    if (!shader) {
        shader = shaders.get("decals3d");
        shader->prepare(device);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[0] = layer.texture.getResource()->getImage();
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, 0, kProgram, kFormat, gpu::Device::ColorMask::All);
    for (int level = 0; level < levels; ++level) {
        const int levelSide = side >> level;

        // A level larger than the texture grows it with the filter of the texture, so pixel art keeps its hard edges, and a smaller one blends its texels.
        const bool grows = std::max(layer.texture.getWidth(), layer.texture.getHeight()) <= levelSide;
        bindings.samplers[0] = device.getSampler({.filter = grows ? layer.texture.getOptions().filter : graphics::Texture::Filter::Linear, .mipmaps = true});
        const CopyBlock block = getSettings(layer, levelSide);
        const gpu::Device::ColorAttachment target{.image = image.get(), .mipLevel = level, .layer = static_cast<int>(place), .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(device, composer, target, levelSide, levelSide, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-decals3d-copy");
    }
}

// A texture with mip levels reads the level whose texels are as large as the pixels of the layer, or the largest one that a streamed texture holds, and one without them a grid of lookups, each blending two texels along each side.
DecalAtlas3D::CopyBlock DecalAtlas3D::getSettings(const Layer& layer, int levelSide) const noexcept {
    const graphics::Texture& texture = layer.texture;
    const float covered = static_cast<float>(std::max(texture.getWidth(), texture.getHeight())) / static_cast<float>(levelSide);
    const bool mipmapped = texture.getMipLevels() > 1;
    const float level = mipmapped ? std::max(std::log2(std::max(covered, 1.0F)) - static_cast<float>(texture.getLoadedLevel()), 0.0F) : 0.0F;
    const float lookups = mipmapped ? 1.0F : std::clamp(std::ceil(covered * 0.5F), 1.0F, kMaxLookups);

    float content = 0.0F;
    if (layer.content == Content::BaseColor) {
        content = texture.isSampledEncoded() ? 1.0F : 2.0F;
    } else if (layer.content == Content::Color) {
        content = texture.isSampledEncoded() ? 4.0F : 3.0F;
    }

    return {.settings = {level, lookups, 1.0F / static_cast<float>(levelSide), content}};
}

} // namespace haylen::graphics3d
