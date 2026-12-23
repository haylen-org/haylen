#include "3d/graphics/ProbeRays3D.hpp"

#include <algorithm>
#include <cstring>

#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

ProbeRays3D::ProbeRays3D(graphics::Device& graphics, const Shaders3D& packages) : device(graphics), shader(packages.get("lightprobes3d")), traceProgram(graphics, shader, "lightprobes3d_trace"), foldProgram(graphics, shader, "lightprobes3d_fold"), moveProgram(graphics, shader, "lightprobes3d_move") {
    params = device.createBuffer(kMostRuns * kSlotBytes, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-probe-rays3d-params", .announcesLoss = false});
    rays = device.createBuffer(static_cast<std::size_t>(kMostRunRays) * kRayBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-probe-rays3d", .announcesLoss = false});
}

bool ProbeRays3D::isReady() const {
    const bool traceReady = traceProgram.isReady(device);
    const bool foldReady = foldProgram.isReady(device);
    const bool moveReady = moveProgram.isReady(device);
    return traceReady && foldReady && moveReady;
}

std::size_t ProbeRays3D::takeSlot(std::span<const std::byte> block) {
    const std::size_t slot = runs.size() + moves.size();
    blocks.resize((slot + 1) * kSlotBytes);
    std::memcpy(blocks.data() + slot * kSlotBytes, block.data(), block.size());
    return slot;
}

void ProbeRays3D::add(const Move& move, gpu::Device::Buffer before, gpu::Device::Buffer state) {
    const std::size_t slot = takeSlot(std::as_bytes(std::span(&move, 1)));
    moves.push_back({.before = before, .state = state, .probes = move.counts[0] * move.counts[1] * move.counts[2], .slot = slot});
}

void ProbeRays3D::add(const Settings& settings, TraceScene3D& scene, gpu::Device::Image sky, gpu::Device::Buffer state) {
    const int probes = settings.run[1];
    const std::size_t slot = takeSlot(std::as_bytes(std::span(&settings, 1)));
    runs.push_back({.scene = &scene, .sky = sky, .state = state, .rays = probes * settings.counts[3], .probes = probes, .slot = slot});
}

void ProbeRays3D::upload() {
    if (!runs.empty() || !moves.empty()) {
        device.writeBuffer(params, 0, std::span(blocks).first((runs.size() + moves.size()) * kSlotBytes));
    }
}

void ProbeRays3D::trace(graphics::FrameComposer& composer) {
    if (runs.empty() && moves.empty()) {
        return;
    }

    for (const Run& run : runs) {
        run.scene->renderTextures();
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Image white = device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
    const gpu::Device::Sampler sampler = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    composer.beginComputePass("haylen-probe-rays3d");
    for (const Moved& move : moves) {
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[0] = {.buffer = params.getGpuBuffer(), .offset = move.slot * kSlotBytes};
        bindings.storageBuffers[0] = move.before.isValid() ? move.before : rays.getGpuBuffer();
        bindings.storageBuffers[1] = move.state;
        gpu.applyComputePipeline(moveProgram.getPipeline(device));
        gpu.applyComputeBindings(bindings);
        gpu.dispatch((move.probes + kMoveGroup - 1) / kMoveGroup, 1, 1);
    }

    for (const Run& run : runs) {
        const gpu::Device::BufferRange block{.buffer = params.getGpuBuffer(), .offset = run.slot * kSlotBytes};
        gpu::Device::ComputeBindings bindings;
        run.scene->bind(bindings);
        bindings.uniformBuffers[0] = block;
        bindings.storageBuffers[kHeldSlot] = run.state;
        bindings.storageBuffers[kRaysSlot] = rays.getGpuBuffer();
        bindings.textures[0] = run.sky.isValid() ? run.sky : white;
        bindings.samplers[0] = sampler;
        gpu.applyComputePipeline(traceProgram.getPipeline(device));
        gpu.applyComputeBindings(bindings);
        gpu.dispatch((run.rays + kRayGroup - 1) / kRayGroup, 1, 1);

        gpu::Device::ComputeBindings folded;
        folded.uniformBuffers[0] = block;
        folded.storageBuffers[0] = rays.getGpuBuffer();
        folded.storageBuffers[1] = run.state;
        gpu.applyComputePipeline(foldProgram.getPipeline(device));
        gpu.applyComputeBindings(folded);
        gpu.dispatch(run.probes, 1, 1);
    }

    composer.endComputePass();
    begin();
}

void ProbeRays3D::drawLight(gpu::Device::Buffer state, const Sheet& sheet) {
    draw(ScreenPass3D::getPipeline(device, shader, 0, "lightprobes3d_light", LightLayers3D::kFormat, gpu::Device::ColorMask::All), state, sheet, 0, sheet.height);
}

void ProbeRays3D::drawSight(gpu::Device::Buffer state, const Sheet& sheet, int firstRow, int rows) {
    draw(ScreenPass3D::getPipeline(device, shader, 1, "lightprobes3d_sight", LightLayers3D::kFormat, gpu::Device::ColorMask::All), state, sheet, firstRow * kMapSide, rows * kMapSide);
}

void ProbeRays3D::draw(gpu::Device::Pipeline pipeline, gpu::Device::Buffer state, const Sheet& sheet, int firstRow, int rows) {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{static_cast<float>(sheet.x), static_cast<float>(sheet.y + firstRow), static_cast<float>(sheet.width), static_cast<float>(rows)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.storageBuffers[0] = state;
    gpu.applyBindings(bindings);

    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    const int start = (sheet.start[1] * sheet.counts[2] + sheet.start[2]) * sheet.counts[0] + sheet.start[0];
    const PageBlock block{.corner = {sheet.x, sheet.y, sheet.rows, sheet.first}, .counts = {sheet.counts[0], sheet.counts[1], sheet.counts[2], start}};
    gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
    gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
}

} // namespace haylen::graphics3d
