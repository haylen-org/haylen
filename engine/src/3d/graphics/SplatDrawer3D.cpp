#include "3d/graphics/SplatDrawer3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

SplatDrawer3D::SplatDrawer3D(graphics::Device& graphics, const Shaders3D& shaders, bool reversed) : device(graphics), shader(shaders.get("splat3d")), reversedDepth(reversed) {
    std::vector<std::uint16_t> corners;
    corners.reserve(std::size_t{kQuads} * 6);
    for (int quad = 0; quad < kQuads; ++quad) {
        for (const int corner : {0, 1, 2, 0, 2, 3}) {
            corners.push_back(static_cast<std::uint16_t>(quad * 4 + corner));
        }
    }

    indices = device.createBuffer(std::as_bytes(std::span(corners)), {.usage = {.index = true}, .label = "haylen-splat3d-indices"});
    if (SplatSorter3D::sorts(device.getGpu().getCapabilities(), 1)) {
        sorter.emplace(device, shaders.get("splatsort3d"));
    }
}

SplatOrders3D::Sorts SplatDrawer3D::getSorts(graphics::FrameComposer& composer, core::JobSystem& jobs) {
    return {.device = device, .composer = composer, .jobs = jobs, .sorter = sorter ? &*sorter : nullptr, .order = order};
}

// A draw of an order of the GPU takes its count from the arguments that the sort wrote, and in a pass of two views, which takes no indirect draw, every place of the order, whose places past the splats in sight draw nothing.
bool SplatDrawer3D::draw(const SplatOrders3D::Entry& entry, const math::Mat4& model, math::Color tint, const Look& look, Part part, const Target& target) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getPipeline(look, part, target);
    if (entry.waits || gpu.getPipelineState(pipeline) == gpu::Device::PipelineState::Compiling) {
        return false;
    }

    // A transform that squashes the cloud flat has no inverse that takes the eye into the space of the cloud, whose splats then cover nothing.
    if (entry.seen == 0 || !model.isInvertible()) {
        return true;
    }

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const Splats3D::Images& images = entry.cloud.getImages();
    gpu::Device::Bindings bindings;
    bindings.indexBuffer = indices.getGpuBuffer();
    const std::array<const graphics::Texture*, 4> textures{&images.centers, &images.shapes, &images.harmonics, &entry.image};
    for (std::size_t slot = 0; slot < textures.size(); ++slot) {
        bindings.textures[slot] = textures[slot]->getResource()->getImage();
        bindings.samplers[slot] = nearest;
    }

    if (part == Part::Color) {
        bindings.uniformBuffers[kLightsBlock] = {.buffer = look.lights};
        bindings.storageBuffers[kFogStorage] = look.fogCells;
    }

    if (part == Part::Seen) {
        bindings.textures[textures.size()] = target.sceneDepth;
        bindings.samplers[textures.size()] = nearest;
    }

    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);
    const DrawBlock block = makeBlock(entry.cloud, model, tint, look);
    gpu.applyUniforms(kDrawBlock, std::as_bytes(std::span(&block, 1)));
    if (part == Part::Seen) {
        const SeenBlock seen{.depthNumbers = look.depthNumbers, .logDepth = look.logDepth, .sight = {target.tolerance, look.logDepth[0] > 0.0F ? 1.0F : 0.0F, 0.0F, 0.0F}};
        gpu.applyUniforms(kSeenBlock, std::as_bytes(std::span(&seen, 1)));
    }

    if (entry.sorted && entry.sorted->arguments.isValid() && look.views == 1) {
        gpu.drawIndirect({.arguments = entry.sorted->arguments.getGpuBuffer()});
        return true;
    }

    gpu.draw(0, kQuads * 6, static_cast<int>((entry.seen + kQuads - 1) / kQuads));
    return true;
}

// The matrices of the cloud reach the shader through the eyes of the pass, so the shader places a splat in the space of its cloud without a step through the world.
SplatDrawer3D::DrawBlock SplatDrawer3D::makeBlock(const Splats3D& cloud, const math::Mat4& model, math::Color tint, const Look& look) {
    DrawBlock block;
    const math::Mat4 inverse = model.getInverse();
    const math::Vec3 rays = look.rays ? inverse.applyVector(*look.rays) : math::Vec3{};
    const float fog = !cloud.getMaterial().getOptions().fog ? 0.0F : (look.rays ? 2.0F : 1.0F);
    for (std::size_t eye = 0; eye < static_cast<std::size_t>(look.views); ++eye) {
        const math::Vec3 position = inverse.apply(look.eyes[eye].position);
        block.clip[eye] = (look.eyes[eye].viewProjection * model).values;
        block.eye[eye] = {position.x, position.y, position.z, fog};
    }

    // The tint multiplies the colors of the cloud in their own color space, which keeps the colors of an app in display sRGB.
    const bool display = cloud.getColorSpace() == SplatData3D::ColorSpace::Srgb;
    const math::Color own = display ? tint : tint.getLinear();
    block.world = model.values;
    block.turn = getTurn(model).values;
    block.tint = {own.r, own.g, own.b, own.a};
    block.view = {static_cast<float>(look.width), static_cast<float>(look.height), static_cast<float>(cloud.getDegree()), static_cast<float>(cloud.getHarmonicTexels())};
    block.logDepth = look.logDepth;
    block.space = {display ? 1.0F : 0.0F, rays.x, rays.y, rays.z};
    return block;
}

// The harmonics of a cloud turn with its instance but never stretch with it, so a direction goes through the matrix of the instance into the world and back through its rotation alone.
math::Mat4 SplatDrawer3D::getTurn(const math::Mat4& model) {
    math::Mat4 turn = math::Mat4::identity();
    std::array<math::Vec3, 3> columns{};
    for (std::size_t column = 0; column < columns.size(); ++column) {
        columns[column] = {model.values[column * 4], model.values[column * 4 + 1], model.values[column * 4 + 2]};
    }

    for (std::size_t row = 0; row < columns.size(); ++row) {
        const math::Vec3 axis = columns[row].getNormalized();
        for (std::size_t column = 0; column < columns.size(); ++column) {
            turn.values[column * 4 + row] = math::Vec3::dot(axis, columns[column]);
        }
    }

    return turn;
}

void SplatDrawer3D::lay(graphics::PipelineWaits& waits, const Layer& layer) {
    const gpu::Device::Pipeline pipeline = getLayPipeline(waits, layer);
    if (waits.leavesOut(pipeline)) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = layer.image;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> settings{layer.colorSpace == SplatData3D::ColorSpace::Srgb ? 1.0F : 0.0F, layer.compresses ? 1.0F : 0.0F, 0.0F, 0.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    gpu.applyUniforms(kLayBlock, std::as_bytes(std::span(settings)));
    gpu.draw(0, 3, 1);
}

// The splats blend premultiplied over the ones behind them, tested against the depth of the pass without writing it, while the masks of the post chain test the depth of the G-buffer in the shader and draw over the surfaces of the mask.
gpu::Device::Pipeline SplatDrawer3D::getPipeline(const Look& look, Part part, const Target& target) {
    const bool logarithmic = look.logDepth[0] > 0.0F && part != Part::Seen;
    const std::uint64_t key = static_cast<std::uint64_t>(target.format) | (static_cast<std::uint64_t>(target.samples) << 8U) | (static_cast<std::uint64_t>(part) << 16U) | (logarithmic ? 1ULL << 20U : 0U) | (static_cast<std::uint64_t>(look.views) << 24U) | (static_cast<std::uint64_t>(target.depthFormat) << 32U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    std::vector<std::string_view> features;
    if (part != Part::Color) {
        features.emplace_back(part == Part::Coverage ? "coverage" : "seen");
    }

    if (logarithmic) {
        features.emplace_back("logdepth");
    }

    const std::string name = ScreenPass3D::getVariant(shader, "splat3d", features, look.views);
    const graphics::Shader::Program& program = shader.getProgram(device, name, look.views);
    using Factor = gpu::Device::BlendFactor;
    const gpu::Device::ColorTarget color{.format = target.format, .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha}};
    using Compare = gpu::Device::CompareFunction;
    const Compare compare = part == Part::Seen ? Compare::Always : (reversedDepth ? Compare::Greater : Compare::Less);
    const gpu::Device::DepthStencil depthStencil{.format = target.depthFormat, .depthCompare = compare, .depthWrite = false};
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .indexType = gpu::Device::IndexType::Uint16, .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = target.samples, .compileQueue = &device.getPipelineQueue(), .label = "haylen-splat3d"}));
}

gpu::Device::Pipeline SplatDrawer3D::getLayPipeline(const graphics::PipelineWaits& waits, const Layer& layer) {
    const std::uint64_t key = kLayKey | static_cast<std::uint64_t>(layer.format) | (static_cast<std::uint64_t>(layer.samples) << 8U) | (layer.adds ? 1ULL << 16U : 0U) | (static_cast<std::uint64_t>(layer.views) << 24U) | (static_cast<std::uint64_t>(layer.depthFormat) << 32U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); waits.serves(found)) {
        return found;
    }

    constexpr std::array<std::string_view, 1> kAdditive{"additive"};
    const std::string name = ScreenPass3D::getVariant(shader, "splatlay3d", std::span(kAdditive).first(layer.adds ? 1 : 0), layer.views);
    const graphics::Shader::Program& program = shader.getProgram(device, name, layer.views);
    using Factor = gpu::Device::BlendFactor;
    const gpu::Device::ColorTarget color{.format = layer.format, .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha}};
    const std::array<gpu::Device::ColorTarget, 2> colors{color, color};
    const gpu::Device::DepthStencil depthStencil{.format = layer.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(colors).first(layer.adds ? 2 : 1), .depthStencil = depthStencil, .sampleCount = layer.samples, .compileQueue = waits.getQueue(), .label = "haylen-splatlay3d"}));
}

} // namespace haylen::graphics3d
