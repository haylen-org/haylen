#include "3d/graphics/PathTracer3D.hpp"

#include <algorithm>
#include <cstring>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

PathTracer3D::Programs::Programs(graphics::Device& graphics, const Shaders3D& packages) : shader(packages.get("pathtrace3d")), sky(graphics, shader, "pathtrace3d_sky"), trace(graphics, shader, "pathtrace3d"), smooth(graphics, shader, "pathtrace3d_smooth") {}

bool PathTracer3D::Programs::isReady(graphics::Device& graphics) const {
    const bool skyReady = sky.isReady(graphics);
    const bool traceReady = trace.isReady(graphics);
    const bool smoothReady = smooth.isReady(graphics);
    return skyReady && traceReady && smoothReady;
}

bool PathTracer3D::runs(const gpu::Device::Capabilities& capabilities) noexcept {
    static_assert(kShowStorages <= gpu::Device::kMinStorageBuffers, "Every device that runs compute programs shows the paths.");
    return TraceScene3D::canTrace(capabilities);
}

PathTracer3D::PathTracer3D(graphics::Device& graphics, std::span<const float> cosines) : device(graphics) {
    const std::span<const std::byte> cells = std::as_bytes(cosines.last(cosines.size() / 2));
    params = device.createBuffer((kMostDispatches + 1) * gpu::Device::kUniformBufferAlignment, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-paths3d-params", .announcesLoss = false});
    tables = device.createBuffer(kSkyVectors * kVectorBytes + cells.size(), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-paths3d-tables", .announcesLoss = false});
    device.writeBuffer(tables, kSkyVectors * kVectorBytes, cells);
}

void PathTracer3D::update(const Programs& programs, const Frame& frame) {
    const bool gathered = !dispatches.empty();
    dispatches.clear();
    smoothing = false;
    restarted = frame.worldChanged;
    progress.total = frame.options.samples;
    if (!frame.refusal.empty() || frame.scene.getState() == TraceScene3D::State::Unsupported) {
        restart();
        report(PathTracing3D::State::Unsupported, frame.refusal.empty() ? std::string_view(frame.scene.getReason()) : frame.refusal);
        return;
    }

    if (frame.scene.getState() == TraceScene3D::State::Empty) {
        restart();
        report(PathTracing3D::State::Done);
        return;
    }

    const bool ready = programs.isReady(device);
    if (!ready || frame.scene.getState() == TraceScene3D::State::Preparing) {
        restart();
        report(PathTracing3D::State::Preparing);
        return;
    }

    if (!reserve(frame.width, frame.height)) {
        restart();
        report(PathTracing3D::State::Unsupported, "The image of this view takes more memory than one buffer of this device holds. Path tracing needs a smaller view or a lower resolution scale of the camera.");
        return;
    }

    const Subject shown{
        .viewMatrix = frame.viewMatrix,
        .projection = frame.projection,
        .nearPlane = frame.nearPlane,
        .width = frame.width,
        .height = frame.height,
        .bounces = frame.options.bounces,
        .layers = frame.layers,
        .sceneRevision = frame.scene.getRevision(),
        .lights = frame.scene.getLights(frame.lightList).digest,
        .sky = frame.sky,
    };
    if (shown != subject) {
        skyStale = skyStale || shown.sky != subject.sky;
        rays = makeRays(shown);
        restart();
        restarted = true;
    }

    subject = shown;

    // The frames without paths tell nothing of how long paths take.
    if (gathered) {
        pace.addFrame(frame.gpuTime, frame.interval, static_cast<double>(frame.options.frameTime));
    }

    plan(frame.options.samples);

    // The smoothing starts over once more samples came, and an image that ends without it shows its samples as they are.
    if (!dispatches.empty() || !frame.options.denoise) {
        passes = 0;
    } else if (passes < kSmoothPasses) {
        smoothing = true;
        ++passes;
    }

    writeBlocks(frame);
    const bool done = dispatches.empty() && !smoothing;
    report(done ? PathTracing3D::State::Done : PathTracing3D::State::Tracing);
}

void PathTracer3D::trace(const Programs& programs, graphics::FrameComposer& composer, const TraceScene3D& scene) {
    if (smoothing) {
        smooth(programs, composer);
        return;
    }

    if (dispatches.empty()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Image cube = subject.sky ? subject.sky->cube : device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
    const gpu::Device::Sampler sampler = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    composer.beginComputePass("haylen-paths3d");
    if (skyStale && subject.sky) {
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[0] = {.buffer = params.getGpuBuffer()};
        bindings.storageBuffers[kTablesSlot] = tables.getGpuBuffer();
        bindings.textures[0] = cube;
        bindings.samplers[0] = sampler;
        gpu.applyComputePipeline(programs.sky.getPipeline(device));
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(1, 1, 1);
    }

    skyStale = false;
    gpu::Device::ComputeBindings bindings;
    scene.bind(bindings);
    bindings.storageBuffers[kTablesSlot] = tables.getGpuBuffer();
    bindings.storageBuffers[kSumsSlot] = sums.getGpuBuffer();
    bindings.textures[0] = cube;
    bindings.samplers[0] = sampler;
    gpu.applyComputePipeline(programs.trace.getPipeline(device));
    for (std::size_t index = 0; index < dispatches.size(); ++index) {
        bindings.uniformBuffers[0] = {.buffer = params.getGpuBuffer(), .offset = index * gpu::Device::kUniformBufferAlignment};
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(dispatches[index].tiles, 1, 1);
    }

    composer.endComputePass();
}

void PathTracer3D::draw(const Programs& programs, const Target& target) {
    gpu::Device& gpu = device.getGpu();
    const std::uint64_t key = static_cast<std::uint64_t>(target.samples) | (static_cast<std::uint64_t>(target.format) << 8U) | (static_cast<std::uint64_t>(target.depthFormat) << 16U);
    gpu::Device::Pipeline pipeline = programs.shader.findPipeline(key);
    if (!pipeline.isValid()) {
        using Factor = gpu::Device::BlendFactor;
        gpu::Device::ColorTarget color{.format = target.format};
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
        const gpu::Device::DepthStencil depthStencil{.format = target.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
        const graphics::Shader::Program& program = programs.shader.getProgram(device, "pathtrace3d_show");
        pipeline = programs.shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = target.samples, .label = "haylen-paths3d"}));
    }

    // The last pass of the smoothing writes the first of its two images.
    const bool clean = passes == kSmoothPasses;
    gpu::Device::Bindings bindings;
    bindings.uniformBuffers[kLightsBlock] = {.buffer = target.lights};
    bindings.storageBuffers[0] = sums.getGpuBuffer();
    bindings.storageBuffers[1] = clean ? smoothed[0].getGpuBuffer() : sums.getGpuBuffer();
    const ShowBlock block{
        .image = {subject.width, subject.height, clean ? 1 : 0, cursor},
        .settings = {static_cast<float>(samples), target.exposure, target.compresses ? 1.0F : 0.0F, target.fitsGamut ? 1.0F : 0.0F},
    };
    const std::array<float, 4> turn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(turn)));
    gpu.applyUniforms(kShowBlock, std::as_bytes(std::span(&block, 1)));
    gpu.applyUniforms(kRaysBlock, std::as_bytes(std::span(&rays, 1)));
    gpu.draw(0, 3, 1);
}

void PathTracer3D::restart() noexcept {
    samples = 0;
    cursor = 0;
    passes = 0;
}

void PathTracer3D::report(PathTracing3D::State state, std::string_view reason) {
    progress.state = state;
    progress.samples = std::min(samples, progress.total);
    if (progress.reason != reason) {
        progress.reason = reason;
    }
}

int PathTracer3D::countTiles(int side) noexcept {
    return (side + kTileSide - 1) / kTileSide;
}

bool PathTracer3D::reserve(int width, int height) {
    const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * kSumBytes;
    if (bytes > device.getGpu().getCapabilities().maxStorageBufferSize) {
        return false;
    }

    if (!sums.isValid() || sums.getSize() != bytes) {
        sums = device.createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-paths3d-sums", .announcesLoss = false});
        smoothed = {};
        restart();
    }

    return true;
}

void PathTracer3D::plan(int most) {
    const int tiles = countTiles(subject.width) * countTiles(subject.height);
    int left = std::max(pace.getPaths() / kTilePaths, 1);
    while (left > 0 && samples < most && dispatches.size() < kMostDispatches) {
        const int count = std::min({left, tiles - cursor, kDispatchTiles});
        dispatches.push_back({.firstTile = cursor, .tiles = count, .sample = samples});
        cursor += count;
        left -= count;
        if (cursor == tiles) {
            cursor = 0;
            ++samples;
        }
    }
}

// The blocks of a frame reach the GPU before its passes, so each dispatch reads a block of its own.
void PathTracer3D::writeBlocks(const Frame& frame) {
    if (smoothing) {
        const SmoothBlock block{.image = {subject.width, subject.height, 1 << (passes - 1), passes == kSmoothPasses ? 1 : 0}, .settings = {static_cast<float>(samples), 0.0F, 0.0F, 0.0F}};
        device.writeBuffer(params, kSmoothSlot * gpu::Device::kUniformBufferAlignment, std::as_bytes(std::span(&block, 1)));
        return;
    }

    if (dispatches.empty()) {
        return;
    }

    ParamsBlock block = makeBlock(frame);
    blocks.assign(dispatches.size() * gpu::Device::kUniformBufferAlignment, std::byte{0});
    for (std::size_t index = 0; index < dispatches.size(); ++index) {
        block.image[2] = dispatches[index].firstTile;
        block.sample[0] = dispatches[index].sample;
        std::memcpy(blocks.data() + index * gpu::Device::kUniformBufferAlignment, &block, sizeof(block));
    }

    device.writeBuffer(params, 0, blocks);
}

// The rays of a perspective leave the eye through the pixels and start on the near plane, and those of an orthographic view run side by side.
PathTracer3D::Rays PathTracer3D::makeRays(const Subject& shown) {
    const std::array<float, 16>& rows = shown.projection.values;
    const math::Mat4 toWorld = shown.viewMatrix.getAffineInverse();
    const float across = 2.0F / (static_cast<float>(shown.width) * rows[0]);
    const float down = -2.0F / (static_cast<float>(shown.height) * rows[5]);
    const bool perspective = rows[11] != 0.0F;
    const math::Vec3 corner = perspective ? math::Vec3{(rows[8] - 1.0F) / rows[0], (rows[9] + 1.0F) / rows[5], -1.0F} : math::Vec3{(-1.0F - rows[12]) / rows[0], (1.0F - rows[13]) / rows[5], 0.0F};
    const math::Vec3 first = toWorld.applyVector(corner);
    const math::Vec3 right = toWorld.applyVector({across, 0.0F, 0.0F});
    const math::Vec3 below = toWorld.applyVector({0.0F, down, 0.0F});
    const math::Vec3 forward = toWorld.applyVector({0.0F, 0.0F, -1.0F});
    const math::Vec3 eye = toWorld.apply(math::Vec3{});

    const float reach = perspective ? shown.nearPlane : 1.0F;
    const math::Vec3 origin = eye + first * reach + (perspective ? math::Vec3{} : forward * shown.nearPlane);
    const math::Vec3 direction = perspective ? first : forward;
    const float turns = perspective ? 1.0F : 0.0F;
    // clang-format off
    const auto pack = [](math::Vec3 value) { return std::array<float, 4>{value.x, value.y, value.z, 0.0F}; };
    // clang-format on
    return {
        .origin = pack(origin),
        .originAcross = pack(right * reach),
        .originDown = pack(below * reach),
        .direction = pack(direction),
        .directionAcross = pack(right * turns),
        .directionDown = pack(below * turns),
    };
}

PathTracer3D::ParamsBlock PathTracer3D::makeBlock(const Frame& frame) const {
    ParamsBlock block{
        .rays = rays,
        .image = {frame.width, frame.height, 0, countTiles(frame.width)},
        .sample = {0, frame.options.bounces, static_cast<std::int32_t>(frame.layers), static_cast<std::int32_t>(frame.scene.getRoot())},
    };
    if (frame.sky) {
        block.skyTurn = frame.sky->turn;
        block.sky = {frame.sky->diffuse, frame.sky->reflected, static_cast<float>(frame.sky->lastLevel), 1.0F};
    }

    const TraceScene3D::Lights& lights = frame.scene.getLights(frame.lightList);
    block.lights = {static_cast<std::int32_t>(lights.first), static_cast<std::int32_t>(lights.count), 0, static_cast<std::int32_t>(lights.surrounding)};
    return block;
}

void PathTracer3D::smooth(const Programs& programs, graphics::FrameComposer& composer) {
    if (!smoothed[0].isValid()) {
        const std::size_t bytes = sums.getSize() / kSumBytes * kSmoothedBytes;
        for (graphics::Buffer& image : smoothed) {
            image = device.createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-paths3d-smoothed", .announcesLoss = false});
        }
    }

    const auto target = static_cast<std::size_t>(passes - 1) % 2;
    gpu::Device& gpu = device.getGpu();
    gpu::Device::ComputeBindings bindings;
    bindings.uniformBuffers[0] = {.buffer = params.getGpuBuffer(), .offset = kSmoothSlot * gpu::Device::kUniformBufferAlignment};
    bindings.storageBuffers[0] = sums.getGpuBuffer();
    bindings.storageBuffers[1] = smoothed[1 - target].getGpuBuffer();
    bindings.storageBuffers[2] = smoothed[target].getGpuBuffer();
    composer.beginComputePass("haylen-paths3d-smooth");
    gpu.applyComputePipeline(programs.smooth.getPipeline(device));
    gpu.applyComputeBindings(bindings);
    gpu.dispatch(countTiles(subject.width), countTiles(subject.height), 1);
    composer.endComputePass();
}

} // namespace haylen::graphics3d
