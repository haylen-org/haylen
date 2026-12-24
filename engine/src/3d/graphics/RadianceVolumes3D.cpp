#include "3d/graphics/RadianceVolumes3D.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <utility>

#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

RadianceVolumes3D::Programs::Programs(graphics::Device& graphics, const Shaders3D& packages) : shader(packages.get("voxels3d")), fill(graphics, shader, "voxels3d_fill"), light(graphics, shader, "voxels3d_light"), shrink(graphics, shader, "voxels3d_shrink") {}

bool RadianceVolumes3D::Programs::isReady(graphics::Device& graphics) const {
    const bool fillReady = fill.isReady(graphics);
    const bool lightReady = light.isReady(graphics);
    const bool shrinkReady = shrink.isReady(graphics);
    return fillReady && lightReady && shrinkReady;
}

RadianceVolumes3D::RadianceVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept : device(graphics), composer(frames), shaders(packages) {}

void RadianceVolumes3D::beginFrame(std::uint64_t value) {
    frame = value;

    // The runs of a frame that failed before it drew them are still there, and their blocks are planned again.
    for (const Run& run : lights) {
        run.entry->volume->getBlocks().takeBack();
    }

    fills.clear();
    lights.clear();
    std::erase_if(entries, [this](const Entry& entry) { return entry.usedFrame + kKeptFrames < frame; });
}

std::size_t RadianceVolumes3D::claim(const RenderWorld3D& world, const math::DVec3& center, float voxelSize, int resolution) {
    // Both eyes of a person and cameras side by side read one volume, whose first level still reaches far around each of them.
    const double near = static_cast<double>(voxelSize) * resolution * 0.25;
    std::optional<std::size_t> closest;
    double least = std::numeric_limits<double>::max();
    for (std::size_t place = 0; place < entries.size(); ++place) {
        const Entry& entry = entries[place];
        if (entry.world != &world || entry.voxelSize != voxelSize || entry.resolution != resolution) {
            continue;
        }

        const double distance = math::DVec3::distance(entry.center, center);
        if (entry.usedFrame == frame && distance <= near) {
            return place;
        }

        if (entry.usedFrame != frame && distance < least) {
            closest = place;
            least = distance;
        }
    }

    if (!closest) {
        closest = entries.size();
        entries.push_back({.world = &world, .voxelSize = voxelSize, .resolution = resolution, .volume = std::make_unique<RadianceVolume3D>(device, voxelSize, resolution)});
    }

    Entry& entry = entries[*closest];
    entry.center = center;
    entry.usedFrame = frame;
    entry.volume->getBlocks().follow(center);
    return *closest;
}

std::uint64_t RadianceVolumes3D::getLightKey(const LiveProbes3D::World& world) noexcept {
    core::Fnv1a<std::uint64_t> key(world.scene->getLights(world.lightList).digest);
    key.mix(world.sky ? 1U : 0U);
    if (world.sky) {
        key.mix(world.sky->revision);
        key.mix(std::bit_cast<std::uint32_t>(world.sky->light));
        for (const float value : world.sky->turn) {
            key.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    return key.getValue();
}

void RadianceVolumes3D::plan(std::span<const LiveProbes3D::World> worlds, int blocksPerFrame, bool first) {
    const auto claimed = std::ranges::count_if(entries, [this](const Entry& entry) { return entry.usedFrame == frame; });
    if (claimed == 0) {
        return;
    }

    if (!programs) {
        programs.emplace(device, shaders);
    }

    lost = lost && isWaiting();
    const bool ready = programs->isReady(device);
    const int most = std::max(1, blocksPerFrame * (first || lost ? kFirstBlocks : 1) / static_cast<int>(claimed));
    bytes.clear();
    for (Entry& entry : entries) {
        const auto world = std::ranges::find(worlds, entry.world, &LiveProbes3D::World::address);
        if (entry.usedFrame != frame || world == worlds.end()) {
            continue;
        }

        VoxelBlocks3D& blocks = entry.volume->getBlocks();
        TraceScene3D& scene = *world->scene;
        const TraceScene3D::State state = scene.getState();
        if (state == TraceScene3D::State::Empty || state == TraceScene3D::State::Unsupported) {
            const State nothing = state == TraceScene3D::State::Empty ? State::Empty : State::Untraced;
            if (std::exchange(entry.state, nothing) != nothing) {
                blocks.clear();
            }

            continue;
        }

        if (!ready || !scene.isStanding()) {
            entry.state = blocks.isComplete() ? State::Working : State::Preparing;
            blocks.rest();
            continue;
        }

        entry.state = State::Working;
        // The light of the frame reads what the blocks held before it, so none reads a block whose cells follow only at its end.
        const ViewEffect3D::Voxels::Block numbers = entry.volume->makeBlock(scene.getOrigin());
        core::Fnv1a<std::uint64_t> listKey(world->number);
        listKey.mix(scene.getSurfacesRevision());
        blocks.plan({.surfaces = scene.getSurfaces(), .origin = scene.getOrigin(), .listKey = listKey.getValue(), .textureKey = scene.getTexturesRevision(), .lightKey = getLightKey(*world)}, most);
        for (int level = 0; level < VoxelBlocks3D::kLevels; ++level) {
            add(fills, entry, *world, numbers, level, blocks.getFilled(level));
            add(lights, entry, *world, numbers, level, blocks.getLit(level));
        }
    }

    upload();
}

void RadianceVolumes3D::add(std::vector<Run>& runs, const Entry& entry, const LiveProbes3D::World& world, const ViewEffect3D::Voxels::Block& numbers, int level, std::span<const std::int32_t> blocks) {
    const VoxelBlocks3D& held = entry.volume->getBlocks();
    const VoxelBlocks3D::Range covered = held.getCovered(level);
    const math::DVec3& origin = world.scene->getOrigin();
    const double side = held.getBlockSize(level);
    const std::array<double, 3> from{origin.x, origin.y, origin.z};
    const TraceScene3D::Lights& listed = world.scene->getLights(world.lightList);
    Settings settings{.lights = {static_cast<std::int32_t>(listed.first), static_cast<std::int32_t>(listed.count), 0, static_cast<std::int32_t>(listed.surrounding)}};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        settings.corner[axis] = static_cast<float>(static_cast<double>(covered.first[axis]) * side - from[axis]);
        settings.counts[axis] = held.getCounts()[axis] * VoxelBlocks3D::kSide;
        settings.start[axis] = held.wrap(covered.first[axis], axis) * VoxelBlocks3D::kSide;
    }

    settings.corner[3] = static_cast<float>(held.getVoxelSize(level));
    settings.counts[3] = static_cast<std::int32_t>(world.scene->getRoot());
    if (world.sky) {
        settings.skyTurn = world.sky->turn;
        settings.sky = {world.sky->light, 0.0F, world.sky->level, 1.0F};
    }

    while (!blocks.empty()) {
        const std::span<const std::int32_t> taken = blocks.first(std::min(blocks.size(), settings.blocks.size()));
        blocks = blocks.subspan(taken.size());
        std::ranges::copy(taken, settings.blocks.begin());

        const std::size_t slot = bytes.size() / kSlotBytes;
        bytes.resize(bytes.size() + kSlotBytes);
        std::memcpy(bytes.data() + slot * kSlotBytes, &settings, sizeof(settings));
        std::memcpy(bytes.data() + slot * kSlotBytes + kVolumeOffset, &numbers, sizeof(numbers));
        runs.push_back({.entry = &entry, .scene = world.scene, .sky = world.sky ? world.sky->cube : gpu::Device::Image{}, .level = level, .blocks = static_cast<int>(taken.size()), .slot = slot});
    }
}

void RadianceVolumes3D::upload() {
    if (bytes.empty()) {
        return;
    }

    if (!params.isValid() || params.getSize() < bytes.size()) {
        params = device.createBuffer(std::bit_ceil(bytes.size()), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-voxels3d-params", .announcesLoss = false});
    }

    device.writeBuffer(params, 0, bytes);
}

gpu::Device::BufferRange RadianceVolumes3D::getSettings(const Run& run) const noexcept {
    return {.buffer = params.getGpuBuffer(), .offset = run.slot * kSlotBytes};
}

// The blocks take their surfaces first, then every level its light, which reads the smaller levels that the frame before left, and the smaller levels follow at the end, so no level reads what another one wrote in the same frame.
void RadianceVolumes3D::render() {
    if (lights.empty()) {
        return;
    }

    for (const Run& run : lights) {
        run.scene->renderTextures();
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Image white = device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
    const gpu::Device::Sampler linear = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    composer.beginComputePass("haylen-voxels3d");
    if (!fills.empty()) {
        gpu.applyComputePipeline(programs->fill.getPipeline(device));
    }

    for (const Run& run : fills) {
        const RadianceVolume3D::Images& images = run.entry->volume->getImages(run.level);
        gpu::Device::ComputeBindings bindings;
        run.scene->bind(bindings);
        bindings.uniformBuffers[0] = getSettings(run);
        bindings.storageImages[0] = {.image = images.surfaces.get()};
        bindings.storageImages[1] = {.image = images.normals.get()};
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(run.blocks * kGroupsOfBlock, 1, 1);
    }

    gpu.applyComputePipeline(programs->light.getPipeline(device));
    for (const Run& run : lights) {
        const RadianceVolume3D::Images& images = run.entry->volume->getImages(run.level);
        const ViewEffect3D::Voxels voxels = run.entry->volume->getVoxels(run.scene->getOrigin());
        gpu::Device::ComputeBindings bindings;
        run.scene->bind(bindings);
        bindings.uniformBuffers[0] = getSettings(run);
        bindings.uniformBuffers[ViewEffect3D::Voxels::kBlockSlot] = {.buffer = params.getGpuBuffer(), .offset = run.slot * kSlotBytes + kVolumeOffset};
        bindings.textures[0] = run.sky.isValid() ? run.sky : white;
        bindings.samplers[0] = linear;
        bindings.textures[kSurfacesSlot] = images.surfaces.get();
        bindings.textures[kNormalsSlot] = images.normals.get();
        std::ranges::copy(voxels.smaller, bindings.textures.begin() + ViewEffect3D::Voxels::kSmallerSlot);
        bindings.samplers[ViewEffect3D::Voxels::kSamplerSlot] = voxels.sampler;
        bindings.storageImages[0] = {.image = images.light.get()};
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(run.blocks * kGroupsOfBlock, 1, 1);
    }

    gpu.applyComputePipeline(programs->shrink.getPipeline(device));
    for (const Run& run : lights) {
        const RadianceVolume3D::Images& images = run.entry->volume->getImages(run.level);
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[0] = getSettings(run);
        bindings.textures[0] = images.light.get();
        bindings.samplers[0] = linear;
        for (int mipLevel = 0; mipLevel < RadianceVolume3D::kSmallerLevels; ++mipLevel) {
            bindings.storageImages[static_cast<std::size_t>(mipLevel)] = {.image = images.smaller.get(), .mipLevel = mipLevel};
        }

        gpu.applyComputeBindings(bindings);
        gpu.dispatch(run.blocks, 1, 1);
    }

    composer.endComputePass();
    fills.clear();
    lights.clear();
}

std::optional<ViewEffect3D::Voxels> RadianceVolumes3D::find(std::size_t place, const math::DVec3& origin) const {
    const Entry& entry = entries[place];
    if (!shows(entry)) {
        return std::nullopt;
    }

    return entry.volume->getVoxels(origin);
}

const RadianceVolume3D* RadianceVolumes3D::findAround(const RenderWorld3D& world, const math::DVec3& middle, const math::Vec3& size) const noexcept {
    // clang-format off
    const auto found = std::ranges::find_if(entries, [&](const Entry& entry) {
        return entry.world == &world && entry.usedFrame == frame && shows(entry) && entry.volume->holds(middle, size);
    });
    // clang-format on
    return found != entries.end() ? found->volume.get() : nullptr;
}

bool RadianceVolumes3D::isWaiting() const noexcept {
    return std::ranges::any_of(entries, [this](const Entry& entry) { return entry.usedFrame == frame && (entry.state == State::Preparing || (entry.state == State::Working && !entry.volume->getBlocks().isComplete())); });
}

bool RadianceVolumes3D::isWorking() const noexcept {
    return std::ranges::any_of(entries, [this](const Entry& entry) { return entry.usedFrame + 1 >= frame && (entry.state == State::Preparing || (entry.state == State::Working && !entry.volume->getBlocks().isResting())); });
}

std::size_t RadianceVolumes3D::countUntraced() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(entries, [this](const Entry& entry) { return entry.usedFrame == frame && entry.state == State::Untraced; }));
}

void RadianceVolumes3D::forget() noexcept {
    entries.clear();
    fills.clear();
    lights.clear();
    lost = true;
}

} // namespace haylen::graphics3d
