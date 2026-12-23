#include "3d/graphics/CloudVolumes3D.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

CloudVolumes3D::CloudVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) : device(graphics), composer(frames), shaders(packages) {}

const lighting3d::Environment3D::CloudLayer* CloudVolumes3D::findVolume(const lighting3d::Environment3D::Options& options) noexcept {
    const auto found = std::ranges::find_if(options.clouds, [](const std::optional<CloudLayers3D::Layer>& layer) { return layer && layer->isVisible() && layer->isVolume(); });
    return found != options.clouds.end() ? &**found : nullptr;
}

void CloudVolumes3D::request(std::uint64_t frame) noexcept {
    usedFrame = frame;
}

void CloudVolumes3D::draw() {
    if (usedFrame == 0) {
        return;
    }

    if (!billows.isValid()) {
        billows = makeNoise(kBillowsSide, kBillowsLevels, "haylen-cloudvolumes3d-billows");
        wisps = makeNoise(kWispsSide, kWispsLevels, "haylen-cloudvolumes3d-wisps");
        noiseWaits = true;
    }

    if (noiseWaits) {
        drawNoise(billows.get(), kBillowsSide, Program::Billows);
        drawNoise(wisps.get(), kWispsSide, Program::Wisps);
        noiseWaits = false;
    }
}

void CloudVolumes3D::march(Images& images, const Frame& frame) {
    prepareImages(images, frame);
    const CloudLayers3D::Layer& layer = *findVolume(frame.options);
    const std::size_t place = frame.block.color[0][3] > 0.0F ? 0 : 1;
    constexpr auto kScale = static_cast<float>(kPixels);
    const MarchBlock block{
        .eyes = makeEyes(frame),
        .place = {frame.place[0] * kScale, frame.place[1] * kScale, frame.place[2], frame.place[3]},
        .pixels = {kScale, frame.farDepth, 0.0F, 0.0F},
        .volume = {layer.thickness, layer.erosion, static_cast<float>(place), CloudLayers3D::kClouds},
        .steps = {kSteps, kLightSteps, frame.horizon, static_cast<float>(AirTables3D::kSkyRows)},
    };

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[1] = frame.sky.table;
    bindings.samplers[1] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat});
    frame.layers.bind(bindings, frame.sky);
    bindings.textures[kNoiseTextures] = billows.get();
    bindings.textures[kNoiseTextures + 1] = wisps.get();
    bindings.samplers[kNoiseTextures] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat, .mipmaps = true});

    const std::array<gpu::Device::ColorAttachment, 2> colors{{
        {.image = images.clouds.get(), .load = gpu::Device::Load::DontCare},
        {.image = images.meters.get(), .load = gpu::Device::Load::DontCare},
    }};
    composer.beginPass({.colors = colors, .label = "haylen-cloudvolumes3d-pass", .views = images.views});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(images.width), static_cast<float>(images.height)};
    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    beginDraw(getMarchPipeline(images.views), bindings);
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&frame.block, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

void CloudVolumes3D::lay(const Images& images, const Frame& frame, const Target& target) {
    constexpr float kScale = 1.0F / static_cast<float>(kPixels);
    const LayBlock block{
        .eyes = makeEyes(frame),
        .place = frame.place,
        .texels = {kScale, kScale, static_cast<float>(images.width), static_cast<float>(images.height)},
        .settings = {target.light, target.compresses ? 1.0F : 0.0F, frame.farDepth, target.unsignedLight ? 1.0F : 0.0F},
    };

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = nearest;
    bindings.textures[1] = images.clouds.get();
    bindings.samplers[1] = nearest;
    bindings.textures[2] = images.meters.get();
    beginDraw(getLayPipeline(target, images.views), bindings);
    gpu::Device& gpu = device.getGpu();
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
}

void CloudVolumes3D::endFrame(std::uint64_t frame) noexcept {
    if (usedFrame != 0 && usedFrame + CloudLayers3D::kKeptFrames < frame) {
        billows = {};
        wisps = {};
        usedFrame = 0;
    }
}

void CloudVolumes3D::refill() noexcept {
    noiseWaits = billows.isValid();
}

graphics::GpuObject<gpu::Device::Image> CloudVolumes3D::makeNoise(int side, int levels, std::string_view label) {
    return device.makeImage({.type = gpu::Device::TextureType::Volume, .width = side, .height = side, .layers = side, .mipLevels = levels, .format = kNoiseFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = label}, false);
}

void CloudVolumes3D::drawNoise(gpu::Device::Image image, int side, Program program) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getNoisePipeline(program);
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(side), static_cast<float>(side)};
    for (int slice = 0; slice < side; ++slice) {
        const gpu::Device::ColorAttachment color{.image = image, .layer = slice, .load = gpu::Device::Load::DontCare};
        composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cloudvolumes3d-noise-pass"});
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);
        beginDraw(pipeline, {});
        const std::array<float, 4> place{(static_cast<float>(slice) + 0.5F) / static_cast<float>(side), 0.0F, 0.0F, 0.0F};
        gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(place)));
        gpu.draw(0, 3, 1);
        composer.endPass();
    }
    gpu.generateMipmaps(image);
}

void CloudVolumes3D::prepareImages(Images& images, const Frame& frame) {
    const int width = (frame.width + kPixels - 1) / kPixels;
    const int height = (frame.height + kPixels - 1) / kPixels;
    const int views = static_cast<int>(frame.eyes.size());
    if (images.clouds.isValid() && images.width == width && images.height == height && images.views == views) {
        return;
    }

    images = {.width = width, .height = height, .views = views};
    gpu::Device::ImageDesc made{.type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat, .width = width, .height = height, .layers = views, .format = kCloudsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-cloudvolumes3d"};
    images.clouds = device.makeImage(made);
    made.format = kMetersFormat;
    made.label = "haylen-cloudvolumes3d-meters";
    images.meters = device.makeImage(made);
}

CloudVolumes3D::EyesBlock CloudVolumes3D::makeEyes(const Frame& frame) noexcept {
    EyesBlock block;
    for (std::size_t index = 0; index < block.toWorld.size(); ++index) {
        const Eye& eye = frame.eyes[std::min(index, frame.eyes.size() - 1)];
        std::ranges::copy(eye.toWorld.values, block.toWorld[index].begin());
        block.forward[index] = {eye.forward.x, eye.forward.y, eye.forward.z, eye.pixel * static_cast<float>(kPixels)};
        block.size[index] = eye.reconstruction.size;
        block.offsets[index] = eye.reconstruction.offsets;
        block.depth[index] = eye.reconstruction.depth;
    }
    return block;
}

gpu::Device::Pipeline CloudVolumes3D::getNoisePipeline(Program program) {
    const auto key = static_cast<std::uint64_t>(program);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kNoiseFormat};
    const graphics::Shader::Program& made = shader->getProgram(device, kPrograms[static_cast<std::size_t>(program)]);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = "haylen-cloudvolumes3d-noise"}));
}

gpu::Device::Pipeline CloudVolumes3D::getMarchPipeline(int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(Program::March) | (static_cast<std::uint64_t>(views) << 8U);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); found.isValid()) {
        return found;
    }

    const std::array<gpu::Device::ColorTarget, 2> colors{{{.format = kCloudsFormat}, {.format = kMetersFormat}}};
    const std::string name = ScreenPass3D::getVariant(*shader, kPrograms[static_cast<std::size_t>(Program::March)], {}, views);
    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = colors, .label = "haylen-cloudvolumes3d-march"}));
}

// The triangle lies in the pass of the view, whose depth it neither tests nor writes, since it reads the depth of each pixel itself.
gpu::Device::Pipeline CloudVolumes3D::getLayPipeline(const Target& target, int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(Program::Lay) | (static_cast<std::uint64_t>(views) << 8U) | (static_cast<std::uint64_t>(target.samples) << 16U) | (static_cast<std::uint64_t>(target.format) << 24U) | (static_cast<std::uint64_t>(target.depthFormat) << 32U);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = target.format};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    const gpu::Device::DepthStencil depthStencil{.format = target.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
    const std::string name = ScreenPass3D::getVariant(*shader, kPrograms[static_cast<std::size_t>(Program::Lay)], {}, views);
    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = target.samples, .label = "haylen-cloudvolumes3d-lay"}));
}

const graphics::Shader& CloudVolumes3D::getShader() {
    if (shader == nullptr) {
        shader = &shaders.get("cloudvolumes3d");
        shader->prepareWithout(device, kStereo);
    }
    return *shader;
}

// The images of a view are never turned, so the turn of the vertex stage is the identity.
void CloudVolumes3D::beginDraw(gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings) {
    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
}

} // namespace haylen::graphics3d
