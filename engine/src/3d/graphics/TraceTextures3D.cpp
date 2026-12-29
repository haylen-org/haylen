#include "3d/graphics/TraceTextures3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

TraceTextures3D::TraceTextures3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept : device(graphics), composer(frames), shaders(packages) {}

bool TraceTextures3D::setSources(std::vector<Source> value) {
    if (std::ranges::equal(value, layers, {}, {}, &Layer::source)) {
        return true;
    }

    if (value.size() > static_cast<std::size_t>(device.getGpu().getCapabilities().maxArrayLayers)) {
        return false;
    }

    layers.clear();
    layers.reserve(value.size());
    for (Source& source : value) {
        layers.push_back({.source = std::move(source)});
    }

    prepareImage();
    ++revision;
    return true;
}

void TraceTextures3D::render() {
    bool changed = false;
    for (std::size_t place = 0; place < layers.size(); ++place) {
        Layer& layer = layers[place];
        device.requestLevels(layer.source.texture, static_cast<float>(side));
        if (holds(layer)) {
            continue;
        }

        // A copy whose pipeline still compiles left the layer as it was, so a later frame copies it.
        const std::size_t leftOut = composer.getPipelineWaits().getLeftOut();
        copy(layer.source, place);
        layer.waits = composer.getPipelineWaits().getLeftOut() > leftOut;
        layer.revision = layer.source.texture.getResource()->getRevision();
        layer.lastWrite = device.getLastWrite(layer.source.texture);
        changed = true;
    }

    revision += changed ? 1U : 0U;
}

bool TraceTextures3D::isCurrent() const noexcept {
    return std::ranges::all_of(layers, [this](const Layer& layer) { return holds(layer); });
}

bool TraceTextures3D::holds(const Layer& layer) const noexcept {
    return !layer.waits && layer.revision == layer.source.texture.getResource()->getRevision() && layer.lastWrite == device.getLastWrite(layer.source.texture);
}

void TraceTextures3D::clear() noexcept {
    layers.clear();
    image = {};
    side = 0;
}

gpu::Device::Image TraceTextures3D::getImage() const {
    return image.isValid() ? image.get() : device.getWhiteTexture(gpu::Device::TextureType::Array).getResource()->getImage();
}

gpu::Device::Sampler TraceTextures3D::getSampler() const {
    return device.getSampler({.filter = graphics::Texture::Filter::Linear});
}

// The side is the power of 2 that holds the largest texture whole, and halves until the array fits its bytes, which the log says once for each size.
void TraceTextures3D::prepareImage() {
    if (layers.empty()) {
        clear();
        return;
    }

    int longest = 1;
    bool wide = false;
    for (const Layer& layer : layers) {
        const graphics::Texture& texture = layer.source.texture;
        longest = std::max({longest, texture.getWidth(), texture.getHeight()});
        wide = wide || std::ranges::find(kWideFormats, texture.getFormat()) != kWideFormats.end();
    }

    const auto most = static_cast<unsigned>(std::min(device.getGpu().getCapabilities().maxTextureSize, kMaxSide));
    const std::size_t pixelBytes = wide ? 8 : 4;
    const auto whole = static_cast<int>(std::bit_ceil(static_cast<unsigned>(longest)));
    side = std::min(whole, static_cast<int>(std::bit_floor(most)));
    while (side > 1 && layers.size() * pixelBytes * static_cast<std::size_t>(side) * static_cast<std::size_t>(side) > kMaxBytes) {
        side /= 2;
    }

    if (side < longest && side != loggedSide) {
        core::Log::info("The path tracing of 3D reads the {} textures of its materials at {} by {} pixels, since they share one texture array of at most {} MB.", layers.size(), side, side, kMaxBytes >> 20U);
        loggedSide = side;
    }

    format = wide ? gpu::Device::PixelFormat::Rgba16Float : gpu::Device::PixelFormat::Rgba8;
    image = device.makeImage({.type = gpu::Device::TextureType::Array, .width = side, .height = side, .layers = static_cast<int>(layers.size()), .mipLevels = 1, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-paths3d-textures"});
}

void TraceTextures3D::copy(const Source& source, std::size_t place) {
    if (!shader) {
        shader = shaders.get(kPackage);
        shader->prepare(device);
    }

    // A layer larger than the texture grows it with the filter of the texture, so pixel art keeps its hard edges, and a smaller one blends its texels.
    const graphics::Texture& texture = source.texture;
    const bool grows = std::max(texture.getWidth(), texture.getHeight()) <= side;
    gpu::Device::Bindings bindings;
    bindings.textures[0] = texture.getResource()->getImage();
    bindings.samplers[0] = device.getSampler({.filter = grows ? texture.getOptions().filter : graphics::Texture::Filter::Linear, .mipmaps = true});

    const bool layered = texture.getType() == gpu::Device::TextureType::Array;
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(composer, *shader, layered ? kLayerProgram : kTextureProgram, format, gpu::Device::ColorMask::All);
    const CopyBlock block = getSettings(source);
    const gpu::Device::ColorAttachment target{.image = image.get(), .layer = static_cast<int>(place), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, target, side, side, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-paths3d-copy");
}

// A texture with mip levels reads the level whose texels are as large as the pixels of the layer, or the largest one that a streamed texture holds, and one without them a grid of lookups, each blending two texels along each side.
TraceTextures3D::CopyBlock TraceTextures3D::getSettings(const Source& source) const noexcept {
    const graphics::Texture& texture = source.texture;
    const float covered = static_cast<float>(std::max(texture.getWidth(), texture.getHeight())) / static_cast<float>(side);
    const bool mipmapped = texture.getMipLevels() > 1;
    const float level = mipmapped ? std::max(std::log2(std::max(covered, 1.0F)) - static_cast<float>(texture.getLoadedLevel()), 0.0F) : 0.0F;
    const float lookups = mipmapped ? 1.0F : std::clamp(std::ceil(covered * 0.5F), 1.0F, kMaxLookups);
    const bool encodes = source.content == Content::Color && !texture.isSampledEncoded();
    return {.settings = {level, lookups, 1.0F / static_cast<float>(side), encodes ? 1.0F : 0.0F}, .source = {static_cast<float>(std::max(source.layer, 0)), 0.0F, 0.0F, 0.0F}};
}

} // namespace haylen::graphics3d
