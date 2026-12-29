#include "3d/graphics/CloudVolumes3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

CloudVolumes3D::CloudVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) : device(graphics), composer(frames), shaders(packages) {}

std::size_t CloudVolumes3D::findVolume(const lighting3d::Environment3D::Options& options) noexcept {
    const auto found = std::ranges::find_if(options.clouds, [](const std::optional<Layer>& layer) { return layer && layer->isVisible() && layer->isVolume(); });
    return static_cast<std::size_t>(found - options.clouds.begin());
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
        const std::size_t leftOut = composer.getPipelineWaits().getLeftOut();
        drawNoise(billows.get(), kBillowsSide, Program::Billows);
        drawNoise(wisps.get(), kWispsSide, Program::Wisps);
        noiseWaits = composer.getPipelineWaits().getLeftOut() > leftOut;
    }
}

CloudVolumes3D::Result CloudVolumes3D::march(Images& images, const Frame& frame) {
    const bool kept = prepareImages(images, frame);
    const std::size_t place = findVolume(frame.options);
    const Layer& layer = *frame.options.clouds[place];
    const CloudLayers3D::Block block = CloudLayers3D::makeBlock(frame.options, frame.sight, frame.sky.scale, CloudLayers3D::Share::Behind);
    const bool same = kept && frame.still && images.detail == frame.detail && images.layer == layer && images.block == block;
    images.stillFrames = same ? images.stillFrames + 1 : 0;
    if (images.stillFrames > kGathered) {
        return {};
    }

    // The clouds stand still in their layer, so an eye passes by them as it moves and as the wind moves the layer.
    const bool follows = kept && !hasJumped(images, layer, frame.sight, place);
    const math::DVec3& now = frame.sight.clouds[place];
    const math::DVec3& before = images.sight.clouds[place];
    std::array<float, 4> passed{};
    if (follows) {
        passed = {static_cast<float>(now.x - before.x), static_cast<float>(before.y - now.y), static_cast<float>(now.z - before.z), 0.0F};
    }

    images.detail = frame.detail;
    images.layer = layer;
    images.block = block;
    images.sight = frame.sight;
    images.current ^= 1U;
    if (follows) {
        const std::array<float, 2>& first = kSquare[images.frames % kSquare.size()];
        const std::uint64_t round = images.frames / kSquare.size();
        const Pattern pattern{.stride = 2.0F, .x = first[0], .y = first[1], .dither = static_cast<float>(round % kGathered) * 0.618034F};

        // Each texel of a view that holds still keeps the mean of its marches, the first of which it holds already.
        const std::uint64_t marches = images.stillFrames == 0 ? 0 : (images.stillFrames - 1) / kSquare.size() + 2;
        passed[3] = same ? 1.0F / static_cast<float>(marches) : kFresh;
        drawMarch(images.marched, (images.width + 1) / 2, (images.height + 1) / 2, images, frame, pattern);
        drawGather(images, frame, pattern, passed, same);
        ++images.frames;
    } else {
        images.frames = 0;
        drawMarch(images.gathered[images.current], images.width, images.height, images, frame, {});
    }

    images.drawn = true;
    const bool moves = follows && !same && frame.motion.isValid();
    if (moves) {
        drawMotion(images, frame, passed);
    }
    return {.settling = !frame.drifts, .passes = (follows ? 2U : 1U) + (moves ? 1U : 0U)};
}

void CloudVolumes3D::lay(const Images& images, const Frame& frame, const Target& target) {
    const LayBlock block{
        .eyes = makeEyes(frame),
        .place = frame.place,
        .size = {static_cast<float>(images.width), static_cast<float>(images.height), static_cast<float>(frame.detail.pixels), 0.0F},
        .settings = {target.light, target.compresses ? 1.0F : 0.0F, frame.farDepth, target.unsignedLight ? 1.0F : 0.0F},
        .positions = makePositions(frame),
        .facing = makeFacing(frame),
    };

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const Picture& picture = images.gathered[images.current];
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = nearest;
    bindings.textures[1] = picture.clouds.get();
    bindings.samplers[1] = nearest;
    bindings.textures[2] = picture.meters.get();
    bindFog(bindings, target);
    if (beginDraw(getViewPipeline(Program::Lay, target, images.views), bindings)) {
        drawTriangle(block);
    }

    if (CloudLayers3D::isVeiled(frame.options, frame.sight)) {
        drawVeil(frame, target, images.views);
    }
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
        if (beginDraw(pipeline, {})) {
            drawTriangle(std::array<float, 4>{(static_cast<float>(slice) + 0.5F) / static_cast<float>(side), 0.0F, 0.0F, 0.0F});
        }

        composer.endPass();
    }
    gpu.generateMipmaps(image);
}

bool CloudVolumes3D::prepareImages(Images& images, const Frame& frame) {
    const int width = (frame.width + frame.detail.pixels - 1) / frame.detail.pixels;
    const int height = (frame.height + frame.detail.pixels - 1) / frame.detail.pixels;
    const int views = static_cast<int>(frame.eyes.size());
    if (images.drawn && images.width == width && images.height == height && images.views == views) {
        return frame.continues;
    }

    images = {.width = width, .height = height, .views = views};
    images.marched = makePicture((width + 1) / 2, (height + 1) / 2, views, "haylen-cloudvolumes3d-marched");
    for (Picture& picture : images.gathered) {
        picture = makePicture(width, height, views, "haylen-cloudvolumes3d-gathered");
    }
    return false;
}

CloudVolumes3D::Picture CloudVolumes3D::makePicture(int width, int height, int views, std::string_view label) {
    gpu::Device::ImageDesc made{.type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat, .width = width, .height = height, .layers = views, .format = kCloudsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = label};
    Picture picture{.clouds = device.makeImage(made)};
    made.format = kMetersFormat;
    picture.meters = device.makeImage(made);
    return picture;
}

// The range of the texels around keeps the clouds of a frame that the numbers of a layer change little in, while a layer that changed at once, a sky that jumped and a wind or a time that carried the clouds far start over.
bool CloudVolumes3D::hasJumped(const Images& images, const Layer& layer, const SkySight3D& sight, std::size_t place) noexcept {
    // clang-format off
    const auto isApart = [](float before, float now) {
        return std::abs(now - before) > SkyBodies3D::kJumpShare * std::max(std::abs(before), std::abs(now));
    };
    // clang-format on
    const Layer& last = images.layer;
    const bool changed = isApart(last.coverage, layer.coverage) || isApart(last.density, layer.density) || isApart(last.size, layer.size) || isApart(last.thickness, layer.thickness) || last.color != layer.color;
    const math::DVec3 step = sight.clouds[place] - images.sight.clouds[place];
    return changed || sight.hasJumpedFrom(images.sight) || step.getLength() > kFarthestPass * static_cast<double>(layer.size);
}

void CloudVolumes3D::drawMarch(const Picture& picture, int width, int height, const Images& images, const Frame& frame, const Pattern& pattern) {
    const auto scale = static_cast<float>(frame.detail.pixels);
    const MarchBlock block{
        .eyes = makeEyes(frame),
        .place = {frame.place[0] * scale, frame.place[1] * scale, frame.place[2], frame.place[3]},
        .texel = {pattern.stride, pattern.x, pattern.y, pattern.dither},
        .depth = {frame.farDepth, scale, std::floor(static_cast<float>(frame.corner[0]) / scale), std::floor(static_cast<float>(frame.corner[1]) / scale)},
        .volume = {images.layer.thickness, images.layer.erosion, images.block.eye[1] - 1.0F, CloudLayers3D::kClouds},
        .steps = {static_cast<float>(frame.detail.steps), static_cast<float>(frame.detail.lightSteps), frame.horizon, static_cast<float>(AirTables3D::kSkyRows)},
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
    beginPicture(picture, width, height, images.views, "haylen-cloudvolumes3d-march-pass");
    if (beginDraw(getPicturePipeline(Program::March, images.views), bindings)) {
        device.getGpu().applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&images.block, 1)));
        drawTriangle(block);
    }

    composer.endPass();
}

void CloudVolumes3D::drawGather(const Images& images, const Frame& frame, const Pattern& pattern, const std::array<float, 4>& passed, bool keeps) {
    const auto scale = static_cast<float>(frame.detail.pixels);
    const GatherBlock block{
        .eyes = makeEyes(frame),
        .toPrevious = makePrevious(frame),
        .place = {frame.place[0] * scale, frame.place[1] * scale, frame.place[2], frame.place[3]},
        .passed = passed,
        .settings = {pattern.x, pattern.y, frame.farDepth, keeps ? 1.0F : 0.0F},
        .sizes = {static_cast<float>(images.width), static_cast<float>(images.height), scale, 0.0F},
    };

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const Picture& kept = images.gathered[images.current ^ 1U];
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = nearest;
    bindings.textures[1] = images.marched.clouds.get();
    bindings.samplers[1] = nearest;
    bindings.textures[2] = images.marched.meters.get();
    bindings.textures[3] = kept.clouds.get();
    bindings.samplers[3] = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    bindings.textures[4] = kept.meters.get();
    beginPicture(images.gathered[images.current], images.width, images.height, images.views, "haylen-cloudvolumes3d-gather-pass");
    if (beginDraw(getPicturePipeline(Program::Gather, images.views), bindings)) {
        drawTriangle(block);
    }

    composer.endPass();
}

void CloudVolumes3D::drawMotion(const Images& images, const Frame& frame, const std::array<float, 4>& passed) {
    const MotionBlock block{
        .eyes = makeEyes(frame),
        .toPrevious = makePrevious(frame),
        .place = frame.place,
        .passed = {passed[0], passed[1], passed[2], frame.farDepth},
        .size = {static_cast<float>(images.width), static_cast<float>(images.height), static_cast<float>(frame.detail.pixels), 0.0F},
    };

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const Picture& picture = images.gathered[images.current];
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = nearest;
    bindings.textures[1] = picture.clouds.get();
    bindings.samplers[1] = nearest;
    bindings.textures[2] = picture.meters.get();
    const gpu::Device::ColorAttachment color{.image = frame.motion, .load = gpu::Device::Load::Keep};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cloudvolumes3d-motion-pass", .views = images.views});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(frame.width), static_cast<float>(frame.height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
    if (beginDraw(getMotionPipeline(images.views), bindings)) {
        drawTriangle(block);
    }

    composer.endPass();
}

void CloudVolumes3D::drawVeil(const Frame& frame, const Target& target, int views) {
    VeilBlock block{
        .place = frame.place,
        .settings = {target.light, target.compresses ? 1.0F : 0.0F, frame.farDepth, target.unsignedLight ? 1.0F : 0.0F},
        .sky = {frame.horizon, static_cast<float>(AirTables3D::kSkyRows), 0.0F, 0.0F},
        .positions = makePositions(frame),
        .facing = makeFacing(frame),
    };
    block.toWorld = makeEyes(frame).toWorld;

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.depth;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[1] = frame.sky.table;
    bindings.samplers[1] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat});
    frame.layers.bind(bindings, frame.sky);
    bindFog(bindings, target);
    if (!beginDraw(getViewPipeline(Program::Veil, target, views), bindings)) {
        return;
    }

    const CloudLayers3D::Block layers = CloudLayers3D::makeBlock(frame.options, frame.sight, frame.sky.scale, CloudLayers3D::Share::Before);
    device.getGpu().applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&layers, 1)));
    drawTriangle(block);
}

void CloudVolumes3D::beginPicture(const Picture& picture, int width, int height, int views, std::string_view label) {
    const std::array<gpu::Device::ColorAttachment, 2> colors{{
        {.image = picture.clouds.get(), .load = gpu::Device::Load::DontCare},
        {.image = picture.meters.get(), .load = gpu::Device::Load::DontCare},
    }};
    composer.beginPass({.colors = colors, .label = label, .views = views});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
}

void CloudVolumes3D::bindFog(gpu::Device::Bindings& bindings, const Target& target) {
    if (target.fog) {
        bindings.uniformBuffers[kLightsBlock] = {.buffer = target.fog->lights};
        bindings.storageBuffers[kFogStorage] = target.fog->cells;
    }
}

CloudVolumes3D::EyesBlock CloudVolumes3D::makeEyes(const Frame& frame) noexcept {
    EyesBlock block;
    for (std::size_t index = 0; index < block.toWorld.size(); ++index) {
        const Eye& eye = frame.eyes[std::min(index, frame.eyes.size() - 1)];
        block.toWorld[index] = eye.toWorld.values;
        block.forward[index] = {eye.forward.x, eye.forward.y, eye.forward.z, eye.pixel * static_cast<float>(frame.detail.pixels)};
        block.size[index] = eye.reconstruction.size;
        block.slope[index] = eye.slope;
        block.depth[index] = eye.reconstruction.depth;
    }
    return block;
}

std::array<std::array<float, 4>, 2> CloudVolumes3D::makePositions(const Frame& frame) noexcept {
    const math::Vec3& first = frame.eyes.front().position;
    const math::Vec3& second = frame.eyes.back().position;
    return {{{first.x, first.y, first.z, 0.0F}, {second.x, second.y, second.z, 0.0F}}};
}

// The last number of a projection is 1 for parallel rays and 0 for the rays of an eye.
std::array<float, 4> CloudVolumes3D::makeFacing(const Frame& frame) noexcept {
    const Eye& eye = frame.eyes.front();
    return {eye.forward.x, eye.forward.y, eye.forward.z, eye.reconstruction.offsets[3]};
}

std::array<std::array<float, 16>, 2> CloudVolumes3D::makePrevious(const Frame& frame) noexcept {
    return {frame.eyes.front().toPrevious.values, frame.eyes.back().toPrevious.values};
}

gpu::Device::Pipeline CloudVolumes3D::getNoisePipeline(Program program) {
    const auto key = static_cast<std::uint64_t>(program);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); composer.getPipelineWaits().serves(found)) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kNoiseFormat};
    const graphics::Shader::Program& made = shader->getProgram(device, kPrograms[static_cast<std::size_t>(program)]);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .compileQueue = composer.getPipelineWaits().getQueue(), .label = "haylen-cloudvolumes3d-noise"}));
}

gpu::Device::Pipeline CloudVolumes3D::getPicturePipeline(Program program, int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(program) | (static_cast<std::uint64_t>(views) << 8U);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); composer.getPipelineWaits().serves(found)) {
        return found;
    }

    const std::array<gpu::Device::ColorTarget, 2> colors{{{.format = kCloudsFormat}, {.format = kMetersFormat}}};
    const std::string name = ScreenPass3D::getVariant(*shader, kPrograms[static_cast<std::size_t>(program)], {}, views);
    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = colors, .compileQueue = composer.getPipelineWaits().getQueue(), .label = "haylen-cloudvolumes3d"}));
}

// The motion keeps the depth that its pixels hold of the frame before, which tells the surfaces behind the clouds.
gpu::Device::Pipeline CloudVolumes3D::getMotionPipeline(int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(Program::Motion) | (static_cast<std::uint64_t>(views) << 8U);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); composer.getPipelineWaits().serves(found)) {
        return found;
    }

    constexpr auto kChannels = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(gpu::Device::ColorMask::Red) | static_cast<std::uint8_t>(gpu::Device::ColorMask::Green));
    const gpu::Device::ColorTarget color{.format = ViewEffect3D::kMotionFormat, .writeMask = kChannels};
    const std::string name = ScreenPass3D::getVariant(*shader, kPrograms[static_cast<std::size_t>(Program::Motion)], {}, views);
    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .compileQueue = composer.getPipelineWaits().getQueue(), .label = "haylen-cloudvolumes3d-motion"}));
}

// The triangle lies in the pass of the view, whose depth it neither tests nor writes, since it reads the depth of each pixel itself.
gpu::Device::Pipeline CloudVolumes3D::getViewPipeline(Program program, const Target& target, int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(program) | (static_cast<std::uint64_t>(views) << 8U) | (static_cast<std::uint64_t>(target.samples) << 16U) | (static_cast<std::uint64_t>(target.format) << 24U) | (static_cast<std::uint64_t>(target.depthFormat) << 32U) | (target.adds ? std::uint64_t{1} << 40U : 0U) | (target.fog ? std::uint64_t{1} << 41U : 0U);
    if (const gpu::Device::Pipeline found = getShader().findPipeline(key); composer.getPipelineWaits().serves(found)) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    const gpu::Device::ColorTarget color{.format = target.format, .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha}};
    const std::array<gpu::Device::ColorTarget, 2> colors{color, color};
    const gpu::Device::DepthStencil depthStencil{.format = target.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
    std::vector<std::string_view> features;
    if (target.adds) {
        features.push_back(kAdditive);
    }
    if (target.fog) {
        features.push_back(kFog);
    }

    const std::string name = ScreenPass3D::getVariant(*shader, kPrograms[static_cast<std::size_t>(program)], features, views);
    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(colors.data(), target.adds ? 2 : 1), .depthStencil = depthStencil, .sampleCount = target.samples, .compileQueue = composer.getPipelineWaits().getQueue(), .label = "haylen-cloudvolumes3d-lay"}));
}

const graphics::Shader& CloudVolumes3D::getShader() {
    if (shader == nullptr) {
        shader = &shaders.get("cloudvolumes3d");
        shader->prepareWithout(device, kStereo);
    }
    return *shader;
}

// The images of a view are never turned, so the turn of the vertex stage is the identity.
bool CloudVolumes3D::beginDraw(gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings) {
    if (composer.getPipelineWaits().leavesOut(pipeline)) {
        return false;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    return true;
}

template <typename Block> void CloudVolumes3D::drawTriangle(const Block& block) {
    device.getGpu().applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    device.getGpu().draw(0, 3, 1);
}

} // namespace haylen::graphics3d
