#include "3d/graphics/ShadowMaps3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>
#include <string_view>

#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

void ShadowMaps3D::beginShadows() {
    localDrawn = false;
    localShadowsWait = false;
    preparedShadowsWait = false;
    if (shadowImages.shadowAtlas.isValid() && shared.frame - castFrame > kIdleFrames) {
        releaseImages();
    }
}

// The images of the shadows take the most memory of a scene of 3D, so they never outlive it for long, and the next view that casts shadows makes them again and draws every tile.
void ShadowMaps3D::releaseImages() {
    shadowImages.shadowAtlas = {};
    momentsScratch = {};
    shadowPyramids = {};
    shadowCache.forgetDrawn();
    lightLayers.releaseShadows();
}

void ShadowMaps3D::forgetShadows() {
    shadowsHeld = 0;
}

void ShadowMaps3D::endShadows() {
    shadowsHeld = 0;
}

void ShadowMaps3D::resizeAgain() {
    shadowMapSize = 0;
}

// The lights of the view that cast shadows take tiles of the shadow atlas: the first directional light its cascades, and each spot light a tile and each point light six, which the shadow cache places once every view planned, while the others light without shadows. The lights block keeps the first tile of each light plus 1 in the third number of its extras, 0 for a light without shadows and for a sun without a caster in reach, whose cascades nothing draws and nothing reads.
void ShadowMaps3D::planShadows(ViewState3D& view, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    const Camera3D& sight = ViewState3D::getSightCamera(view);
    planner.begin(view.shadows, sight, shared.getPlannedQuality(view).shadows, shared.getShadowShares(view));
    view.shadowLights = 0;
    view.shadowsCut = 0;
    if (view.comingLights != 0 && !view.lightTraits.maps) {
        return;
    }

    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!ViewState3D::throwsShadows(view, light) || light.shadowMethod != lighting3d::Light3D::ShadowMethod::Map) {
            continue;
        }

        ++view.shadowLights;
        if (!shared.deviceSupport.getShadowFormat()) {
            continue;
        }

        float& first = view.lightRecords[index].extra[2];
        const auto place = static_cast<std::uint32_t>(view.lightCandidates[index].place);
        const auto height = static_cast<float>(view.tile.height);
        switch (light.type) {
        case lighting3d::Light3D::Type::Directional:
            view.shadowsCut += view.shadows.sun ? 1 : 0;
            first = planner.addSun(view.shadows, *view.world, sight, view.planningProjection, view.grouped ? sight.getViewMatrix() : view.viewMatrix, light);
            break;
        case lighting3d::Light3D::Type::Spot:
            first = planner.addSpot(view.shadows, place, index, light, view.planningViewProjection, sight.getUp(), height);
            view.shadowsCut += first == 0.0F ? 1 : 0;
            break;
        case lighting3d::Light3D::Type::Point:
            first = planner.addPoint(view.shadows, place, index, light, view.planningViewProjection, sight.getUp(), height);
            view.shadowsCut += first == 0.0F ? 1 : 0;
            break;
        case lighting3d::Light3D::Type::Ambient:
        case lighting3d::Light3D::Type::Hemisphere:
        case lighting3d::Light3D::Type::Rectangle:
        case lighting3d::Light3D::Type::Disk:
            break;
        }
    }
}

// The tiles of spot and point lights that the views asked for take their places in the cache, which prepares each of them on the job system, and the shadows block of each view takes what the cache holds for its tiles. A light whose tiles found no room lights its view without shadows.
void ShadowMaps3D::cacheShadows() {
    shadowCache.begin(shared.quality.shadows);
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        ViewState3D& view = shared.views[index];
        const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
        for (ShadowPlanner3D::Request& request : view.shadows.requests) {
            const lighting3d::Light3D& light = lights[request.light];
            request.entry = shadowCache.request({.world = view.world.get(), .light = request.light, .face = request.face}, light, view.buffer, request.texels, light.shadowMapSize ? 1.0F : view.shadows.shares.local);
        }
    }

    shadowCache.place();

    // clang-format off
    shared.jobs.parallelFor(0, shadowCache.getEntries().size(), 1, [this](std::size_t begin, std::size_t end) {
        for (std::size_t entry = begin; entry < end; ++entry) {
            shadowCache.prepare(entry);
        }
    });
    // clang-format on

    // A light whose tiles found no room lights without shadows in the view that planned it and in the views of its group, which took its lights. The digest of a tile, which changes with its casters, joins the digests of the views that read it, so a view stops holding still when its shadows draw again.
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        ViewState3D& view = shared.views[index];
        std::optional<std::size_t> cut;
        for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
            if (request.entry) {
                const ShadowCache3D::Entry& entry = entries[shadowCache.getPlaced(*request.entry)];
                ShadowPlanner3D::setSlot(view.shadows.block, request.slot, entry.slot);
                for (std::size_t other = 0; other < shared.viewCount; ++other) {
                    if (shared.views[other].leader == index) {
                        shared.views[other].digest = ViewState3D::fold(shared.views[other].digest, entry.digest);
                    }
                }

                continue;
            }

            // The faces of a point light ask one after the other, so the light counts once.
            view.shadowsCut += cut != request.index ? 1U : 0U;
            cut = request.index;
            for (std::size_t other = 0; other < shared.viewCount; ++other) {
                if (shared.views[other].leader == index) {
                    shared.views[other].lightRecords[request.index].extra[2] = 0.0F;
                }
            }
        }
    }

    for (WorldBuffer3D& buffer : shared.buffers) {
        buffer.shadowStream.clear();
    }

    localCasters.resize(entries.size());
    localTransparent.resize(entries.size());
    localViews.resize(entries.size());
    localComplete.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const ShadowCache3D::Entry& entry = entries[index];
        std::vector<DrawItem3D>& casters = localCasters[index];
        std::vector<DrawItem3D>& transparent = localTransparent[index];
        casters.clear();
        transparent.clear();
        if (!entry.isDirty()) {
            ++shared.stats.shadowTilesCached;
            continue;
        }

        // A tile draws through the first view of its world that shows it, or the first that prepares it, and the runs of its casters take their records in the stream of the shadows of the world, so the streams of the views keep their places while the tiles stay.
        std::size_t owner = 0;
        while (shared.views[owner].buffer != entry.buffer) {
            ++owner;
        }

        for (std::size_t view = owner; shared.views[owner].prepares && view < shared.viewCount; ++view) {
            owner = shared.views[view].buffer == entry.buffer && !shared.views[view].prepares ? view : owner;
        }

        const RenderWorld3D::Instances instances = entry.key.world->getInstances();
        const math::Frustum3D frustum = math::Frustum3D::fromMatrix(entry.tile.viewProjection, shared.depth.depthRange);
        RecordStream3D& stream = shared.buffers[entry.buffer].shadowStream;
        stream.casts.clear();
        stream.castRanges.clear();
        for (const ShadowPlanner3D::Caster& caster : entry.tile.casters) {
            viewCulling.addCaster(casters, stream, caster, frustum, instances);
        }

        for (const ShadowPlanner3D::Caster& caster : entry.tile.transparent) {
            viewCulling.addCaster(transparent, stream, caster, frustum, instances);
        }

        viewCulling.joinRuns(casters, shared.buffers[entry.buffer].shadowStream, instances, true);
        viewCulling.joinRuns(transparent, shared.buffers[entry.buffer].shadowStream, instances, true);
        localViews[index] = owner;
    }
}

// The shadow maps take the texels of the quality, or the most that a light in the worlds of the views asks for, before the views plan. They grow with such a light at once and shrink only once the quality changes, so a light that comes and goes never makes the atlas again in every frame. An atlas of another size leaves with the frame, and the first frame that reads the new one draws every tile again.
void ShadowMaps3D::resizeShadows() {
    int size = std::max(shadowMapSize, shared.quality.shadows.mapSize);
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        if (shared.views[index].leader != index) {
            continue;
        }

        for (const lighting3d::Light3D& light : shared.views[index].world->getLights()) {
            const bool casts = light.visible && light.castsShadows && light.shadowMethod == lighting3d::Light3D::ShadowMethod::Map;
            size = std::max(size, casts ? light.shadowMapSize.value_or(0) : 0);
        }
    }

    if (size == shadowMapSize) {
        return;
    }

    shadowMapSize = size;
    const int before = planner.getAtlasWidth();
    planner.resize(size);
    if (planner.getAtlasWidth() != before) {
        shadowImages.shadowAtlas = {};
    }
}

// The atlas and its sampler, which compares depths by the direction of depth and blends the comparisons of four texels where the format takes it, are made the first time a view casts shadows. A device that samples no depth format draws its views without shadows, one without half floats that it filters softens the shadows of its lights by the percentage-closer filter alone, and one without the transmittance map casts the shadows of transmissive surfaces into the atlas and none of blended ones.
void ShadowMaps3D::prepareShadows() {
    const bool planned = std::ranges::any_of(std::span(shared.views).first(shared.viewCount), [](const ViewState3D& view) { return view.shadows.hasTiles(); });
    if (planned && !shadowImages.shadowAtlas.isValid()) {
        shadowImages.shadowAtlas = shared.device.createAttachment({.width = planner.getAtlasWidth(), .height = planner.getAtlasHeight(), .format = *shared.deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-shadows3d"}, "3D shadow maps");
        prepareShadowSampler();
    }

    if (planned) {
        castFrame = shared.frame;
        shared.prepareScreenTexels();
    }

    noteShadows();
}

// The views of a group camera share the plan of the shadows of the view leading them, whose lights count once.
void ShadowMaps3D::noteShadows() {
    std::size_t lights = 0;
    std::size_t cut = 0;
    std::size_t refused = 0;
    std::size_t translucent = 0;
    std::size_t caustics = 0;
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ViewState3D& view = shared.views[index];
        if (view.leader != index) {
            continue;
        }

        lights += view.shadowLights;
        cut += view.shadowsCut;
        refused += view.shadows.momentsRefused;
        translucent += view.shadows.hasTiles() ? view.blendedDraws + view.transmissiveDraws : 0;
        for (const ShadowPlanner3D::Tile& tile : std::span(view.shadows.cascades).first(view.shadows.cascadeCount)) {
            caustics += countCaustics(tile, view.world->getInstances());
        }
    }

    for (const ShadowCache3D::Entry& entry : shadowCache.getEntries()) {
        caustics += countCaustics(entry.tile, entry.key.world->getInstances());
    }

    if (!shared.deviceSupport.getShadowFormat()) {
        shared.degradations.add(Degradation3D::Kind::Shadows, lights, shared.deviceSupport.getReason(Degradation3D::Kind::Shadows));
        return;
    }

    const bool blends = shared.device.getGpu().getCapabilities().getFormat(*shared.deviceSupport.getShadowFormat()).compareFilter;
    shared.degradations.add(Degradation3D::Kind::ShadowsCut, cut, "The shadow atlas holds the shadow maps of one directional light and of a bounded number of spot and point lights in a 3D view, so the lights past them light without shadows. Turn \"castsShadows\" off on the lights whose shadows matter least.");
    shared.degradations.add(Degradation3D::Kind::ShadowAtlas, planner.isReduced() ? lights : 0, shared.deviceSupport.getReason(Degradation3D::Kind::ShadowAtlas), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::ShadowTiles, shadowCache.getReducedCount(), "The spot and point lights in sight ask for more texels than the shadow atlas holds, so the largest of their shadow maps draw at a smaller size.", core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::ShadowEdges, blends ? 0 : lights, shared.deviceSupport.getReason(Degradation3D::Kind::ShadowEdges), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::ShadowFilter, refused, shared.deviceSupport.getReason(Degradation3D::Kind::ShadowFilter));
    shared.degradations.add(Degradation3D::Kind::ShadowTransmittance, planner.drawsTransmittance() ? 0 : translucent, shared.deviceSupport.getReason(Degradation3D::Kind::ShadowTransmittance));
    shared.degradations.add(Degradation3D::Kind::Caustics, caustics, shared.deviceSupport.getReason(Degradation3D::Kind::Caustics));
}

// The transparent casters of a tile whose materials focus caustics on a device whose tier draws none.
std::size_t ShadowMaps3D::countCaustics(const ShadowPlanner3D::Tile& tile, const RenderWorld3D::Instances& instances) const {
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        return 0;
    }

    // clang-format off
    return static_cast<std::size_t>(std::ranges::count_if(tile.transparent, [&instances](const ShadowPlanner3D::Caster& caster) {
        const std::uint32_t slot = instances.meshes[caster.place].getSubmeshes(caster.level)[caster.submesh].material;
        return DrawItem3D::getMaterial(instances.materials[caster.place], slot).getOptions().caustics;
    }));
    // clang-format on
}

// The transmittance map and the moments lie over the shadow atlas at a size of their own, so a tile reads them at the texture coordinates of its depths, as the first two layers of the light, which stay from the first frame on in which a light takes soft shadows or a variance filter or a tile has transparent casters. The lit surfaces read the transmittance map only in the tiles whose transparent casters drew their part of it. The records of the reflection probes name the layers after them, so the frame asks for them before it writes any.
void ShadowMaps3D::prepareShadowLayers() {
    static_assert(CasterDrawer3D::kTransmittanceFormat == LightLayers3D::kFormat && CasterDrawer3D::kMomentsFormat == LightLayers3D::kFormat);
    bool moments = false;
    bool transparent = false;
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ShadowPlanner3D::Plan& plan = shared.views[index].shadows;
        moments = moments || plan.moments || plan.pcss;
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            transparent = transparent || !plan.cascades[cascade].transparent.empty();
        }
    }

    for (const ShadowCache3D::Entry& entry : shadowCache.getEntries()) {
        transparent = transparent || !entry.tile.transparent.empty();
    }

    if (moments || transparent) {
        lightLayers.requireShadows();
    }
}

// The comparison sampler of the shadows, which filters the comparisons of the nearest texels where the format of the atlas lets it.
void ShadowMaps3D::prepareShadowSampler() {
    if (shadowImages.shadowSampler.isValid()) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const bool filters = gpu.getCapabilities().getFormat(*shared.deviceSupport.getShadowFormat()).compareFilter;
    const gpu::Device::Filter filter = filters ? gpu::Device::Filter::Linear : gpu::Device::Filter::Nearest;
    const gpu::Device::CompareFunction compare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual;
    shadowImages.shadowSampler = shared.device.makeSampler({.minification = filter, .magnification = filter, .compare = compare, .label = "haylen-shadows3d"});
}

// The tiles of spot and point lights draw before the first view reads the atlas, and each view then draws the cascades of its sun: a cascade of depths clears to the farthest depth and takes its casters in a pass that keeps the other tiles, or clears the whole atlas when the cache holds no tile, the cascades of soft shadows then build their pyramids, a cascade of moments draws its moments, blurs them into its tile of the atlas of the moments and draws its part of the transmittance map while its moments wait in the images of its side, and then the transparent casters of the cascades of depths draw their parts of the transmittance map, whose caustics read the depths of the cascades. The views of a group camera read the cascades that the view leading them drew, while the atlas still holds them.
void ShadowMaps3D::drawShadows(ViewState3D& view) {
    drawLocalShadows();
    const ViewState3D& leader = shared.views[view.leader];
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    if (plan.cascadeCount == 0 || !plan.sunCasts || shadowsHeld == view.leader + 1) {
        return;
    }

    shadowsHeld = view.leader + 1;
    const std::size_t waited = shared.pipelineWaits.getCount();
    drawCascades(leader);
    cascadesWait = shared.pipelineWaits.getCount() > waited;
}

void ShadowMaps3D::drawCascades(const ViewState3D& leader) {
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    if (DrawItem3D::isMoments(plan.cascades[0].filter)) {
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            drawMoments(plan.cascades[cascade], leader.casters[cascade], leader, leader.stream);
            drawMomentsTransmittance(plan.cascades[cascade], leader.transparentCasters[cascade], leader, leader.stream);
            ++shared.stats.shadowTiles;
        }

        return;
    }

    const bool keeps = !shadowCache.getEntries().empty();
    const gpu::Device::DepthStencilAttachment atlas{.image = shadowImages.shadowAtlas.getResource()->getImage(), .depthLoad = keeps ? gpu::Device::Load::Keep : gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    shared.composer.beginPass({.depthStencil = atlas, .label = "haylen-shadows3d-pass"});
    ++shared.stats.passes;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        if (keeps) {
            clearTile(plan.cascades[cascade].pixels);
        }

        drawCasters(plan.cascades[cascade], leader.casters[cascade], leader, leader.stream, false);
        ++shared.stats.shadowTiles;
    }

    shared.composer.endPass();
    const bool soft = plan.cascades[0].filter == lighting3d::Light3D::ShadowFilter::Pcss;
    if (soft && !isPreparingShadowPyramids()) {
        shadowPyramidTiles.clear();
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            shadowPyramidTiles.push_back(&plan.cascades[cascade]);
        }

        drawShadowPyramids(shadowPyramidTiles);
    }

    drawCascadeTransmittance(leader);
}

// The cascades with transparent casters draw their parts of the transmittance map in one pass that keeps the tiles of spot and point lights there.
void ShadowMaps3D::drawCascadeTransmittance(const ViewState3D& leader) {
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    const bool transparent = std::ranges::any_of(std::span(plan.cascades.data(), plan.cascadeCount), [](const ShadowPlanner3D::Tile& tile) { return !tile.transparent.empty(); });
    if (!transparent) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-pass"});
    ++shared.stats.passes;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        if (!plan.cascades[cascade].transparent.empty()) {
            drawTransmittance(plan.cascades[cascade], leader.transparentCasters[cascade], leader, leader.stream);
        }
    }

    shared.composer.endPass();
}

// Whether every caster of the tile at the index drew since the count of the waiting draws was `before`. The casters that wait in a tile that only a preparation reads hold that preparation alone, so their count leaves the frame.
bool ShadowMaps3D::keepsTile(std::size_t index, const TileWaits& before) {
    if (shared.pipelineWaits.getLeftOut() == before.leftOut) {
        return true;
    }

    if (shared.views[localViews[index]].prepares) {
        preparedShadowsWait = true;
        shared.pipelineWaits.restore(before.count);
    }

    return false;
}

// The tiles of the cache that changed since they last drew draw once in a frame, before the first view reads the atlas, through the first view of their world, with the runs of their casters in the stream of the shadows of the world: the tiles of depths in one pass that keeps the others, then the pyramids of those of soft shadows, the tiles of moments one by one, each with its part of the transmittance map while its moments wait in the images of its side, and then the parts of the transmittance map of the other tiles with transparent casters, whose caustics read the depths of their tiles.
void ShadowMaps3D::drawLocalShadows() {
    if (localDrawn) {
        return;
    }

    localDrawn = true;
    const std::size_t waited = shared.pipelineWaits.getCount();
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    const bool depths = std::ranges::any_of(entries, [](const ShadowCache3D::Entry& entry) { return entry.isDirty() && !DrawItem3D::isMoments(entry.tile.filter); });
    if (depths) {
        const gpu::Device::DepthStencilAttachment atlas{.image = shadowImages.shadowAtlas.getResource()->getImage(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
        shared.composer.beginPass({.depthStencil = atlas, .label = "haylen-shadows3d-tiles-pass"});
        ++shared.stats.passes;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const ShadowCache3D::Entry& entry = entries[index];
            if (!entry.isDirty() || DrawItem3D::isMoments(entry.tile.filter)) {
                continue;
            }

            const TileWaits before{.count = shared.pipelineWaits.getCount(), .leftOut = shared.pipelineWaits.getLeftOut()};
            clearTile(entry.tile.pixels);
            drawCasters(entry.tile, localCasters[index], shared.views[localViews[index]], shared.buffers[entry.buffer].shadowStream, false);
            localComplete[index] = keepsTile(index, before) ? 1U : 0U;
            ++shared.stats.shadowTiles;
        }

        shared.composer.endPass();
        drawLocalPyramids();
    }

    for (std::size_t index = 0; index < entries.size(); ++index) {
        const ShadowCache3D::Entry& entry = entries[index];
        if (entry.isDirty() && DrawItem3D::isMoments(entry.tile.filter)) {
            const TileWaits before{.count = shared.pipelineWaits.getCount(), .leftOut = shared.pipelineWaits.getLeftOut()};
            drawMoments(entry.tile, localCasters[index], shared.views[localViews[index]], shared.buffers[entry.buffer].shadowStream);
            drawMomentsTransmittance(entry.tile, localTransparent[index], shared.views[localViews[index]], shared.buffers[entry.buffer].shadowStream);
            localComplete[index] = keepsTile(index, before) ? 1U : 0U;
            ++shared.stats.shadowTiles;
        }
    }

    const bool transparent = std::ranges::any_of(entries, [](const ShadowCache3D::Entry& entry) { return entry.isDirty() && !DrawItem3D::isMoments(entry.tile.filter) && !entry.tile.transparent.empty(); });
    if (transparent) {
        const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
        shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-tiles-pass"});
        ++shared.stats.passes;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const ShadowCache3D::Entry& entry = entries[index];
            if (entry.isDirty() && !DrawItem3D::isMoments(entry.tile.filter) && !entry.tile.transparent.empty()) {
                const TileWaits before{.count = shared.pipelineWaits.getCount(), .leftOut = shared.pipelineWaits.getLeftOut()};
                drawTransmittance(entry.tile, localTransparent[index], shared.views[localViews[index]], shared.buffers[entry.buffer].shadowStream);
                localComplete[index] = keepsTile(index, before) && localComplete[index] != 0 ? 1U : 0U;
            }
        }

        shared.composer.endPass();
    }

    // A tile whose casters waited for their pipelines, in the atlas or in the transmittance map, stays as it was, so the next frame draws it again.
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].isDirty() && localComplete[index] != 0) {
            shadowCache.markDrawn(index);
        }
    }

    localShadowsWait = shared.pipelineWaits.getCount() > waited;
}

// A tile whose pyramid waits for its pipelines is not complete, so it draws again in the next frame.
void ShadowMaps3D::drawLocalPyramids() {
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    shadowPyramidTiles.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const ShadowCache3D::Entry& entry = entries[index];
        if (!entry.isDirty() || entry.tile.filter != lighting3d::Light3D::ShadowFilter::Pcss) {
            continue;
        }

        const TileWaits before{.count = shared.pipelineWaits.getCount(), .leftOut = shared.pipelineWaits.getLeftOut()};
        if (!isPreparingShadowPyramids()) {
            shadowPyramidTiles.push_back(&entry.tile);
            continue;
        }

        localComplete[index] = keepsTile(index, before) && localComplete[index] != 0 ? 1U : 0U;
    }

    drawShadowPyramids(shadowPyramidTiles);
}

// A tile of the atlas clears to the farthest depth through one triangle over it that writes that depth everywhere, since its pass keeps the other tiles.
void ShadowMaps3D::clearTile(const math::Rect2D& pixels) {
    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const gpu::Device::Pipeline pipeline = casterDrawer.getTilesPipeline(false);
    if (shared.leavesOut(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu.applyBindings({});
    const ClearBlock block{.depth = {math::Mat4::getDepthEnds(shared.depth.depthRange, shared.depth.reversedDepth).second, 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
}

// Draws the casters of a tile with the projection of its light, into its tile of the atlas, or into the image of the moments of its side, where the casters write the moments of their depths.
void ShadowMaps3D::drawCasters(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream, bool moments) {
    gpu::Device& gpu = shared.device.getGpu();
    const float side = planner.getLayerPixels(tile.pixels).width;
    const math::Rect2D pixels = moments ? math::Rect2D{0.0F, 0.0F, side, side} : tile.pixels;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);

    CasterDrawer3D::CasterPass pass{.format = *shared.deviceSupport.getShadowFormat(), .samples = 1, .label = "haylen-shadow3d", .view = &view, .stream = &stream, .viewBlock = view.block, .instances = view.world->getInstances(), .alphaNoise = std::max(view.alphaNoise, 0.0F), .shadows = true};
    pass.viewBlock.viewProjection = tile.viewProjection.values;
    if (moments) {
        const float exponential = tile.filter == lighting3d::Light3D::ShadowFilter::Evsm ? 1.0F : 0.0F;
        pass.moments = CasterDrawer3D::MomentsBlock{.light = tile.momentsLight, .settings = {exponential, shared.depth.reversedDepth ? 1.0F : 0.0F, 0.0F, 0.0F}};
    }

    for (const DrawItem3D& caster : casters) {
        casterDrawer.drawCaster(pass, caster);
    }
}

// The transparent casters of a tile draw into its part of the transmittance map, at its pixels there, which clears to white and the farthest depth first: each multiplies the colors there by the light it lets through and keeps the depth of the nearest one.
void ShadowMaps3D::drawTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream) {
    gpu::Device& gpu = shared.device.getGpu();
    const math::Rect2D pixels = planner.getLayerPixels(tile.pixels);
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const gpu::Device::Pipeline pipeline = casterDrawer.getWhitePipeline();
    if (shared.leavesOut(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu.applyBindings({});
    const ClearBlock block{.depth = {math::Mat4::getDepthEnds(shared.depth.depthRange, shared.depth.reversedDepth).second, 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;

    CasterDrawer3D::CasterPass pass{.format = CasterDrawer3D::kTransmittanceFormat, .samples = 1, .label = "haylen-transmittance3d", .view = &view, .stream = &stream, .viewBlock = view.block, .instances = view.world->getInstances(), .shadows = true, .transmittance = true};
    pass.viewBlock.viewProjection = tile.viewProjection.values;

    // The caustics of the modern tier read the depths of the tile, or the first moment of a tile of a variance filter, which its moments still hold unblurred in the images of its side.
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        pass.caustics = makeCausticsBlock(tile);
        pass.causticsMoments = DrawItem3D::isMoments(tile.filter) ? getMomentsScratch(static_cast<int>(pixels.width)).moments.get() : shared.blackTexel.get();
    }

    for (const DrawItem3D& caster : casters) {
        casterDrawer.drawCaster(pass, caster);
    }
}

// The parts of the transmittance map of a tile of a variance filter draw in a pass of their own right after its moments, which the next tile of its side draws over.
void ShadowMaps3D::drawMomentsTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream) {
    if (tile.transparent.empty()) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-moments-pass"});
    ++shared.stats.passes;
    drawTransmittance(tile, casters, view, stream);
    shared.composer.endPass();
}

// The block of the caustics of a tile: its projection, the matrix that takes a place of the tile with a depth that the atlas keeps back to the world, the depths of the near and far planes of the tile in the atlas, which keeps depths from 0 to 1 whatever the range of depth of the device, with the texels of the atlas along a texel of the transmittance map, the light of its moments, and where the depths behind its casters come from: 0 for the atlas, or 1 and 2 for the first moment of the variance and the exponential variance filters, with the first pixel of the tile in the transmittance map, which its moments lie at the start of their images from.
CasterDrawer3D::CausticsBlock ShadowMaps3D::makeCausticsBlock(const ShadowPlanner3D::Tile& tile) const {
    const math::Mat4 world = tile.viewProjection.getInverse() * math::Mat4::depthRangeConversion(math::Mat4::DepthRange::ZeroToOne, shared.depth.depthRange);
    const math::Rect2D pixels = planner.getLayerPixels(tile.pixels);
    const float nearDepth = shared.depth.reversedDepth ? 1.0F : 0.0F;
    const float source = !DrawItem3D::isMoments(tile.filter) ? 0.0F : (tile.filter == lighting3d::Light3D::ShadowFilter::Evsm ? 2.0F : 1.0F);
    return {.clip = tile.viewProjection.values, .world = world.values, .depths = {nearDepth, 1.0F - nearDepth, planner.getLayerRatio(), 0.0F}, .light = tile.momentsLight, .source = {source, 0.0F, pixels.x, pixels.y}};
}

// The moments of a tile draw at its side in the layers of the light into the images of that side, which clear to the moments of the farthest depth, blur across into the second image and blur down into the tile of the atlas of the moments, whose pass keeps the other tiles. The blur down reads its pixels from the first pixel of the tile in the rows of the device, which count from the top of the image or from its bottom.
void ShadowMaps3D::drawMoments(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream) {
    const math::Rect2D placed = planner.getLayerPixels(tile.pixels);
    const int side = static_cast<int>(placed.width);
    const MomentsScratch& scratch = getMomentsScratch(side);
    const bool exponential = tile.filter == lighting3d::Light3D::ShadowFilter::Evsm;
    const float positive = std::exp(kEvsmExponent);
    const float negative = std::exp(-kEvsmExponent);
    const math::Color farthest = exponential ? math::Color{positive, positive * positive, -negative, negative * negative} : math::Color{1.0F, 1.0F, 0.0F, 0.0F};
    const gpu::Device::ColorAttachment color{.image = scratch.moments.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = farthest};
    const gpu::Device::DepthStencilAttachment casterDepth{.image = scratch.depth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = casterDepth, .label = "haylen-moments3d-pass"});
    ++shared.stats.passes;
    drawCasters(tile, casters, view, stream, true);
    shared.composer.endPass();

    const auto size = static_cast<float>(side);
    blurMoments(scratch.moments.get(), scratch.blurred.get(), 0, {0.0F, 0.0F, size, size}, {1.0F, 0.0F, tile.blur, exponential ? 0.0F : 1.0F}, {0.0F, 0.0F});
    blurMoments(scratch.blurred.get(), lightLayers.getImage(), LightLayers3D::kMomentsLayer, placed, {0.0F, 1.0F, tile.blur, exponential ? 0.0F : 1.0F}, {placed.x, placed.y});
}

// One pass of the blur writes the pixels of the destination at its layer, keeping the rest of the layers over the atlas, and each pixel reads the pixels of the source around its place past the first pixel of the destination. The settings hold the step between lookups, the radius and 1 for the moments of the variance filter, whose two parts of each moment the blur adds and splits again.
void ShadowMaps3D::blurMoments(gpu::Device::Image source, gpu::Device::Image destination, int layer, const math::Rect2D& pixels, const std::array<float, 4>& settings, std::array<float, 2> origin) {
    gpu::Device& gpu = shared.device.getGpu();
    const bool atlas = destination == lightLayers.getImage();
    const gpu::Device::ColorAttachment color{.image = destination, .layer = layer, .load = atlas ? gpu::Device::Load::Keep : gpu::Device::Load::DontCare, .store = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-moments3d-blur-pass"});
    ++shared.stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const gpu::Device::Pipeline pipeline = casterDrawer.getTilesPipeline(true);
    if (shared.leavesOut(pipeline)) {
        shared.composer.endPass();
        return;
    }

    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[0] = source;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const ViewOutput3D::TurnBlock turn{.turn = {ViewImages3D::kIdentity[0], ViewImages3D::kIdentity[1], ViewImages3D::kIdentity[4], ViewImages3D::kIdentity[5]}};
    const BlurBlock block{.settings = settings, .origin = {origin[0], origin[1], 0.0F, 0.0F}};
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    shared.composer.endPass();
}

// Each side of a tile of moments, from the smallest one to a quarter of the layers of the light, keeps its images from its first tile on.
ShadowMaps3D::MomentsScratch& ShadowMaps3D::getMomentsScratch(int size) {
    const int smallest = planner.getLayerWidth() / kMomentsAcrossLayers;
    const auto place = static_cast<std::size_t>(std::countr_zero(static_cast<unsigned>(size)) - std::countr_zero(static_cast<unsigned>(smallest)));
    MomentsScratch& scratch = momentsScratch.at(place);
    if (scratch.moments.isValid()) {
        return scratch;
    }

    scratch.moments = shared.device.makeImage({.width = size, .height = size, .format = CasterDrawer3D::kMomentsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-moments3d-casters"});
    scratch.depth = shared.device.makeImage({.width = size, .height = size, .format = *shared.deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-moments3d-depth"});
    scratch.blurred = shared.device.makeImage({.width = size, .height = size, .format = CasterDrawer3D::kMomentsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-moments3d-blurred"});
    return scratch;
}

// The pyramids of the tiles of soft shadows, which all lie in one half of the atlas, build together in four passes: the first level from the depths of the atlas into one image, the second and the third from it into the other, the last two from the third back into the first image, and the whole pyramids into the layer of the moments, which keeps the rest of what it holds. The two images keep a pyramid at the place of its tile in the half, squeezed to half of its height, since a pyramid takes the upper half of its tile.
void ShadowMaps3D::drawShadowPyramids(std::span<const ShadowPlanner3D::Tile* const> tiles) {
    if (tiles.empty()) {
        return;
    }

    const int across = planner.getLayerHeight();
    for (graphics::GpuObject<gpu::Device::Image>& image : shadowPyramids) {
        if (!image.isValid()) {
            image = shared.device.makeImage({.width = across, .height = across / 2, .format = CasterDrawer3D::kMomentsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-shadows3d-pyramid"});
        }
    }

    const gpu::Device::Image even = shadowPyramids[0].get();
    const gpu::Device::Image odd = shadowPyramids[1].get();
    const auto half = static_cast<float>(across);
    const float texels = 2.0F * planner.getLayerRatio();
    // clang-format off
    const auto place = [half](const math::Rect2D& pixels) {
        return math::Rect2D{std::fmod(pixels.x, half), pixels.y * 0.5F, pixels.width * 0.5F, pixels.width * 0.5F};
    };
    const auto placeLevel = [](const math::Rect2D& first, int level) {
        const float side = std::ldexp(first.width, -level);
        return math::Rect2D{first.x + first.width, first.y + first.width - 2.0F * side, side, side};
    };
    const auto drawLevel = [&](gpu::Device::Image image, const math::Rect2D& from, const math::Rect2D& into) {
        const ShadowPyramidBlock block{.source = {from.x, from.y, from.width / into.width, 0.0F}, .origin = {into.x, into.y, 0.0F, 0.0F}};
        drawShadowPyramid(ShadowPyramidPass::Blocks, into, block, std::span(&image, 1));
    };
    // clang-format on

    beginShadowPyramids(even, gpu::Device::Load::DontCare);
    const gpu::Device::Image atlas = shadowImages.shadowAtlas.getResource()->getImage();
    for (const ShadowPlanner3D::Tile* tile : tiles) {
        const math::Rect2D first = place(planner.getLayerPixels(tile->pixels));
        const ShadowPyramidBlock block{.source = {tile->pixels.x, tile->pixels.y, texels, 0.0F}, .origin = {first.x, first.y, 0.0F, 0.0F}, .reach = tile->reach};
        drawShadowPyramid(ShadowPyramidPass::Depths, first, block, std::span(&atlas, 1));
    }

    shared.composer.endPass();
    beginShadowPyramids(odd, gpu::Device::Load::DontCare);
    for (const ShadowPlanner3D::Tile* tile : tiles) {
        const math::Rect2D first = place(planner.getLayerPixels(tile->pixels));
        drawLevel(even, first, placeLevel(first, 1));
        drawLevel(even, first, placeLevel(first, 2));
    }

    shared.composer.endPass();
    beginShadowPyramids(even, gpu::Device::Load::Keep);
    for (const ShadowPlanner3D::Tile* tile : tiles) {
        const math::Rect2D first = place(planner.getLayerPixels(tile->pixels));
        drawLevel(odd, placeLevel(first, 2), placeLevel(first, 3));
        drawLevel(odd, placeLevel(first, 2), placeLevel(first, 4));
    }

    shared.composer.endPass();
    beginShadowPyramids(lightLayers.getImage(), gpu::Device::Load::Keep, LightLayers3D::kMomentsLayer);
    const std::array<gpu::Device::Image, 2> both{even, odd};
    for (const ShadowPlanner3D::Tile* tile : tiles) {
        const math::Rect2D placed = planner.getLayerPixels(tile->pixels);
        const math::Rect2D first = place(placed);
        const ShadowPyramidBlock block{.source = {first.x, first.y, first.width, 0.0F}, .origin = {placed.x, placed.y, 0.0F, 0.0F}};
        drawShadowPyramid(ShadowPyramidPass::Whole, {placed.x, placed.y, placed.width, first.width}, block, both);
    }

    shared.composer.endPass();
}

bool ShadowMaps3D::isPreparingShadowPyramids() {
    bool preparing = false;
    for (const ShadowPyramidPass pass : {ShadowPyramidPass::Depths, ShadowPyramidPass::Blocks, ShadowPyramidPass::Whole}) {
        const bool waits = shared.leavesOut(getShadowPyramidPipeline(pass));
        preparing = preparing || waits;
    }

    return preparing;
}

void ShadowMaps3D::beginShadowPyramids(gpu::Device::Image image, gpu::Device::Load load, int layer) {
    const gpu::Device::ColorAttachment color{.image = image, .layer = layer, .load = load, .store = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-shadows3d-pyramid-pass"});
    ++shared.stats.passes;
}

void ShadowMaps3D::drawShadowPyramid(ShadowPyramidPass pass, const math::Rect2D& pixels, const ShadowPyramidBlock& block, std::span<const gpu::Device::Image> images) {
    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getShadowPyramidPipeline(pass));

    gpu::Device::Bindings bindings;
    std::ranges::copy(images, bindings.textures.begin());
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    // Only the first level turns depths into distances, so the blocks of the other passes hold no numbers for it.
    const std::size_t size = pass == ShadowPyramidPass::Depths ? sizeof(ShadowPyramidBlock) : offsetof(ShadowPyramidBlock, reach);
    const ViewOutput3D::TurnBlock turn{.turn = {ViewImages3D::kIdentity[0], ViewImages3D::kIdentity[1], ViewImages3D::kIdentity[4], ViewImages3D::kIdentity[5]}};
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)).first(size));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
}

gpu::Device::Pipeline ShadowMaps3D::getShadowPyramidPipeline(ShadowPyramidPass pass) {
    const auto key = static_cast<std::uint64_t>(pass);
    if (const gpu::Device::Pipeline found = casterDrawer.getTilesShader()->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::string_view name = pass == ShadowPyramidPass::Depths ? "shadowtiles3d_depths" : (pass == ShadowPyramidPass::Blocks ? "shadowtiles3d_blocks" : "shadowtiles3d_pyramid");
    const gpu::Device::ColorTarget color{.format = CasterDrawer3D::kMomentsFormat};
    const graphics::Shader::Program& program = casterDrawer.getTilesShader()->getProgram(shared.device, name);
    return casterDrawer.getTilesShader()->keepPipeline(key, shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-shadows3d-pyramid"}));
}

} // namespace haylen::graphics3d
