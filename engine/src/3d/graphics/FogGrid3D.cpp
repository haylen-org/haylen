#include "3d/graphics/FogGrid3D.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

FogGrid3D::Programs::Programs(graphics::Device& graphics, const Shaders3D& packages) : shader(packages.get("foggrid3d")), light(graphics, shader, "foggrid3d_light"), march(graphics, shader, "foggrid3d_march") {
    constexpr std::array<std::string_view, 1> kShadows{"shadows"};
    if (const std::optional<std::string> variant = shader.findVariant("foggrid3d_light", kShadows)) {
        shadowed.emplace(graphics, shader, *variant);
    }
}

bool FogGrid3D::Programs::isReady(graphics::Device& graphics, bool shadows) const {
    const bool lightReady = light.isReady(graphics);
    const bool shadowedReady = !shadowed || shadowed->isReady(graphics);
    const bool marchReady = march.isReady(graphics);
    return marchReady && (shadows ? shadowedReady && (shadowed || lightReady) : lightReady);
}

bool FogGrid3D::runs(const gpu::Device::Capabilities& capabilities) noexcept {
    return capabilities.compute;
}

void FogGrid3D::forget() noexcept {
    eyes = 0;
}

FogGrid3D::Place FogGrid3D::plan(graphics::Device& device, const Frame& frame) {
    const Layout past = layout;
    layout = arrange(frame, device.getGpu().getCapabilities().maxStorageBufferSize);
    current = 1 - current;

    // The grid of the frame before stays of use while its cells hold as many eyes, whatever their size.
    const bool keeps = frame.jitters && frame.continues && eyes == frame.eyes.size();
    eyes = frame.eyes.size();
    const std::size_t bytes = layout.count() * eyes * kCellBytes;
    reserve(device, cells[current], bytes, "haylen-fog3d-cells");
    reserve(device, gathered, bytes, "haylen-fog3d");
    if (!cells[1 - current].isValid()) {
        reserve(device, cells[1 - current], bytes, "haylen-fog3d-cells");
    }
    if (!params.isValid()) {
        params = device.createBuffer(kEyes * kEyeBlockSize, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-fog3d-params", .announcesLoss = false});
    }

    const Place place{.grid = {1.0F / layout.side, layout.corner[0], layout.corner[1], layout.reach}, .size = layout.getSize()};
    const std::array<float, 3> shift = keeps ? getShift(frame.number) : std::array<float, 3>{};
    std::array<std::byte, kEyes * kEyeBlockSize> blocks{};
    for (std::size_t index = 0; index < eyes; ++index) {
        Block block = makeBlock(frame, frame.eyes[index]);
        block.grid = place.grid;
        block.size = place.size;
        block.pastGrid = {static_cast<float>(past.image[0]) / past.side, static_cast<float>(past.image[1]) / past.side, past.corner[0], past.corner[1]};
        block.pastSize = past.getSize();
        block.pastEye[3] = keeps ? kKept : 0.0F;
        block.clusterPixels = {static_cast<float>(frame.width), static_cast<float>(frame.height), static_cast<float>(index * layout.count()), static_cast<float>(index * past.count())};
        block.shift = {shift[0], shift[1], shift[2], past.reach};
        block.exposure = {frame.exposure / exposure, 0.0F, 0.0F, 0.0F};
        std::ranges::copy(std::as_bytes(std::span(&block, 1)), blocks.begin() + static_cast<std::ptrdiff_t>(index * kEyeBlockSize));
    }

    device.writeBuffer(params, 0, std::span(blocks).first(eyes * kEyeBlockSize));
    exposure = frame.exposure;
    return place;
}

void FogGrid3D::fill(graphics::Device& device, graphics::FrameComposer& composer, const Programs& programs, const Lights& lights) const {
    gpu::Device& gpu = device.getGpu();
    const bool shadows = lights.shadowed && programs.shadowed.has_value();
    gpu::Device::ComputeBindings light;
    light.uniformBuffers[kLightsBlock] = {.buffer = lights.lights};
    light.storageBuffers[kRecordsStorage] = lights.records;
    light.storageBuffers[kClustersStorage] = lights.clusters;
    light.storageBuffers[kCellsStorage] = cells[current].getGpuBuffer();
    light.storageBuffers[kPastStorage] = cells[1 - current].getGpuBuffer();
    light.textures[kLayersSlot] = lights.layers;
    light.textures[kCookiesSlot] = lights.cookies;
    light.samplers[kLinearSamplerSlot] = lights.linearSampler;
    if (shadows) {
        light.uniformBuffers[kShadowsBlock] = {.buffer = lights.shadows};
        light.textures[kAtlasSlot] = lights.atlas;
        light.samplers[kAtlasSlot] = lights.atlasSampler;
    }

    gpu::Device::ComputeBindings march;
    march.storageBuffers[kCellsStorage] = cells[current].getGpuBuffer();
    march.storageBuffers[kGatheredStorage] = gathered.getGpuBuffer();

    composer.beginComputePass("haylen-fog3d-pass");
    gpu.applyComputePipeline((shadows ? *programs.shadowed : programs.light).getPipeline(device));
    for (std::size_t index = 0; index < eyes; ++index) {
        light.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer(), .offset = index * kEyeBlockSize};
        gpu.applyComputeBindings(light);
        gpu.dispatch(divide(layout.size[0], kLightSide), divide(layout.size[1], kLightSide), divide(layout.size[2], kLightSide));
    }

    gpu.applyComputePipeline(programs.march.getPipeline(device));
    for (std::size_t index = 0; index < eyes; ++index) {
        march.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer(), .offset = index * kEyeBlockSize};
        gpu.applyComputeBindings(march);
        gpu.dispatch(divide(layout.size[0], kMarchSide), divide(layout.size[1], kMarchSide), 1);
    }

    composer.endComputePass();
}

std::array<float, 4> FogGrid3D::Layout::getSize() const noexcept {
    return {static_cast<float>(size[0]), static_cast<float>(size[1]), static_cast<float>(size[2]), static_cast<float>(size[2]) / kDoublings};
}

// The cells lie on the squares of the image at its whole size, so they keep their places and the light that they gathered while the scale of the view changes. The cells of every tile of a larger image lie on the squares of the whole image, so the fog runs on across their edges, and a grid that one buffer of the device does not hold takes larger cells.
FogGrid3D::Layout FogGrid3D::arrange(const Frame& frame, std::size_t largestBuffer) noexcept {
    Layout made{.image = {frame.width, frame.height}, .side = std::round(1.0F / frame.quality.resolution) * frame.scale, .size = {0, 0, frame.quality.slices}, .corner = {}, .reach = frame.reach};
    for (;; made.side *= 2.0F) {
        const float across = std::fmod(static_cast<float>(frame.left), made.side) / made.side;
        const float down = std::fmod(static_cast<float>(frame.top), made.side) / made.side;
        made.size[0] = static_cast<int>(std::ceil(static_cast<float>(frame.width) / made.side + across)) + 2;
        made.size[1] = static_cast<int>(std::ceil(static_cast<float>(frame.height) / made.side + down)) + 2;
        made.corner = {1.0F + across, 1.0F + down};
        const bool smallest = made.side >= static_cast<float>(std::max(frame.width, frame.height));
        if (smallest || made.count() * frame.eyes.size() * kCellBytes <= largestBuffer) {
            return made;
        }
    }
}

FogGrid3D::Block FogGrid3D::makeBlock(const Frame& frame, const Eye& eye) {
    const math::Mat4 pastWorld = eye.previousViewMatrix.getAffineInverse();
    const math::Vec3 pastEye = pastWorld.apply(math::Vec3{});
    const math::Vec3 pastForward = pastWorld.applyVector({0.0F, 0.0F, -1.0F});
    const bool parallel = eye.previousProjection.values[11] == 0.0F;
    return {
        .rays = ViewRays3D::make(eye.viewMatrix, eye.projection, frame.width, frame.height, 0.0F),
        .pastClip = (eye.previousProjection * eye.previousViewMatrix).values,
        .pastEye = {pastEye.x, pastEye.y, pastEye.z, 0.0F},
        .pastForward = {pastForward.x, pastForward.y, pastForward.z, parallel ? 1.0F : 0.0F},
        .clusterClip = frame.clusters.values,
    };
}

// The points of an additive recurrence, whose steps are the powers of 1 over the root of `x * x * x * x = x + 1`, cover the cell evenly for any count of frames.
std::array<float, 3> FogGrid3D::getShift(std::uint64_t number) noexcept {
    constexpr std::array<double, 3> kSteps{0.8191725134, 0.6710436067, 0.5497004779};
    constexpr std::uint64_t kCycle = 1024;
    std::array<float, 3> shift{};
    for (std::size_t axis = 0; axis < shift.size(); ++axis) {
        const double place = 0.5 + static_cast<double>(number % kCycle) * kSteps[axis];
        shift[axis] = static_cast<float>(place - std::floor(place) - 0.5);
    }

    return shift;
}

int FogGrid3D::divide(int value, int size) noexcept {
    return (value + size - 1) / size;
}

void FogGrid3D::reserve(graphics::Device& device, graphics::Buffer& buffer, std::size_t bytes, std::string_view label) {
    if (!buffer.isValid() || buffer.getSize() < bytes) {
        buffer = device.createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = label, .announcesLoss = false});
    }
}

} // namespace haylen::graphics3d
