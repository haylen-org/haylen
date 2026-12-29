#include "3d/graphics/ReflectionProbes3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <span>
#include <tuple>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

ReflectionProbes3D::ReflectionProbes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, EnvironmentBaker3D& baker, LightLayers3D& lightLayers, ProbeTiles3D& places) noexcept : device(graphics), composer(frames), shaders(packages), environments(baker), layers(lightLayers), tiles(places) {}

void ReflectionProbes3D::beginFrame(std::uint64_t value) {
    frame = value;
    followsQuality = false;
    folds.clear();
    // clang-format off
    std::erase_if(entries, [this](Entry& entry) {
        if (isSeen(entry) || isHeld(entry)) {
            return false;
        }

        releaseTile(entry);
        return true;
    });
    // clang-format on
    std::erase_if(studios, [this](const Studio& studio) { return studio.usedFrame + kKeptFrames < frame; });
    if (job && find(job->address, job->turn) == nullptr) {
        job.reset();
    }
}

bool ReflectionProbes3D::isHeld(const Entry& entry) noexcept {
    const std::shared_ptr<const RenderWorld3D> world = entry.world.lock();
    return world && std::ranges::any_of(world->getReflectionProbes(), [&entry](const RenderWorld3D::ReflectionProbe& reflection) { return reflection.turn == entry.turn; });
}

ReflectionProbes3D::Entry* ReflectionProbes3D::find(const RenderWorld3D* world, std::uint64_t turn) noexcept {
    const auto found = std::ranges::find_if(entries, [&](const Entry& entry) { return entry.address == world && entry.turn == turn; });
    return found != entries.end() ? &*found : nullptr;
}

ReflectionProbes3D::Subject ReflectionProbes3D::getSubject(const RenderWorld3D& world, const RenderWorld3D::ReflectionProbe& reflection) noexcept {
    const lighting3d::ReflectionProbe3D& probe = reflection.probe;
    return {
        .place = world.getOrigin() + math::DVec3::fromVec3(probe.getCapturePosition()),
        .resolution = probe.resolution,
        .layers = probe.captureLayers,
        .nearPlane = probe.nearPlane,
        .farPlane = probe.farPlane,
        .clearColor = probe.clearColor,
        .refreshes = reflection.refreshes,
    };
}

// A place moves by less than a millimeter when the origin of its world does, so only a longer way counts as a move.
bool ReflectionProbes3D::isDue(const Entry& entry) const noexcept {
    using Update = lighting3d::ReflectionProbe3D::Update;
    if (entry.failed || entry.refusedAt || entry.probe.environment) {
        return false;
    }

    if (!entry.captured || !entry.captured->isSameBut(entry.subject)) {
        return true;
    }

    constexpr double kLeastMove = 1e-3;
    switch (entry.probe.update) {
    case Update::Once:
        return false;
    case Update::Interval:
        return clock >= entry.startedAt + static_cast<double>(entry.probe.updateInterval);
    case Update::Move:
        return math::DVec3::distance(entry.captured->place, entry.subject.place) > kLeastMove;
    case Update::Sky:
        return !entry.captured->sky.isNear(entry.subject.sky);
    }

    return false;
}

void ReflectionProbes3D::startNext() {
    const Entry* next = nullptr;
    for (const Entry& entry : entries) {
        if (isSeen(entry) && isDue(entry) && !entry.awaitsSky && !entry.world.expired() && (next == nullptr || std::tuple(entry.ready, entry.startedAt) < std::tuple(next->ready, next->startedAt))) {
            next = &entry;
        }
    }

    if (next != nullptr) {
        job = Job{.address = next->address, .turn = next->turn, .subject = next->subject, .startedAt = clock};
    }
}

ReflectionProbes3D::Studio& ReflectionProbes3D::getStudio(int resolution) {
    auto studio = std::ranges::find(studios, resolution, &Studio::resolution);
    if (studio == studios.end()) {
        studio = studios.insert(studios.end(), Studio{.resolution = resolution});
        for (graphics::RenderTarget& face : studio->faces) {
            face = device.createRenderTarget(resolution, resolution, {.filter = graphics::Texture::Filter::Linear}, {.colorFormats = {EnvironmentBaker3D::kFormat}, .announcesLoss = false});
        }

        // The programs of the bake compile while the faces draw.
        lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Faces, .ambient = lighting3d::Environment3D::Ambient::Color, .ambientColor = math::Color::black(), .resolution = resolution};
        std::ranges::transform(studio->faces, options.faces.begin(), [](const graphics::RenderTarget& face) { return face.getTexture(); });
        studio->environment = lighting3d::Environment3D::create(options);
        static_cast<void>(environments.isCompiling(*studio->environment));
    }

    studio->usedFrame = frame;
    return *studio;
}

// The options of the probe that change nothing of its capture, such as the faces of a frame, count as they are now.
std::vector<ProbeFace3D> ReflectionProbes3D::takeFaces(bool whole, int facesPerFrame) {
    std::vector<ProbeFace3D> faces;
    if (!isCapturing()) {
        return faces;
    }

    if (!job) {
        startNext();
    }

    const Entry* entry = job ? find(job->address, job->turn) : nullptr;
    const std::shared_ptr<RenderWorld3D> world = entry != nullptr ? entry->world.lock() : nullptr;
    if (!world) {
        return faces;
    }

    followsQuality = !entry->probe.facesPerFrame;
    const Studio& studio = getStudio(job->subject.resolution);
    const std::size_t most = whole ? kFaces : static_cast<std::size_t>(entry->probe.facesPerFrame.value_or(facesPerFrame));
    for (std::size_t index = 0; index < kFaces && faces.size() < most; ++index) {
        if (!job->drawn[index]) {
            faces.push_back({
                .slot = {.owner = ProbeFace3D::Slot::Owner::ReflectionProbe, .index = index},
                .world = world,
                .place = job->subject.place,
                .target = studio.faces[index],
                .nearPlane = job->subject.nearPlane,
                .farPlane = job->subject.farPlane,
                .layers = job->subject.layers,
                .clearColor = job->subject.clearColor,
            });
        }
    }

    return faces;
}

void ReflectionProbes3D::finishFace(std::size_t index, bool waited) noexcept {
    if (job) {
        job->drawn[index] = !waited;
    }
}

void ReflectionProbes3D::fail(std::string_view reason) {
    if (!job) {
        return;
    }

    core::Log::error("A reflection probe of 3D could not capture its world, so its surfaces mirror the environment: {}", reason);
    if (Entry* entry = find(job->address, job->turn); entry != nullptr) {
        entry->captured = job->subject;
        entry->failed = true;
    }

    job.reset();
}

// The faces drew in frames before this one, so the bake of this frame reads them whole, once its programs compiled. Every capture draws into the same images, so the baker bakes them again although the options of the environment stay the same.
void ReflectionProbes3D::prepare() {
    if (!job || !std::ranges::all_of(job->drawn, std::identity{})) {
        return;
    }

    Entry* entry = find(job->address, job->turn);
    Studio& studio = getStudio(job->subject.resolution);
    if (entry != nullptr && environments.isCompiling(*studio.environment)) {
        return;
    }

    const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(*studio.environment, {}, frame);
    if (entry != nullptr && bake) {
        environments.refresh(*studio.environment);
        entry->captured = job->subject;
        entry->startedAt = job->startedAt;
        entry->source.reset();
        land(*entry, *bake, studio.resolution, math::Quat::identity(), 1.0F);
    }

    job.reset();
}

std::optional<ReflectionProbes3D::Light> ReflectionProbes3D::request(const std::shared_ptr<RenderWorld3D>& world, const RenderWorld3D::ReflectionProbe& reflection) {
    Entry* entry = find(world.get(), reflection.turn);
    if (entry == nullptr) {
        entry = &entries.emplace_back(Entry{.world = world, .address = world.get(), .turn = reflection.turn});
    }

    if (entry->probe != reflection.probe) {
        entry->failed = false;
        entry->refusedAt.reset();
        entry->probe = reflection.probe;
    }

    // A probe that lost its place to another one while no view saw it, or that found no room before a block left, captures again or takes its environment again.
    const bool lost = entry->tile && !tiles.use(*entry->tile);
    const bool findsRoom = entry->refusedAt && *entry->refusedAt != tiles.getVacancies();
    if (lost || findsRoom) {
        entry->tile.reset();
        entry->ready = false;
        entry->refusedAt.reset();
        entry->captured.reset();
        entry->source.reset();
    }

    entry->seenFrame = frame;
    entry->awaitsSky = world->getEnvironment() && environments.isCompiling(*world->getEnvironment());
    const Sky seen = entry->subject.sky;
    entry->subject = getSubject(*world, reflection);
    if (entry->probe.update == lighting3d::ReflectionProbe3D::Update::Sky && !entry->probe.environment) {
        entry->subject.sky = findSky(*world, reflection.probe.getCapturePosition(), seen);
    }

    if (entry->probe.environment) {
        followEnvironment(*entry, *world);
    } else if (entry->source) {
        entry->source.reset();
        entry->captured.reset();
    }

    if (!entry->ready) {
        return std::nullopt;
    }

    return Light{.layer = layers.getPageLayer(entry->tile->page), .x = entry->tile->x, .y = entry->tile->y, .side = entry->tile->height, .levels = countLevels(entry->tile->height), .revision = entry->revision};
}

// The time alone starts no capture, and neither does a light that is still on its way. No view waits for the sky that a probe asks for.
ReflectionProbes3D::Sky ReflectionProbes3D::findSky(const RenderWorld3D& world, math::Vec3 place, const Sky& seen) {
    Sky sky{.turn = world.getEnvironmentRotation(), .bodies = SkyBodies3D::find(world)};
    const std::optional<lighting3d::Environment3D>& environment = world.getEnvironment();
    if (!environment) {
        return sky;
    }

    sky.id = environment->getId();
    sky.version = environment->getVersion();
    const SkySight3D sight = SkySight3D::find(world, environment->getOptions(), place, sky.turn);
    if (const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(*environment, sight, frame)) {
        environments.excuse(*environment, sight, frame);
        const bool same = seen.id == sky.id && seen.version == sky.version;
        const bool settles = bake->follows || bake->pending;
        sky.revision = same && settles ? seen.revision : bake->steadyRevision;
    }

    return sky;
}

// The baker keeps the cubes of an environment only while something asks for it, so a probe stops asking once its light holds the whole of it. The sky of an atmosphere changes with the sun and that of a shader with the sun and the time, so a probe goes on asking for them.
void ReflectionProbes3D::followEnvironment(Entry& entry, const RenderWorld3D& world) {
    const lighting3d::Environment3D& environment = *entry.probe.environment;
    const math::Quat turn = entry.probe.turnsEnvironment ? entry.probe.rotation : math::Quat::identity();
    const bool same = entry.source && entry.source->id == environment.getId() && entry.source->version == environment.getVersion() && entry.source->turn == turn;
    const lighting3d::Environment3D::Options& options = environment.getOptions();
    const bool followsWorld = options.sky == lighting3d::Environment3D::Sky::Atmosphere || options.sky == lighting3d::Environment3D::Sky::Shader;
    if (entry.failed || entry.refusedAt || (same && entry.source->complete && !followsWorld)) {
        return;
    }

    const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(environment, SkySight3D::find(world, options, entry.probe.position), frame);
    // A probe that shows the environment already waits for the end of a blend, whose frames would each filter its light again.
    if (!bake || (bake->blends && entry.source)) {
        return;
    }

    const Source source{.id = environment.getId(), .version = environment.getVersion(), .revision = bake->revision, .complete = bake->complete, .turn = turn};
    if (entry.source == source) {
        return;
    }

    const bool landed = same && entry.source->revision == source.revision;
    entry.source = source;
    if (!landed) {
        const math::Quat rotation = options.sky == lighting3d::Environment3D::Sky::Atmosphere ? math::Quat::identity() : options.rotation.getNormalized();
        land(entry, *bake, options.resolution, turn * rotation, bake->reflectionIntensity);
    }
}

void ReflectionProbes3D::land(Entry& entry, const EnvironmentBaker3D::Bake& bake, int cubeSide, const math::Quat& rotation, float intensity) {
    const std::optional<ProbeTiles3D::Tile> tile = place(entry, std::min(cubeSide, lighting3d::ReflectionProbe3D::kMaxResolution));
    if (!tile) {
        entry.refusedAt = tiles.getVacancies();
        return;
    }

    entry.ready = true;
    ++entry.revision;
    folds.push_back({.tile = *tile, .cube = bake.cube, .cubeLevels = bake.levels, .cubeSide = cubeSide, .rotation = rotation, .intensity = intensity});
}

// The block of a probe is one and a half times as wide as its first level, which leaves half its width beside it for the smaller ones. A capture goes on out of sight, where another block may take the place of its probe before its light lands.
std::optional<ProbeTiles3D::Tile> ReflectionProbes3D::place(Entry& entry, int resolution) {
    const int wanted = std::min(2 * resolution, getLargestSide());
    const bool held = entry.tile && tiles.use(*entry.tile);
    if (held && entry.tile->height <= wanted) {
        // A smaller block than the probe asks for stays until a larger one finds room, so it never calls the probes that wait for room.
        for (int side = wanted; side > entry.tile->height; side /= 2) {
            if (const std::optional<ProbeTiles3D::Tile> larger = tiles.resize(*entry.tile, side + side / 2, side)) {
                entry.tile = larger;
            }
        }

        return entry.tile;
    }

    releaseTile(entry);
    for (int side = wanted; side >= kSmallestSide && !entry.tile; side /= 2) {
        entry.tile = tiles.take(side + side / 2, side);
    }

    return entry.tile;
}

int ReflectionProbes3D::getLargestSide() const noexcept {
    return static_cast<int>(std::bit_floor(static_cast<unsigned>(std::min(tiles.getPageHeight(), tiles.getPageWidth() * 2 / 3))));
}

void ReflectionProbes3D::releaseTile(Entry& entry) {
    if (entry.tile) {
        tiles.release(*entry.tile);
    }

    entry.tile.reset();
    entry.ready = false;
}

bool ReflectionProbes3D::isWaiting() const noexcept {
    return EnvironmentBaker3D::canBake(device.getGpu().getCapabilities()) && std::ranges::any_of(entries, [this](const Entry& entry) { return entry.seenFrame == frame && !entry.ready && !entry.failed && !entry.refusedAt; });
}

std::size_t ReflectionProbes3D::countReduced() const noexcept {
    // clang-format off
    return static_cast<std::size_t>(std::ranges::count_if(entries, [this](const Entry& entry) {
        const int resolution = entry.probe.environment ? entry.probe.environment->getOptions().resolution : entry.captured.value_or(entry.subject).resolution;
        return entry.seenFrame == frame && entry.ready && entry.tile->height < 2 * std::min(resolution, lighting3d::ReflectionProbe3D::kMaxResolution);
    }));
    // clang-format on
}

bool ReflectionProbes3D::isCapturing() const noexcept {
    return EnvironmentBaker3D::canBake(device.getGpu().getCapabilities()) && (job || std::ranges::any_of(entries, [this](const Entry& entry) { return isSeen(entry) && isDue(entry); }));
}

void ReflectionProbes3D::forget() noexcept {
    job.reset();
    folds.clear();
    studios.clear();
    for (Entry& entry : entries) {
        entry.ready = false;
        entry.failed = false;
        entry.refusedAt.reset();
        entry.captured.reset();
        entry.source.reset();
    }
}

// The levels of the reflection cube of a face as large as half the side, the count that the baker gives a cube.
int ReflectionProbes3D::countLevels(int side) noexcept {
    return std::max(std::countr_zero(static_cast<unsigned>(side)) - 3, 2);
}

void ReflectionProbes3D::render() {
    for (const Fold& fold : folds) {
        draw(fold);
    }

    folds.clear();
}

// Each level takes its corner of the block, as `haylen_probe_level` of the shader library reads it, and the level of the cube of its roughness, or the one whose texels are half as large as its own where the cube is larger, which one lookup blends.
void ReflectionProbes3D::draw(const Fold& fold) {
    if (!shader) {
        shader = shaders.get("probe3d");
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(composer, *shader, kProgram, LightLayers3D::kFormat, gpu::Device::ColorMask::All);
    const int levels = countLevels(fold.tile.height);
    const float finest = std::log2(static_cast<float>(fold.cubeSide) / static_cast<float>(fold.tile.height));
    const math::Quat turn = fold.rotation.getInverse();
    const gpu::Device::ColorAttachment target{.image = layers.getImage(), .layer = layers.getPageLayer(fold.tile.page), .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&target, 1), .label = "haylen-reflection-probe3d-pass"});
    for (int level = 0; level < levels; ++level) {
        const int side = fold.tile.height >> level;
        const int x = fold.tile.x + (level > 0 ? fold.tile.height : 0);
        const int y = fold.tile.y + (level > 0 ? fold.tile.height - 2 * side : 0);
        const math::Rect2D pixels{static_cast<float>(x), static_cast<float>(y), static_cast<float>(side), static_cast<float>(side)};
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);
        gpu.applyPipeline(pipeline);

        gpu::Device::Bindings bindings;
        bindings.textures[0] = fold.cube;
        bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
        gpu.applyBindings(bindings);

        constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
        const float rough = static_cast<float>(level * (fold.cubeLevels - 1)) / static_cast<float>(levels - 1);
        const LevelBlock block{.place = {pixels.x, pixels.y, pixels.width, std::max(rough, finest)}, .turn = {turn.x, turn.y, turn.z, turn.w}, .light = {fold.intensity, 0.0F, 0.0F, 0.0F}};
        gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
        gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
    }

    composer.endPass();
}

} // namespace haylen::graphics3d
