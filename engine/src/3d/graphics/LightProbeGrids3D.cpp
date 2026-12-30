#include "3d/graphics/LightProbeGrids3D.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>
#include <tuple>
#include <utility>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

LightProbeGrids3D::LightProbeGrids3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, LightLayers3D& lightLayers, ProbeTiles3D& places) noexcept : device(graphics), composer(frames), shaders(packages), layers(lightLayers), tiles(places) {}

void LightProbeGrids3D::beginFrame(std::uint64_t value) {
    frame = value;
    rayCount = 0;
    // clang-format off
    std::erase_if(entries, [this](Entry& entry) {
        if (isSeen(entry) || isHeld(entry)) {
            return false;
        }

        releaseLight(entry);
        return true;
    });
    std::erase_if(watches, [this](const Watch& watch) {
        return std::ranges::none_of(entries, [this, &watch](const Entry& entry) { return entry.address == watch.address && isCapturedLive(entry); });
    });
    // clang-format on
    std::erase_if(studios, [this](const Studio& studio) { return studio.usedFrame + kKeptFrames < frame; });
    if (!job) {
        return;
    }

    // A capture that no view looks at any more goes on, so its grid keeps both of its blocks until it ends.
    Entry* entry = find(job->address, job->turn);
    if (entry == nullptr || entry->grid.probes || isFollowing(*entry)) {
        drop();
        return;
    }

    if (job->block && !tiles.use(job->block->tile)) {
        job->block.reset();
    }

    if (entry->block && !tiles.use(entry->block->tile)) {
        entry->block.reset();
    }
}

bool LightProbeGrids3D::isHeld(const Entry& entry) noexcept {
    const std::shared_ptr<const RenderWorld3D> world = entry.world.lock();
    return world && std::ranges::any_of(world->getLightProbeGrids(), [&entry](const RenderWorld3D::LightProbeGrid& held) { return held.turn == entry.turn; });
}

LightProbeGrids3D::Entry* LightProbeGrids3D::find(const RenderWorld3D* world, std::uint64_t turn) noexcept {
    const auto found = std::ranges::find_if(entries, [&](const Entry& entry) { return entry.address == world && entry.turn == turn; });
    return found != entries.end() ? &*found : nullptr;
}

void LightProbeGrids3D::placeLevels(Entry& entry, const math::DVec3& position) noexcept {
    const lighting3d::LightProbeGrid3D& grid = entry.grid;
    const int count = grid.getLevelCount();
    if (count == 1) {
        entry.middles.front() = {.place = position};
        return;
    }

    for (int level = 0; level < count; ++level) {
        Middle& middle = entry.middles[static_cast<std::size_t>(level)];
        const math::Vec3 cell = grid.getLevelCell(level);
        const bool anew = middle.cell != cell;
        middle.cell = cell;
        middle.place.x = follow(middle.place.x, position.x, cell.x, anew);
        middle.place.y = follow(middle.place.y, position.y, cell.y, anew);
        middle.place.z = follow(middle.place.z, position.z, cell.z, anew);
    }
}

double LightProbeGrids3D::follow(double middle, double position, float cell, bool anew) noexcept {
    const auto side = static_cast<double>(cell);
    const double slack = static_cast<double>(lighting3d::LightProbeGrid3D::kLevelSlack) * side;
    return anew || std::abs(position - middle) > slack ? std::round(position / side) * side : middle;
}

LightProbeGrids3D::Light LightProbeGrids3D::makeLight(const Entry& entry, const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held, int level) noexcept {
    const lighting3d::LightProbeGrid3D& grid = held.grid;
    if (grid.getLevelCount() == 1 || !entry.following || entry.following->untraced) {
        return {.position = grid.position, .rotation = getSubject(world, held).rotation, .size = grid.size};
    }

    return {.position = (entry.middles[static_cast<std::size_t>(level)].place - world.getOrigin()).toVec3(), .size = grid.getLevelSize(level), .fadesInside = true};
}

LightProbeGrids3D::Subject LightProbeGrids3D::getSubject(const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held) noexcept {
    const lighting3d::LightProbeGrid3D& grid = held.grid;
    return {
        .place = world.getOrigin() + math::DVec3::fromVec3(grid.position),
        .rotation = grid.getLevelCount() > 1 ? math::Quat::identity() : grid.rotation,
        .size = grid.size,
        .counts = grid.counts,
        .resolution = grid.resolution,
        .bounces = grid.bounces,
        .layers = grid.captureLayers,
        .nearPlane = grid.nearPlane,
        .farPlane = grid.farPlane,
        .clearColor = grid.clearColor,
        .refreshes = held.refreshes,
    };
}

bool LightProbeGrids3D::hasMoved(const Subject& from, const Subject& to) noexcept {
    constexpr double kLeastMove = 1e-3;
    return from.rotation != to.rotation || math::DVec3::distance(from.place, to.place) > kLeastMove;
}

bool LightProbeGrids3D::isDue(const Entry& entry) const noexcept {
    using Update = lighting3d::LightProbeGrid3D::Update;
    if (entry.failed || isRefused(entry) || entry.grid.probes || isFollowing(entry)) {
        return false;
    }

    if (!entry.block || !entry.captured || !entry.captured->isSameBut(entry.subject)) {
        return true;
    }

    const bool waited = clock >= entry.startedAt + static_cast<double>(entry.grid.updateInterval);
    switch (entry.grid.update) {
    case Update::Once:
        return false;
    case Update::Interval:
        return waited;
    case Update::Live:
        return waited && (entry.steadyPasses < kSteadyPasses || hasMoved(*entry.captured, entry.subject));
    case Update::Move:
        return hasMoved(*entry.captured, entry.subject);
    }

    return false;
}

// A capture by an interval goes over its grid once, from the light of the capture before it, so the light goes around one more corner each time. Every other capture goes over it once for each bounce.
void LightProbeGrids3D::startNext() {
    Entry* next = nullptr;
    for (Entry& entry : entries) {
        if (isSeen(entry) && isDue(entry) && !entry.world.expired() && (next == nullptr || std::tuple(entry.block.has_value(), entry.startedAt) < std::tuple(next->block.has_value(), next->startedAt))) {
            next = &entry;
        }
    }

    if (next != nullptr) {
        using Update = lighting3d::LightProbeGrid3D::Update;
        const bool repeats = next->grid.update == Update::Interval || next->grid.update == Update::Live;
        const bool goesOn = repeats && next->block && next->captured && next->captured->isSameBut(next->subject);
        if (!goesOn || hasMoved(*next->captured, next->subject)) {
            next->steadyPasses = 0;
        }

        job = Job{.address = next->address, .turn = next->turn, .subject = next->subject, .startedAt = clock, .passes = goesOn ? 1 : next->subject.bounces};
    }
}

void LightProbeGrids3D::drop() {
    release(job->block);
    job.reset();
}

LightProbeGrids3D::Studio& LightProbeGrids3D::getStudio(int resolution, std::size_t probes) {
    auto studio = std::ranges::find(studios, resolution, &Studio::resolution);
    if (studio == studios.end()) {
        studio = studios.insert(studios.end(), Studio{.resolution = resolution});
    }

    while (studio->faces.size() < probes * kFaces) {
        studio->faces.push_back(device.createRenderTarget(resolution, resolution, {.filter = graphics::Texture::Filter::Linear}, {.colorFormats = {LightLayers3D::kFormat}, .announcesLoss = false}));
    }

    studio->usedFrame = frame;
    return *studio;
}

// The options of the grid that change nothing of its capture, such as the probes of a frame, count as they are now.
std::vector<ProbeFace3D> LightProbeGrids3D::takeFaces(bool whole) {
    std::vector<ProbeFace3D> faces;
    if (!isCapturing()) {
        return faces;
    }

    settle();
    if (!job) {
        startNext();
    }

    Entry* entry = job ? find(job->address, job->turn) : nullptr;
    const std::shared_ptr<RenderWorld3D> world = entry != nullptr ? entry->world.lock() : nullptr;
    if (!world) {
        return faces;
    }

    // The block of a pass takes the room of blocks out of sight, and a grid whose light finds none keeps what it shows and starts again once a block left.
    if (!job->block) {
        job->block = take(job->subject.counts);
        job->next = 0;
        job->batch = 0;
        if (!job->block) {
            entry->refusedAt = tiles.getVacancies();
            drop();
            return faces;
        }
    }

    const std::array<int, 3>& counts = job->subject.counts;
    const auto total = static_cast<std::size_t>(counts[0] * counts[1] * counts[2]);
    if (job->batch == 0) {
        job->batch = std::min(whole ? kMaxBatch : static_cast<std::size_t>(entry->grid.probesPerFrame), total - job->next);
        job->drawn.fill(false);
    }

    const Studio& studio = getStudio(job->subject.resolution, job->batch);
    for (std::size_t index = 0; index < job->batch * kFaces; ++index) {
        if (job->drawn[index]) {
            continue;
        }

        const math::Vec3 offset = lighting3d::LightProbeGrid3D::getProbeOffset(counts, job->subject.size, job->next + index / kFaces);
        faces.push_back({
            .slot = {.owner = ProbeFace3D::Slot::Owner::LightProbeGrid, .index = index},
            .world = world,
            .place = job->subject.place + math::DVec3::fromVec3(job->subject.rotation.rotate(offset)),
            .target = studio.faces[index],
            .nearPlane = job->subject.nearPlane,
            .farPlane = job->subject.farPlane,
            .layers = job->subject.layers,
            .clearColor = job->subject.clearColor,
        });
    }

    return faces;
}

void LightProbeGrids3D::finishFace(std::size_t index, bool waited) noexcept {
    if (job) {
        job->drawn[index] = !waited;
    }
}

// The gathers run before any view of the frame draws, so the next batch draws into the same images in this frame.
void LightProbeGrids3D::settle() {
    if (!job || job->batch == 0 || !job->block || !std::ranges::all_of(std::span(job->drawn).first(job->batch * kFaces), std::identity{})) {
        return;
    }

    Entry* entry = find(job->address, job->turn);
    if (entry == nullptr) {
        return;
    }

    const Studio& studio = getStudio(job->subject.resolution, job->batch);
    for (std::size_t probe = 0; probe < job->batch; ++probe) {
        Gather& gather = gathers.emplace_back(Gather{.block = *job->block, .probe = job->next + probe, .resolution = studio.resolution, .rotation = job->subject.rotation.getInverse()});
        std::ranges::transform(std::span(studio.faces).subspan(probe * kFaces, kFaces), gather.faces.begin(), [](const graphics::RenderTarget& face) { return face.getTexture(); });
    }

    const std::array<int, 3>& counts = job->subject.counts;
    job->next += job->batch;
    job->batch = 0;
    if (job->next == static_cast<std::size_t>(counts[0] * counts[1] * counts[2])) {
        finishPass(*entry);
    }
}

// The next pass fills the block that the views read so far, while they read the light of this one.
void LightProbeGrids3D::finishPass(Entry& entry) {
    std::swap(entry.block, job->block);
    release(entry.maps);
    ++entry.revision;
    entry.steadyPasses = job->steady && !hasMoved(job->subject, entry.subject) ? entry.steadyPasses + 1 : 0;
    job->steady = true;
    job->next = 0;
    --job->passes;
    if (job->passes == 0) {
        entry.captured = job->subject;
        entry.startedAt = job->startedAt;
        drop();
        return;
    }

    if (job->block && job->block->counts != job->subject.counts) {
        release(job->block);
    }
}

void LightProbeGrids3D::fail(std::string_view reason) {
    if (!job) {
        return;
    }

    core::Log::error("A grid of light probes of 3D could not capture its world, so its surfaces take the ambient light of the world: {}", reason);
    if (Entry* entry = find(job->address, job->turn); entry != nullptr) {
        entry->captured = job->subject;
        entry->failed = true;
    }

    drop();
}

std::optional<LightProbeGrids3D::Light> LightProbeGrids3D::request(const std::shared_ptr<RenderWorld3D>& world, const RenderWorld3D::LightProbeGrid& held, int level, bool captures) {
    if (!EnvironmentBaker3D::canBake(device.getGpu().getCapabilities())) {
        return std::nullopt;
    }

    Entry* entry = find(world.get(), held.turn);
    if (!captures) {
        if (entry == nullptr) {
            entry = &entries.emplace_back(Entry{.world = world, .address = world.get(), .turn = held.turn});
        }

        if (entry->grid.update != held.grid.update) {
            disturb(*entry);
        }

        if (entry->grid != held.grid) {
            entry->failed = false;
            entry->refusedAt.reset();
            entry->grid = held.grid;
        }

        entry->seenFrame = frame;
        entry->subject = getSubject(*world, held);
        placeLevels(*entry, entry->subject.place);
        const bool follows = canFollow(device.getGpu().getCapabilities()) && held.grid.update == lighting3d::LightProbeGrid3D::Update::Live && !held.grid.probes;
        if (follows && !entry->following) {
            entry->following.emplace(Following{});
        } else if (!follows && entry->following) {
            releaseWider(*entry->following);
            entry->following.reset();
        }
    }

    // Another block may stand where the block of a grid out of sight was, so a grid asks for its place before anything lands there.
    if (entry != nullptr && entry->block && !tiles.use(entry->block->tile)) {
        entry->block.reset();
        entry->baked.reset();
        entry->failed = false;
    }

    if (entry != nullptr) {
        keep(entry->maps);
        for (Shown& shown : entry->following ? std::span(entry->following->wider) : std::span<Shown>()) {
            keep(shown.block);
            keep(shown.maps);
        }
    }

    if (!captures && entry->grid.probes) {
        followBaked(*entry);
    } else if (!captures && entry->baked) {
        entry->baked.reset();
        entry->captured.reset();
    }

    if (!captures && isFollowing(*entry)) {
        showRays(*entry);
    }

    const Shown shown = entry != nullptr ? getShown(*entry, level) : Shown{};
    if (shown.block) {
        const ProbeTiles3D::Tile& tile = shown.block->tile;
        Light light = makeLight(*entry, *world, held, level);
        light.layer = layers.getPageLayer(tile.page);
        light.x = tile.x;
        light.y = tile.y;
        light.rows = shown.block->rows;
        light.counts = shown.block->counts;
        light.revision = entry->revision;
        if (shown.maps) {
            light.maps = {shown.maps->tile.x, shown.maps->tile.y, shown.maps->perRow, layers.getPageLayer(shown.maps->tile.page)};
        }

        return light;
    }

    const bool capturesItself = captures && level == 0 && entry != nullptr && job && job->address == world.get() && job->turn == held.turn;
    if (!capturesItself) {
        return std::nullopt;
    }

    Light light = makeLight(*entry, *world, held, level);
    light.dark = true;
    return light;
}

std::optional<math::Vec3> LightProbeGrids3D::findCapturedLive(const RenderWorld3D& world) const noexcept {
    const auto found = std::ranges::find_if(entries, [this, &world](const Entry& entry) { return entry.address == &world && isCapturedLive(entry); });
    return found != entries.end() ? std::optional((found->subject.place - world.getOrigin()).toVec3()) : std::nullopt;
}

// A capture sees the world up to its far plane from every probe, so a sphere around the box of the grid holds all of it.
void LightProbeGrids3D::followChanges(const RenderWorld3D& world, std::uint64_t surroundings, core::FunctionRef<std::uint64_t(const Material3D&)> digest) {
    auto watch = std::ranges::find(watches, &world, &Watch::address);
    if (watch == watches.end()) {
        watch = watches.insert(watches.end(), Watch{.address = &world});
    }

    reaches.clear();
    for (const Entry& entry : entries) {
        const math::Vec3 middle = (entry.subject.place - world.getOrigin()).toVec3();
        const bool sees = entry.address == &world && isCapturedLive(entry);
        reaches.push_back({.sphere = {middle, entry.subject.size.getLength() * 0.5F + entry.subject.farPlane}, .layers = sees ? entry.subject.layers : 0U});
    }

    watch->changes.follow(world, surroundings, digest, reaches);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (reaches[index].changed) {
            disturb(entries[index]);
        }
    }
}

void LightProbeGrids3D::disturb(Entry& entry) noexcept {
    entry.steadyPasses = 0;
    if (job && job->address == entry.address && job->turn == entry.turn) {
        job->steady = false;
    }
}

// The first level of a grid stands where the light of a capture does, and the wider ones hold light only while rays gather it.
LightProbeGrids3D::Shown LightProbeGrids3D::getShown(const Entry& entry, int level) noexcept {
    if (level == 0) {
        return {.block = entry.block, .maps = entry.maps};
    }

    const auto place = static_cast<std::size_t>(level - 1);
    return entry.following && !entry.following->untraced && place < entry.following->wider.size() ? entry.following->wider[place] : Shown{};
}

template <typename Placed> void LightProbeGrids3D::keep(std::optional<Placed>& placed) noexcept {
    if (placed && !tiles.use(placed->tile)) {
        placed.reset();
    }
}

void LightProbeGrids3D::followBaked(Entry& entry) {
    const lighting3d::LightProbes3D& probes = *entry.grid.probes;
    if (isRefused(entry) || (entry.block && entry.baked == probes)) {
        return;
    }

    release(entry.maps);
    const std::array<int, 3>& counts = probes.getCounts();
    if (!entry.block || entry.block->counts != counts) {
        release(entry.block);
        entry.block = take(counts);
        if (!entry.block) {
            entry.refusedAt = tiles.getVacancies();
            return;
        }
    }

    // The texels lie in the image as they do in the block, so the copy reads each one at its own place.
    const ProbeTiles3D::Tile& tile = entry.block->tile;
    std::vector<float> texels(static_cast<std::size_t>(tile.width) * static_cast<std::size_t>(tile.height) * 4, 0.0F);
    for (std::size_t probe = 0; probe < probes.getHarmonics().size(); ++probe) {
        // The pages hold the harmonics of the illuminance of a surface, so the shader blends them without a scale for each band.
        std::array<math::Vec3, lighting3d::LightHarmonics3D::kCount> colors = probes.getHarmonics()[probe].colors;
        for (std::size_t index = 0; index < colors.size(); ++index) {
            colors[index] = colors[index] * lighting3d::LightHarmonics3D::kIlluminance[index];
        }

        const float weight = probes.getWeights()[probe];
        const std::array<float, kTexels> alphas{colors[7].x, colors[7].y, colors[7].z, colors[8].x, colors[8].y, colors[8].z, 1.0F};
        const auto [x, y] = getTexel(*entry.block, probe);
        for (int texel = 0; texel < kTexels; ++texel) {
            const auto place = static_cast<std::size_t>(texel);
            const std::size_t first = (static_cast<std::size_t>(y - tile.y) * static_cast<std::size_t>(tile.width) + static_cast<std::size_t>(x - tile.x + texel * counts[0])) * 4;
            const math::Vec3 color = colors[place] * weight;
            texels[first] = color.x;
            texels[first + 1] = color.y;
            texels[first + 2] = color.z;
            texels[first + 3] = alphas[place] * weight;
        }
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(texels))};
    copies.push_back({.tile = tile, .texels = device.createTexture({.width = tile.width, .height = tile.height, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear})});
    entry.baked = probes;
    ++entry.revision;
}

// The probes of one height lie as a rectangle of the x axis across and the z axis down, once for each of the texels of a probe side by side, so one lookup blends four probes. The heights stand over each other in columns.
std::optional<LightProbeGrids3D::Block> LightProbeGrids3D::take(const std::array<int, 3>& counts) {
    const auto [across, up, back] = counts;
    const int rows = std::clamp(std::min(kColumnHeight, tiles.getPageHeight()) / back, 1, up);
    const int columns = (up + rows - 1) / rows;
    const std::optional<ProbeTiles3D::Tile> tile = tiles.take(columns * kTexels * across, rows * back);
    return tile ? std::optional(Block{.tile = *tile, .counts = counts, .rows = rows}) : std::nullopt;
}

// The maps fill a square of the page as far as its sides allow.
std::optional<LightProbeGrids3D::Maps> LightProbeGrids3D::takeMaps(const std::array<int, 3>& counts) {
    const int total = counts[0] * counts[1] * counts[2];
    const int across = std::clamp(static_cast<int>(std::ceil(std::sqrt(static_cast<float>(total)))), 1, tiles.getPageWidth() / ProbeRays3D::kMapSide);
    const std::optional<ProbeTiles3D::Tile> tile = tiles.take(across * ProbeRays3D::kMapSide, (total + across - 1) / across * ProbeRays3D::kMapSide);
    return tile ? std::optional(Maps{.tile = *tile, .perRow = across}) : std::nullopt;
}

void LightProbeGrids3D::release(std::optional<Block>& block) {
    if (block) {
        tiles.release(block->tile);
    }

    block.reset();
}

void LightProbeGrids3D::release(std::optional<Maps>& maps) {
    if (maps) {
        tiles.release(maps->tile);
    }

    maps.reset();
}

void LightProbeGrids3D::releaseLight(Entry& entry) {
    release(entry.block);
    release(entry.maps);
    if (entry.following) {
        releaseWider(*entry.following);
    }
}

void LightProbeGrids3D::releaseWider(Following& following) {
    for (Shown& shown : following.wider) {
        release(shown.block);
        release(shown.maps);
    }

    following.wider.clear();
}

std::array<int, 2> LightProbeGrids3D::getTexel(const Block& block, std::size_t probe) noexcept {
    const auto [across, up, back] = block.counts;
    const int place = static_cast<int>(probe);
    const int height = place / (across * back);
    return {block.tile.x + height / block.rows * kTexels * across + place % across, block.tile.y + height % block.rows * back + place / across % back};
}

bool LightProbeGrids3D::isWaiting() const noexcept {
    // clang-format off
    return EnvironmentBaker3D::canBake(device.getGpu().getCapabilities()) && std::ranges::any_of(entries, [this](const Entry& entry) {
        const auto [across, up, back] = entry.grid.getCounts();
        const bool lit = entry.block || (isFollowing(entry) && entry.following->empty);
        const int probes = across * up * back;
        const bool awaited = isFollowing(entry) ? probes * entry.grid.getLevelCount() <= kMaxAwaitedLiveProbes : probes <= kMaxAwaitedProbes;
        return entry.seenFrame == frame && !lit && !entry.failed && !isRefused(entry) && awaited;
    });
    // clang-format on
}

std::size_t LightProbeGrids3D::countRefused() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(entries, [this](const Entry& entry) { return entry.seenFrame == frame && !entry.block && isRefused(entry); }));
}

bool LightProbeGrids3D::isCapturing() const noexcept {
    return job || std::ranges::any_of(entries, [this](const Entry& entry) { return isSeen(entry) && (isDue(entry) || isGathering(entry)); });
}

void LightProbeGrids3D::forget() noexcept {
    job.reset();
    gathers.clear();
    copies.clear();
    studios.clear();
    lost = true;
    if (rays) {
        rays->begin();
    }

    for (Entry& entry : entries) {
        releaseLight(entry);
        entry.following.reset();
        entry.failed = false;
        entry.refusedAt.reset();
        entry.captured.reset();
        entry.baked.reset();
    }
}

bool LightProbeGrids3D::canFollow(const gpu::Device::Capabilities& capabilities) noexcept {
    return EnvironmentBaker3D::canBake(capabilities) && capabilities.hasStorageBuffers() && TraceScene3D::canTrace(capabilities);
}

bool LightProbeGrids3D::isFollowing(const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held) noexcept {
    const Entry* entry = find(&world, held.turn);
    return entry != nullptr && entry->following.has_value();
}

bool LightProbeGrids3D::isGathering(const Entry& entry) const noexcept {
    if (!isFollowing(entry) || isRefused(entry)) {
        return false;
    }

    const Following& following = *entry.following;
    return following.waits || (following.probes && (!following.probes->isResting() || !hasPlaces(entry)));
}

std::size_t LightProbeGrids3D::countUntraced() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(entries, [this](const Entry& entry) { return entry.seenFrame == frame && entry.following && entry.following->untraced; }));
}

bool LightProbeGrids3D::hasPlaces(const Entry& entry) noexcept {
    const Following& following = *entry.following;
    if (!following.probes || !entry.block || !entry.maps || entry.block->counts != following.probes->getCounts()) {
        return false;
    }

    return following.wider.size() + 1 == static_cast<std::size_t>(following.probes->getLevelCount()) && std::ranges::all_of(following.wider, [](const Shown& shown) { return shown.block && shown.maps; });
}

// A grid keeps what it shows while the rays gather its first light or the light of other counts, and draws the light of every probe again into places that it takes anew for all of its levels.
void LightProbeGrids3D::showRays(Entry& entry) {
    Following& following = *entry.following;
    if (following.empty) {
        releaseLight(entry);
        return;
    }

    if (!following.probes || !following.probes->shows() || isRefused(entry) || hasPlaces(entry)) {
        return;
    }

    releaseLight(entry);
    const std::array<int, 3>& counts = following.probes->getCounts();
    for (int level = 0; level < following.probes->getLevelCount(); ++level) {
        Shown shown{.block = take(counts), .maps = takeMaps(counts)};
        const bool found = shown.block && shown.maps;
        if (level == 0) {
            entry.block = shown.block;
            entry.maps = shown.maps;
        } else {
            following.wider.push_back(shown);
        }

        if (!found) {
            releaseLight(entry);
            entry.refusedAt = tiles.getVacancies();
            return;
        }
    }

    following.probes->touch();
    entry.captured.reset();
    ++entry.revision;
}

void LightProbeGrids3D::planRays(std::span<const LiveProbes3D::World> worlds, const RadianceVolumes3D& volumes, int raysPerFrame, bool first) {
    if (rays) {
        rays->begin();
    }

    lost = lost && isWaiting();
    served.clear();
    for (Entry& entry : entries) {
        if (!entry.following || entry.seenFrame != frame) {
            continue;
        }

        const auto world = std::ranges::find(worlds, entry.address, &LiveProbes3D::World::address);
        if (world == worlds.end()) {
            continue;
        }

        const TraceScene3D::State state = world->scene->getState();
        Following& following = *entry.following;
        following.untraced = state == TraceScene3D::State::Unsupported;
        following.empty = state == TraceScene3D::State::Empty;
        following.waits = state == TraceScene3D::State::Preparing;
        if (!following.untraced && !following.empty && !isRefused(entry) && world->scene->isStanding()) {
            served.emplace_back(&entry, &*world);
        }
    }

    if (served.empty() && !rays) {
        return;
    }

    if (!rays) {
        rays.emplace(device, shaders);
    }

    if (!rays->isReady()) {
        for (const auto& [entry, world] : served) {
            entry->following->waits = true;
        }

        return;
    }

    // clang-format off
    std::ranges::sort(served, {}, [](const auto& place) {
        const Entry& entry = *place.first;
        const int late = entry.following->waitedFrames >= kMostWaitingFrames ? entry.following->waitedFrames : 0;
        return std::tuple(-late, -static_cast<std::int64_t>(entry.grid.priority), entry.following->servedFrame, entry.turn);
    });
    // clang-format on

    const bool hurries = first || lost;
    const int most = hurries ? raysPerFrame * kFirstRays : raysPerFrame;
    std::array<math::DVec3, lighting3d::LightProbeGrid3D::kMaxLevels> middles{};
    for (const auto& [entry, world] : served) {
        std::unique_ptr<LiveProbes3D>& probes = entry->following->probes;
        const int levels = entry->grid.getLevelCount();
        if (!probes || probes->getCounts() != entry->grid.counts || probes->getLevelCount() != levels) {
            probes = std::make_unique<LiveProbes3D>(device, entry->grid.counts, levels);
        }

        std::ranges::transform(entry->middles, middles.begin(), &Middle::place);
        probes->place(entry->grid, middles);
        probes->follow(entry->grid, entry->subject.refreshes, *world, volumes, *rays);
    }

    // The light goes along with every grid in sight, also with one whose scene has yet to take a change.
    for (Entry& entry : entries) {
        LiveProbes3D* probes = entry.seenFrame == frame && entry.following ? entry.following->probes.get() : nullptr;
        if (probes != nullptr && probes->getLevelCount() == entry.grid.getLevelCount()) {
            std::ranges::transform(entry.middles, middles.begin(), &Middle::place);
            probes->place(entry.grid, middles);
            probes->moveLight(*rays);
        }
    }

    for (const auto& [entry, world] : served) {
        const std::unique_ptr<LiveProbes3D>& probes = entry->following->probes;
        const int sent = probes->plan(*rays, most - rayCount, hurries);
        if (sent > 0) {
            rayCount += sent;
            entry->following->servedFrame = frame;
            entry->following->waitedFrames = 0;
            ++entry->revision;
        } else if (!probes->isResting()) {
            ++entry->following->waitedFrames;
        }
    }

    rays->upload();
}

void LightProbeGrids3D::dropRays() noexcept {
    if (!rays) {
        return;
    }

    for (Entry& entry : entries) {
        if (entry.following && entry.following->probes && rays->changes(entry.following->probes->getState())) {
            entry.following->probes.reset();
            entry.following->waits = true;
        }
    }
}

template <typename OpenPage> void LightProbeGrids3D::drawRays(LiveProbes3D& probes, int level, const Block& block, const Maps& maps, const OpenPage& openPage) {
    const LiveProbes3D::Changed changed = probes.takeChanged(level);
    if (changed.isEmpty()) {
        return;
    }

    const ProbeTiles3D::Tile& light = block.tile;
    openPage(light.page);
    rays->drawLight(composer, probes.getState(), {.x = light.x, .y = light.y, .width = light.width, .height = light.height, .rows = block.rows, .counts = block.counts, .first = probes.getFirst(level), .start = probes.getStart(level)});

    const ProbeTiles3D::Tile& sight = maps.tile;
    const int perRow = maps.perRow;
    const int firstRow = changed.first / perRow;
    openPage(sight.page);
    rays->drawSight(composer, probes.getState(), {.x = sight.x, .y = sight.y, .width = sight.width, .height = sight.height, .rows = perRow, .counts = block.counts, .first = probes.getFirst(level), .start = probes.getStart(level)}, firstRow, (changed.end + perRow - 1) / perRow - firstRow);
}

// A frame may plan the last light of a capture and draw no view, so the light waits for the next one, and a grid that left meanwhile gave its block back.
void LightProbeGrids3D::render() {
    if (rays) {
        rays->trace(composer);
    }

    // clang-format off
    std::erase_if(copies, [this](const Copy& copy) { return !tiles.use(copy.tile); });
    std::erase_if(gathers, [this](const Gather& gather) { return !tiles.use(gather.block.tile); });
    const auto showsRays = [this](const Entry& entry) { return isFollowing(entry) && hasPlaces(entry) && entry.following->probes->shows(); };
    // clang-format on
    const bool drawsRays = std::ranges::any_of(entries, [&showsRays](const Entry& entry) { return showsRays(entry) && entry.following->probes->hasChanged(); });
    if (gathers.empty() && copies.empty() && !drawsRays) {
        return;
    }

    if (!shader) {
        shader = shaders.get("probe3d");
    }

    std::optional<int> open;
    // clang-format off
    const auto openPage = [&](int page) {
        if (open == page) {
            return;
        }

        if (open) {
            composer.endPass();
        }

        const gpu::Device::ColorAttachment target{.image = layers.getImage(), .layer = layers.getPageLayer(page), .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
        composer.beginPass({.colors = std::span(&target, 1), .label = "haylen-light-probes3d-pass"});
        open = page;
    };
    // clang-format on
    for (const Copy& copy : copies) {
        openPage(copy.tile.page);
        draw(copy);
    }

    for (const Gather& gather : gathers) {
        openPage(gather.block.tile.page);
        draw(gather);
    }

    for (Entry& entry : entries) {
        if (!showsRays(entry)) {
            continue;
        }

        LiveProbes3D& probes = *entry.following->probes;
        for (int level = 0; level < probes.getLevelCount(); ++level) {
            const Shown shown = getShown(entry, level);
            drawRays(probes, level, *shown.block, *shown.maps, openPage);
        }
    }

    composer.endPass();
    copies.clear();
    gathers.clear();
}

void LightProbeGrids3D::draw(const Copy& copy) {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{static_cast<float>(copy.tile.x), static_cast<float>(copy.tile.y), static_cast<float>(copy.tile.width), static_cast<float>(copy.tile.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(ScreenPass3D::getPipeline(composer, *shader, kCopyProgram, LightLayers3D::kFormat, gpu::Device::ColorMask::All));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = copy.texels.getResource()->getImage();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> corner{pixels.x, pixels.y, 0.0F, 0.0F};
    gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
    gpu.applyUniforms(0, std::as_bytes(std::span(corner)));
    gpu.draw(0, 3, 1);
}

// Each lookup between four texels of a face reads their middle, so half the side of the face in lookups sees every texel.
void LightProbeGrids3D::draw(const Gather& gather) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(composer, *shader, kGatherProgram, LightLayers3D::kFormat, gpu::Device::ColorMask::All);
    gpu::Device::Bindings bindings;
    std::ranges::transform(gather.faces, bindings.textures.begin(), [](const graphics::Texture& face) { return face.getResource()->getImage(); });
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    const auto [x, y] = getTexel(gather.block, gather.probe);
    for (int texel = 0; texel < kTexels; ++texel) {
        const math::Rect2D pixel{static_cast<float>(x + texel * gather.block.counts[0]), static_cast<float>(y), 1.0F, 1.0F};
        gpu.applyViewport(pixel);
        gpu.applyScissor(pixel);
        gpu.applyPipeline(pipeline);
        gpu.applyBindings(bindings);

        constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
        const GatherBlock block{.turn = {gather.rotation.x, gather.rotation.y, gather.rotation.z, gather.rotation.w}, .settings = {static_cast<float>(texel), static_cast<float>(gather.resolution / 2), 0.0F, 0.0F}};
        gpu.applyUniforms(1, std::as_bytes(std::span(kTurn)));
        gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
    }
}

} // namespace haylen::graphics3d
