#include "3d/graphics/ViewLights3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/LightCulling3D.hpp"
#include "3d/graphics/LightsBlock3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "3d/graphics/SkyLights3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

// A spot light gives the cosine of its outer angle and the scale that takes the cosines of its cone from 0 at the outer angle to 1 at the inner one, which grows without bound as the angles meet, so the cone ends at a hard edge. A hemisphere light gives its ground color times its intensity, and a directional light half of the angle between the middle and the edge of its source, by which the source widens a highlight.
std::array<float, 4> ViewLights3D::getLightExtra(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept {
    if (light.profile) {
        const std::optional<std::size_t> profile = world.findLightProfile(*light.profile);
        return {static_cast<float>(profile.value_or(0) + 1), packProfileWidth(light.widthAxis), 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Spot) {
        const float outer = std::cos(light.outerConeAngle);
        const float spread = std::cos(light.innerConeAngle) - outer;
        const float scale = spread > 0.0F ? 1.0F / spread : std::numeric_limits<float>::max();
        return {outer, scale, 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Hemisphere) {
        lighting3d::Light3D below = light;
        below.color = light.groundColor;
        const math::Color ground = below.getLinearColor();
        return {ground.r * light.intensity, ground.g * light.intensity, ground.b * light.intensity, 0.0F};
    }

    if (light.type == lighting3d::Light3D::Type::Point) {
        return {0.0F, 0.0F, 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Directional) {
        return {light.sourceAngle * 0.25F, 0.0F, 0.0F, 0.0F};
    }

    if (light.isArea()) {
        const math::Vec3 across = light.widthAxis * (light.size.x * 0.5F);
        return {across.x, across.y, across.z, light.size.y * 0.5F};
    }

    return {};
}

// The radius of the source of a point or spot light in whole millimeters, above the channel that shares its number.
float ViewLights3D::packSource(float radius) noexcept {
    return std::round(std::min(radius, kMaxPackedSource) * 1000.0F) * static_cast<float>(kSourceStep);
}

int ViewLights3D::getChannel(const LightRecord3D& record) noexcept {
    return static_cast<int>(record.extra[3]) % kSourceStep;
}

// The width axis of a light with a profile in one float, which holds two whole numbers of 12 bits of the octahedral encoding of the axis exactly.
float ViewLights3D::packProfileWidth(const math::Vec3& axis) noexcept {
    const float sum = std::abs(axis.x) + std::abs(axis.y) + std::abs(axis.z);
    float x = axis.x / sum;
    float y = axis.y / sum;
    if (axis.z < 0.0F) {
        const float foldedX = (1.0F - std::abs(y)) * (x >= 0.0F ? 1.0F : -1.0F);
        const float foldedY = (1.0F - std::abs(x)) * (y >= 0.0F ? 1.0F : -1.0F);
        x = foldedX;
        y = foldedY;
    }

    const float high = std::round((x * 0.5F + 0.5F) * 4095.0F);
    const float low = std::round((y * 0.5F + 0.5F) * 4095.0F);
    return high * 4096.0F + low;
}

void ViewLights3D::loadClusters() {
    if (shared.deviceSupport.listsLights()) {
        clustersShader = shared.shaders.get("clusters3d");
        clustersShader->prepare(shared.device);
    }
}

// The table splits into its two layers of floats, the inverse matrices and the amplitudes, which lit surfaces blend between the cells themselves, so the table takes no texture unit of their own: a storage buffer on the modern tier, and the first rows of the data image of each view on the portable tier.
void ViewLights3D::loadLtcTable() {
    const std::span<const std::uint8_t> table = core::EmbeddedFiles::getLtcTable();
    constexpr std::size_t kCells = static_cast<std::size_t>(kLtcSide) * kLtcSide;
    constexpr std::size_t kCellHalves = 8;
    ltcCells.assign(kCells * kCellHalves, 0.0F);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        for (std::size_t half = 0; half < kCellHalves; ++half) {
            std::uint16_t bits = 0;
            std::memcpy(&bits, table.data() + (cell * kCellHalves + half) * sizeof(bits), sizeof(bits));
            const std::size_t layer = half / 4;
            ltcCells[(layer * kCells + cell) * 4 + half % 4] = math::HalfFloat::toFloat(bits);
        }
    }

    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        ltcBuffer = shared.device.createBuffer(std::as_bytes(std::span(ltcCells)), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-ltc3d-table"});
    }

    shared.linearSampler = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
}

// A view shows the decals whose boxes it can see within their distance, at most `kMaxViewDecals`: those that cover the most of it by the size of their box over their distance, in the order they lie over each other, and counts the others as cut. Every tile of a capture and every view of a group takes the same decals.
void ViewLights3D::chooseDecals(ViewState3D& view) const {
    const std::span<const RenderWorld3D::Decal> decals = view.picks ? std::span<const RenderWorld3D::Decal>{} : view.world->getDecals();
    view.decals.clear();
    view.decalsCut = 0;
    view.receiverLayers = 0;
    if (decals.empty()) {
        return;
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, shared.depth.depthRange);
    const math::Vec3 eye = ViewState3D::getSightCamera(view).position;
    for (std::uint32_t place = 0; place < decals.size(); ++place) {
        const RenderWorld3D::DecalOptions& decal = decals[place].options;
        const float distance = math::Vec3::distance(decal.position, eye);
        if (!decal.visible || decal.layers == 0 || decal.color.a == 0.0F || distance >= decal.maxDistance) {
            continue;
        }

        const float radius = decal.size.getLength() * 0.5F;
        if (frustum.classify(math::Sphere3D{.center = decal.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float left = decal.maxDistance - distance;
        const float share = left < decal.fadeDistance ? left / decal.fadeDistance : 1.0F;
        view.decals.push_back({.place = place, .share = share, .cover = radius / std::max(distance, radius), .order = decal.order, .turn = decals[place].turn});
    }

    // clang-format off
    if (view.decals.size() > RenderWorld3D::kMaxViewDecals) {
        view.decalsCut = view.decals.size() - RenderWorld3D::kMaxViewDecals;
        std::ranges::nth_element(view.decals, view.decals.begin() + static_cast<std::ptrdiff_t>(RenderWorld3D::kMaxViewDecals), [](const ViewState3D::DecalCandidate& lhs, const ViewState3D::DecalCandidate& rhs) {
            return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
        });
        view.decals.resize(RenderWorld3D::kMaxViewDecals);
    }

    std::ranges::sort(view.decals, [](const ViewState3D::DecalCandidate& lhs, const ViewState3D::DecalCandidate& rhs) {
        return lhs.order != rhs.order ? lhs.order < rhs.order : lhs.turn < rhs.turn;
    });
    // clang-format on

    for (const ViewState3D::DecalCandidate& candidate : view.decals) {
        const std::uint32_t layers = decals[candidate.place].options.layers;
        view.receiverLayers |= layers != AppliedState3D::kEveryLayer ? layers : 0U;
    }
}

int ViewLights3D::getBoxLevels(const lighting3d::LightProbeGrid3D& grid) const noexcept {
    return LightProbeGrids3D::getLevelCount(grid, shared.device.getGpu().getCapabilities());
}

int ViewLights3D::getBoxLevels(const lighting3d::ReflectionProbe3D&) const noexcept {
    return 1;
}

float ViewLights3D::getBoxReach(const lighting3d::LightProbeGrid3D& grid, int level) noexcept {
    return grid.getReach(level);
}

float ViewLights3D::getBoxReach(const lighting3d::ReflectionProbe3D& probe, int) noexcept {
    return probe.getReach();
}

// A view takes the boxes of one kind that it can see, at most `most`: those that cover the most of it, in the order they give their light. Returns the count of the others.
template <typename Held, typename Options> std::size_t ViewLights3D::chooseBoxes(ViewState3D& view, std::span<const Held> held, Options Held::* options, std::size_t most, std::vector<ViewState3D::BoxCandidate>& chosen) const {
    chosen.clear();
    if (held.empty() || view.picks || view.prepares) {
        return 0;
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, shared.depth.depthRange);
    const math::Vec3 eye = ViewState3D::getSightCamera(view).position;
    for (std::uint32_t place = 0; place < held.size(); ++place) {
        const Options& box = held[place].*options;
        if (!box.visible || box.layers == 0) {
            continue;
        }

        const float distance = math::Vec3::distance(box.position, eye);
        const int levels = getBoxLevels(box);
        for (int level = 0; level < levels; ++level) {
            const float radius = getBoxReach(box, level);
            if (frustum.classify(math::Sphere3D{.center = box.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
                continue;
            }

            const auto growth = static_cast<float>(1U << (3 * level));
            chosen.push_back({.place = place, .level = level, .cover = radius / std::max(distance, radius), .priority = box.priority, .volume = box.size.x * box.size.y * box.size.z * growth, .turn = held[place].turn});
        }
    }

    // clang-format off
    std::size_t cut = 0;
    if (chosen.size() > most) {
        cut = chosen.size() - most;
        std::ranges::nth_element(chosen, chosen.begin() + static_cast<std::ptrdiff_t>(most), [](const ViewState3D::BoxCandidate& lhs, const ViewState3D::BoxCandidate& rhs) {
            return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
        });
        chosen.resize(most);
    }

    std::ranges::sort(chosen, [](const ViewState3D::BoxCandidate& lhs, const ViewState3D::BoxCandidate& rhs) {
        if (lhs.priority != rhs.priority) {
            return lhs.priority > rhs.priority;
        }

        return lhs.volume != rhs.volume ? lhs.volume < rhs.volume : lhs.turn < rhs.turn;
    });
    // clang-format on

    for (const ViewState3D::BoxCandidate& candidate : chosen) {
        const std::uint32_t layers = (held[candidate.place].*options).layers;
        view.receiverLayers |= layers != AppliedState3D::kEveryLayer ? layers : 0U;
    }

    return cut;
}

// The view of a face of a capture takes no reflection probe, so no probe mirrors the light of another one, while it takes the grids of light probes, whose light the surfaces of the capture throw back. The views that show no image take neither.
void ViewLights3D::chooseProbes(ViewState3D& view) const {
    const std::span<const RenderWorld3D::ReflectionProbe> probes = view.probeFace ? std::span<const RenderWorld3D::ReflectionProbe>() : view.world->getReflectionProbes();
    view.reflectionProbesCut = chooseBoxes(view, probes, &RenderWorld3D::ReflectionProbe::probe, RenderWorld3D::kMaxViewReflectionProbes, view.reflectionProbes);
    view.lightProbeGridsCut = chooseBoxes(view, view.world->getLightProbeGrids(), &RenderWorld3D::LightProbeGrid::grid, RenderWorld3D::kMaxViewLightProbeGrids, view.lightProbeGrids);
}

// A view shows the volumes of fog that its camera sees, at most as many as its tier holds: those that cover the most of it.
void ViewLights3D::chooseFogVolumes(ViewState3D& view) const {
    view.fogVolumes.clear();
    view.fogVolumesCut = 0;
    const std::span<const RenderWorld3D::FogVolume> held = view.world->getFogVolumes();
    if (held.empty() || !view.seesAir || view.prepares) {
        return;
    }

    const Camera3D& camera = ViewState3D::getSightCamera(view);
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, shared.depth.depthRange);
    for (std::uint32_t place = 0; place < held.size(); ++place) {
        const lighting3d::FogVolume3D& volume = held[place].volume;
        const float radius = volume.getReach();
        const bool shows = volume.visible && volume.density > 0.0F && (volume.layers & camera.layers) != 0;
        if (!shows || frustum.classify(math::Sphere3D{.center = volume.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float distance = math::Vec3::distance(volume.position, camera.position);
        view.fogVolumes.push_back({.place = place, .cover = radius / std::max(distance, radius), .turn = held[place].turn});
    }

    const std::size_t most = shared.deviceSupport.getTier() == Tier3D::Modern ? RenderWorld3D::kMaxViewFogVolumes : RenderWorld3D::kMaxPortableViewFogVolumes;
    if (view.fogVolumes.size() <= most) {
        return;
    }

    // clang-format off
    view.fogVolumesCut = view.fogVolumes.size() - most;
    std::ranges::nth_element(view.fogVolumes, view.fogVolumes.begin() + static_cast<std::ptrdiff_t>(most), [](const ViewState3D::BoxCandidate& lhs, const ViewState3D::BoxCandidate& rhs) {
        return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
    });
    view.fogVolumes.resize(most);
    std::ranges::sort(view.fogVolumes, {}, &ViewState3D::BoxCandidate::turn);
    // clang-format on
}

// The box of a probe or a grid as `haylen_place_box` of the shader library reads it: the rows that take a point of the world into the box, in meters from its middle, and half the size of the box with 1 over its blend distance.
LightRecord3D ViewLights3D::makeBoxRecord(math::Vec3 position, const math::Quat& rotation, math::Vec3 size, float blendDistance) noexcept {
    // clang-format off
    const auto makeRow = [&](math::Vec3 axis) {
        const math::Vec3 turned = rotation.rotate(axis);
        return std::array<float, 4>{turned.x, turned.y, turned.z, -math::Vec3::dot(turned, position)};
    };
    // clang-format on

    // A box without a blend distance ends within a millimeter of its faces, so a floor that lies on one keeps its whole share.
    constexpr float kLeastBlend = 1e-3F;
    return {
        .position = makeRow({1.0F, 0.0F, 0.0F}),
        .direction = makeRow({0.0F, 1.0F, 0.0F}),
        .color = makeRow({0.0F, 0.0F, 1.0F}),
        .extra = {size.x * 0.5F, size.y * 0.5F, size.z * 0.5F, 1.0F / std::max(blendDistance, kLeastBlend)},
    };
}

// The records of a reflection probe as `haylen_read_probe` of the shader library reads them: its box, the place of its light, the place of its capture in the box with its intensity, and its levels and its layers.
void ViewLights3D::writeReflectionProbe(const lighting3d::ReflectionProbe3D& probe, const ReflectionProbes3D::Light& light, std::span<LightRecord3D, kReflectionProbeRecords> records) noexcept {
    records[0] = makeBoxRecord(probe.position, probe.rotation, probe.size, probe.blendDistance);
    records[1].position = {static_cast<float>(light.x), static_cast<float>(light.y), static_cast<float>(light.side), static_cast<float>(light.layer)};
    records[1].direction = {probe.captureOffset.x, probe.captureOffset.y, probe.captureOffset.z, probe.intensity};
    records[1].color = {static_cast<float>(light.levels - 1), probe.boxProjection ? 1.0F : 0.0F, static_cast<float>(probe.layers & 0xFFFFU), static_cast<float>(probe.layers >> 16U)};
}

// The records of a grid of light probes as `haylen_read_grid` of the shader library reads them: its box, the place of its light with the heights that stand over each other there, the counts of its probes, which are 0 for a grid that is dark, with its normal bias, its intensity, whether it fades over its last cells and its layers, and the place of the maps of what its probes see, whose count in a row is 0 for a grid without them.
void ViewLights3D::writeLightProbeGrid(const lighting3d::LightProbeGrid3D& grid, const LightProbeGrids3D::Light& light, std::span<LightRecord3D, kLightProbeGridRecords> records) noexcept {
    records[0] = makeBoxRecord(light.position, light.rotation, light.size, grid.blendDistance);
    records[1].position = {static_cast<float>(light.x), static_cast<float>(light.y), static_cast<float>(light.rows), static_cast<float>(light.layer)};
    records[1].direction = {static_cast<float>(light.counts[0]), static_cast<float>(light.counts[1]), static_cast<float>(light.counts[2]), grid.normalBias};
    records[1].color = {grid.intensity, light.fadesInside ? 1.0F : 0.0F, static_cast<float>(grid.layers & 0xFFFFU), static_cast<float>(grid.layers >> 16U)};
    records[1].extra = {static_cast<float>(light.maps[0]), static_cast<float>(light.maps[1]), static_cast<float>(light.maps[2]), static_cast<float>(light.maps[3])};
}

// The probes and the grids of a view take their places on the frame thread, once the view chose them. The records of one without light yet hold no layer, so no surface takes it.
void ViewLights3D::requestProbes(ViewState3D& view) {
    std::size_t record = view.lightCandidates.size() - view.lightsCut + view.decals.size() * kDecalRecords;
    for (const ViewState3D::BoxCandidate& candidate : view.reflectionProbes) {
        const RenderWorld3D::ReflectionProbe& reflection = view.world->getReflectionProbes()[candidate.place];
        if (const std::optional<ReflectionProbes3D::Light> light = reflectionProbes.request(view.world, reflection)) {
            writeReflectionProbe(reflection.probe, *light, std::span(view.lightRecords).subspan(record).first<kReflectionProbeRecords>());
            view.digest = ViewState3D::fold(view.digest, light->revision);
        }

        record += kReflectionProbeRecords;
    }

    std::size_t captured = 0;
    for (const ViewState3D::BoxCandidate& candidate : view.lightProbeGrids) {
        const RenderWorld3D::LightProbeGrid& held = view.world->getLightProbeGrids()[candidate.place];
        if (const std::optional<LightProbeGrids3D::Light> light = lightProbeGrids.request(view.world, held, candidate.level, view.probeFace.has_value())) {
            writeLightProbeGrid(held.grid, *light, std::span(view.lightRecords).subspan(record).first<kLightProbeGridRecords>());
            view.digest = ViewState3D::fold(view.digest, light->revision);
        }

        const bool asksForRays = held.grid.update == lighting3d::LightProbeGrid3D::Update::Live && !held.grid.probes;
        view.seesLiveProbes = view.seesLiveProbes || (!view.probeFace && lightProbeGrids.isFollowing(*view.world, held));
        captured += asksForRays && !view.probeFace && candidate.level == 0 ? 1U : 0U;
        record += kLightProbeGridRecords;
    }

    const bool lights = EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities());
    shared.degradations.add(Degradation3D::Kind::ReflectionProbes, lights ? 0 : view.reflectionProbes.size(), shared.deviceSupport.getReason(Degradation3D::Kind::ReflectionProbes));
    shared.degradations.add(Degradation3D::Kind::LightProbeGrids, lights ? 0 : view.lightProbeGrids.size(), shared.deviceSupport.getReason(Degradation3D::Kind::LightProbeGrids));
    shared.degradations.add(Degradation3D::Kind::LightProbeGridRays, LightProbeGrids3D::canFollow(shared.device.getGpu().getCapabilities()) ? 0 : captured, shared.deviceSupport.getReason(Degradation3D::Kind::LightProbeGridRays), core::Log::Level::Info);
}

// The records of a decal as `haylen_apply_decal` of the shader library reads them: the rows that take a point of the world into its box, its color with its share, its emission with the scale of its normals, its region, the cosine of its largest angle with the scale of its fade and its layers, and its metallic share and roughness, below 0 for what the surface keeps, before the layers of its textures, which follow once the array gave them.
void ViewLights3D::writeDecal(const RenderWorld3D::DecalOptions& decal, float share, std::span<LightRecord3D, kDecalRecords> records) noexcept {
    // clang-format off
    const auto makeRow = [&decal](math::Vec3 axis, float side) {
        const math::Vec3 scaled = decal.rotation.rotate(axis) / side;
        return std::array<float, 4>{scaled.x, scaled.y, scaled.z, -math::Vec3::dot(scaled, decal.position)};
    };
    // clang-format on
    const math::Color color = decal.color.getLinear();
    const math::Color emission = decal.emissiveColor.getLinear();
    records[0].position = makeRow({1.0F, 0.0F, 0.0F}, decal.size.x);
    records[0].direction = makeRow({0.0F, 1.0F, 0.0F}, decal.size.y);
    records[0].color = makeRow({0.0F, 0.0F, 1.0F}, decal.size.z);
    records[0].extra = {color.r, color.g, color.b, decal.color.a * share};

    // A decal without a fade ends within a small part of a degree, since the steps of the fade divide by its width.
    constexpr float kLeastFade = 1e-4F;
    const float last = std::cos(decal.maxAngle);
    const float fade = std::max(std::cos(decal.maxAngle - decal.fadeAngle) - last, kLeastFade);
    const float unset = decal.ormTexture.isValid() ? 1.0F : -1.0F;
    records[1].position = {emission.r * decal.emissiveStrength, emission.g * decal.emissiveStrength, emission.b * decal.emissiveStrength, decal.normalScale};
    records[1].direction = {decal.region.x, decal.region.y, decal.region.width, decal.region.height};
    records[1].color = {last, 1.0F / fade, static_cast<float>(decal.layers & 0xFFFFU), static_cast<float>(decal.layers >> 16U)};
    records[1].extra = {decal.metallic.value_or(unset), decal.roughness.value_or(unset), 0.0F, 0.0F};
}

// The decals of a view take the layers of their textures on the frame thread, once the view chose them.
void ViewLights3D::requestDecalLayers(ViewState3D& view) {
    const std::size_t taken = view.lightCandidates.size() - view.lightsCut;
    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[view.decals[index].place].options;
        const DecalAtlas3D::Layers layers = decalAtlas.request(decal, shared.frame);
        std::array<float, 4>& packed = view.lightRecords[taken + index * kDecalRecords + 1].extra;
        packed[2] = static_cast<float>(layers.baseColor + 256 * layers.normal);
        packed[3] = static_cast<float>(layers.orm + 256 * layers.emissive + (decal.coversColor ? 0 : 65536));
    }
}

// The lights of a view take the layers of their cookies as its decals take those of their textures.
void ViewLights3D::requestCookieLayers(ViewState3D& view) {
    const std::size_t taken = view.lightCandidates.size() - view.lightsCut;
    for (std::size_t index = 0; index < taken; ++index) {
        const std::uint32_t place = view.lightCandidates[index].place;
        const std::optional<LightPicture> picture = findLightPicture(view, place);
        const graphics::Texture& cookie = picture ? picture->texture : ViewState3D::getLights(view)[place].cookie;
        if (cookie.isValid()) {
            const std::size_t details = static_cast<std::size_t>(view.lightRecords[index].direction[3]) / kDetailStep;
            view.lightRecords[details].position[3] += static_cast<float>(decalAtlas.requestCookie(cookie, shared.frame));
        }
    }
}

bool ViewLights3D::shinesThroughPicture(const ViewState3D& view, std::uint32_t place) {
    return findLightPicture(view, place).has_value();
}

std::optional<ViewLights3D::LightPicture> ViewLights3D::findLightPicture(const ViewState3D& view, std::uint32_t place) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const CloudLayers3D::Shadow& shadow = view.cloudShadows[index];
        if (shadow.strength > 0.0F && bodies[index]->place == place) {
            return LightPicture{.texture = shadow.picture, .area = shadow.area, .level = shadow.level, .offset = shadow.offset, .numbers = {shadow.top, 1.0F, 1.0F / shadow.passage, shadow.strength}};
        }
    }

    if (const RenderWorld3D::Caustics* caustics = SkyLights3D::findCaustics(*view.world, ViewState3D::getLights(view)[place])) {
        return LightPicture{.texture = caustics->picture, .area = caustics->area, .level = caustics->level, .offset = caustics->offset, .numbers = {caustics->start, caustics->scale, 1.0F / caustics->focus, 0.0F}};
    }

    return std::nullopt;
}

// The rows of a cookie turn a point of the world around the light into its picture: across it and down it as the light sees it, and along the direction of the light. The rows of a spot light reach 0.5 at the edge of its cone one meter along it, and those of a directional light count the tiles, whose record keeps the last row for the numbers of a picture that is no cookie.
std::optional<LightRecord3D> ViewLights3D::getLightDetails(const lighting3d::Light3D& light, const std::optional<LightPicture>& picture) noexcept {
    const bool shaped = light.cookie.isValid() || picture;
    if (light.specular == 1.0F && light.fogIntensity == 1.0F && light.layers == AppliedState3D::kEveryLayer && light.shadowMask == lighting3d::Light3D::ShadowMask::None && !shaped) {
        return std::nullopt;
    }

    const float fogged = std::round(light.fogIntensity * kFogIntensitySteps) * kCookieLayers;
    const std::uint32_t lower = (light.layers & 0xFFFFU) + (static_cast<std::uint32_t>(light.shadowMask) << 16U);
    LightRecord3D details{.position = {light.specular, static_cast<float>(lower), static_cast<float>(light.layers >> 16U), fogged}};
    if (!shaped) {
        return details;
    }

    // The point follows its ray back to the still water or up to the clouds, whose picture lies along the axes of the world.
    if (picture) {
        const math::Vec3 lean = light.direction / light.direction.y;
        const float scale = 1.0F / picture->area;
        details.direction = {scale, -lean.x * scale, 0.0F, lean.x * picture->level * scale + picture->offset.x};
        details.color = {0.0F, -lean.z * scale, scale, lean.z * picture->level * scale + picture->offset.y};
        details.extra = picture->numbers;
        return details;
    }

    // clang-format off
    const auto makeRow = [&light](math::Vec3 axis, float scale) {
        const math::Vec3 scaled = axis * scale;
        return std::array<float, 4>{scaled.x, scaled.y, scaled.z, -math::Vec3::dot(scaled, light.position)};
    };
    // clang-format on

    // A cone as wide as half of space has no edge on a flat picture, so the picture of so wide a cone ends within a small part of a degree of it.
    constexpr float kWidestCookie = 1.56F;
    math::Vec2 scale{1.0F, 1.0F};
    if (light.type == lighting3d::Light3D::Type::Spot) {
        scale.x = 0.5F / std::tan(std::min(light.outerConeAngle, kWidestCookie));
        scale.y = scale.x;
    } else if (light.type == lighting3d::Light3D::Type::Directional) {
        scale = {1.0F / light.size.x, 1.0F / light.size.y};
    }

    details.direction = makeRow(light.widthAxis, scale.x);
    details.color = makeRow(math::Vec3::cross(light.direction, light.widthAxis), scale.y);
    details.extra = light.type == lighting3d::Light3D::Type::Directional ? std::array<float, 4>{} : makeRow(light.direction, 1.0F);
    return details;
}

// The lights block of a view holds the lights it took from its eye: the lights without a position come first, and the clusters of the view list those with one. The records of its decals, of its reflection probes and then of its grids of light probes, which take theirs once those gave them their light, follow those of its lights, and after them come the details of the lights that have any.
void ViewLights3D::writeLights(ViewState3D& view, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    const math::Vec3 eye = view.camera.position;
    const auto globals = static_cast<std::size_t>(std::ranges::count_if(view.lightCandidates.begin(), view.lightCandidates.begin() + static_cast<std::ptrdiff_t>(taken), [](const ViewState3D::LightCandidate& candidate) { return !candidate.positional; }));
    LightsBlock3D& block = view.lights;
    block.eye = {eye.x, eye.y, eye.z, view.exposure};
    block.counts = {static_cast<float>(globals), static_cast<float>(taken - globals), view.compresses ? 1.0F : 0.0F, view.unsignedLight ? 1.0F : 0.0F};

    view.lightRecords.assign(taken + view.decals.size() * kDecalRecords + view.reflectionProbes.size() * kReflectionProbeRecords + view.lightProbeGrids.size() * kLightProbeGridRecords, {});
    for (std::size_t index = 0; index < taken; ++index) {
        const ViewState3D::LightCandidate& candidate = view.lightCandidates[index];
        const lighting3d::Light3D& light = lights[candidate.place];
        const math::Color color = light.getLinearColor();
        const float intensity = light.getStandardIntensity() * candidate.share;
        LightRecord3D& record = view.lightRecords[index];
        record.position = {light.position.x, light.position.y, light.position.z, light.range};
        record.direction = {light.direction.x, light.direction.y, light.direction.z, static_cast<float>(light.type)};
        record.color = {color.r * intensity, color.g * intensity, color.b * intensity, light.shadowIntensity};
        record.extra = getLightExtra(*view.world, light);
    }

    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const ViewState3D::DecalCandidate& candidate = view.decals[index];
        writeDecal(view.world->getDecals()[candidate.place].options, candidate.share, std::span(view.lightRecords).subspan(taken + index * kDecalRecords).first<kDecalRecords>());
    }

    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (const std::optional<LightRecord3D> details = getLightDetails(light, findLightPicture(view, view.lightCandidates[index].place))) {
            view.lightRecords[index].direction[3] += static_cast<float>(kDetailStep * view.lightRecords.size());
            view.lightRecords.push_back(*details);
        }
    }

    const bool occludes = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Red)) != 0;
    block.screen = {occludes ? 1.0F : 0.0F, static_cast<float>(view.decals.size()), static_cast<float>(view.lightProbeGrids.size()), static_cast<float>(view.number)};
    block.environment = {};
    block.environmentTurn = ViewState3D::getSkyTurn(math::Quat::identity());
    block.irradiance = {};
    if (view.environment) {
        const EnvironmentBaker3D::Bake& bake = *view.environment;
        block.environment = {bake.reflectionIntensity, static_cast<float>(bake.levels - 1), bake.ambient ? 1.0F : 0.0F, 0.0F};
        block.environmentTurn = ViewState3D::getSkyTurn(view.environmentRotation);
        block.irradiance = EnvironmentBaker3D::turnIrradiance(bake.irradiance, view.environmentRotation);
    }

    block.environment[3] = static_cast<float>(view.reflectionProbes.size());
    viewFog.writeFog(view, globals);
    ViewFog3D::writeAir(view);
    buildClusters(view, globals, taken);
}

// A point of the world, with a w of 1, or a direction, with a w of 0, in the space of the camera.
math::Vec3 ViewLights3D::turnIntoView(const math::Mat4& view, math::Vec3 vector, float w) noexcept {
    const math::Vec4 turned = view * math::Vec4::fromVec3(vector, w);
    return turned.getXyz();
}

// The frame thread owns the buffers and the programs of the GPU, so it makes them and asks whether they compiled before the views choose their lights on the workers.
void ViewLights3D::prepareLightCulling(ViewState3D& view) {
    view.culledLights = false;
    if (!shared.deviceSupport.listsLights() || view.picks) {
        return;
    }

    if (!view.lightCulling) {
        view.lightCulling = std::make_unique<LightCulling3D>(shared.device, *clustersShader, shared.lightBudget + static_cast<std::uint32_t>(kMaxBoxes));
    }

    view.culledLights = view.lightCulling->isReady();
}

void ViewLights3D::buildClusters(ViewState3D& view, std::size_t globals, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    view.clusterLights.clear();
    for (std::size_t index = globals; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        view.clusterLights.push_back({.position = light.position, .range = light.range, .index = static_cast<std::uint16_t>(index)});
    }

    // The decals follow the lights in the list of each cluster, by the sphere around their box.
    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[view.decals[index].place].options;
        view.clusterLights.push_back({.position = decal.position, .range = decal.size.getLength() * 0.5F, .index = static_cast<std::uint16_t>(taken + index)});
    }

    // The reflection probes and then the grids of light probes end the list the same way.
    for (std::size_t index = 0; index < view.reflectionProbes.size(); ++index) {
        const lighting3d::ReflectionProbe3D& probe = view.world->getReflectionProbes()[view.reflectionProbes[index].place].probe;
        view.clusterLights.push_back({.position = probe.position, .range = probe.getReach(), .index = static_cast<std::uint16_t>(taken + view.decals.size() + index)});
    }

    for (std::size_t index = 0; index < view.lightProbeGrids.size(); ++index) {
        const lighting3d::LightProbeGrid3D& grid = view.world->getLightProbeGrids()[view.lightProbeGrids[index].place].grid;
        view.clusterLights.push_back({.position = grid.position, .range = grid.getReach(view.lightProbeGrids[index].level), .index = static_cast<std::uint16_t>(taken + view.decals.size() + view.reflectionProbes.size() + index)});
    }

    // The first eye of a pair that draws both eyes in one pass lists its lights in the clusters of the group camera, which both eyes read at the pixel of its image where a point lands, by the depth along it.
    const bool stereo = view.eyeLayer == 0;
    const math::Mat4 sightMatrix = stereo ? view.group.getViewMatrix() : view.viewMatrix;
    const LightClusters3D::Frame sight{.view = sightMatrix, .projection = stereo ? view.groupProjection : view.projection, .nearPlane = stereo ? view.group.nearPlane : view.camera.nearPlane, .width = view.width, .height = view.height};
    if (view.culledLights) {
        view.clusters.plan(sight, view.clusterLights);
    } else {
        view.clusters.build(sight, view.clusterLights);
    }

    LightsBlock3D& block = view.lights;
    const std::array<float, 16>& rows = sightMatrix.values;
    block.depthRow = stereo ? std::array<float, 4>{-rows[2], -rows[6], -rows[10], -rows[14]} : view.block.depthRow;
    block.sideRow = {rows[0], rows[4], rows[8], rows[12]};
    block.logDepth = view.logDepth;
    block.fragmentDistance = view.fragmentDistance;
    block.clusterTiles = view.clusters.getTiles();
    block.clusterSlices = view.clusters.getSlices();
}

// Every view writes the block of its lights, which the programs of its surfaces declare, a view that picks included, whose surfaces take no light.
void ViewLights3D::prepareLightBuffers(ViewState3D& view) {
    if (shared.deviceSupport.getTier() == Tier3D::Modern && !shared.noFogCells.isValid()) {
        constexpr std::array<std::uint32_t, 4> kNoCells{};
        shared.noFogCells = shared.device.createBuffer(std::as_bytes(std::span(kNoCells)), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-fog3d-none"});
    }

    if (view.lightsBuffer.isValid()) {
        return;
    }

    view.lightsBuffer = shared.device.createBuffer(sizeof(LightsBlock3D), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d", .announcesLoss = false});
    view.writtenLights.reset();
    view.writtenRecords.clear();
    view.writtenProfiles.clear();
    view.shadowsBuffer = shared.device.createBuffer(sizeof(ShadowPlanner3D::Block), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-shadows3d", .announcesLoss = false});
    view.writtenShadows.reset();
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        view.lightRecordsBuffer = shared.device.createBuffer(kProfilesVectors * 4 * sizeof(float) + (2 * shared.lightBudget + kMaxBoxRecords) * sizeof(LightRecord3D), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d-records", .announcesLoss = false});
    }
}

// The records of the lights of a view lie in a storage buffer, or in the first rows of its data image, as large as the light budget, each light with its details, with the most decals, reflection probes and grids of light probes of a view, and the words of its clusters in a storage buffer, or under the records, that keeps its rows while the lists fit them and grows to twice its rows when they do not, up to the rows of a view whose lights each reach every cluster. On a device with compute the dispatches of the frame list the lights of the clusters into their storage buffer, from the boxes that the view planned. A frame whose records or clusters changed writes them, before the images of the frame upload, while the lights block and the shadows block go with the upload when they changed.
void ViewLights3D::prepareClusters(ViewState3D& view) {
    const bool storage = shared.deviceSupport.getTier() == Tier3D::Modern;
    bool made = false;

    const int rows = view.clusters.getRows();
    if (rows > view.clusterRows) {
        view.clusterRows = std::min(std::max(rows, view.clusterRows * 2), kMaxClusterRows);
        if (storage) {
            const std::size_t bytes = static_cast<std::size_t>(view.clusterRows) * LightClusters3D::kWidth * 4;
            view.clusterBuffer = shared.device.createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-clusters3d", .announcesLoss = false});
        } else {
            const int height = kLtcRows + kProfileRows + kLightRows + (view.clusterRows + 1) / 2;
            view.lightImage = shared.device.makeImage({.width = LightClusters3D::kWidth, .height = height, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-lights3d"});
            view.lightPixels.assign(static_cast<std::size_t>(height) * kLightRowFloats, 0.0F);
            std::ranges::copy(ltcCells, view.lightPixels.begin());
            view.writtenRecords.clear();
            view.writtenProfiles.clear();
        }

        made = true;
    }

    view.recordsChanged = view.writtenRecords != view.lightRecords;
    const std::span<const lighting3d::LightProfile3D> profiles = view.world->getLightProfiles();
    const bool profilesChanged = !std::ranges::equal(view.writtenProfiles, profiles);
    const bool clustersChanged = made || view.clusters.isChanged();
    if (storage) {
        if (profilesChanged) {
            writeLightProfiles(view);
            shared.device.writeBuffer(view.lightRecordsBuffer, 0, std::as_bytes(std::span(view.profileSamples)));
        }

        const int recordRows = view.recordsChanged ? writeLightRecords(view) : 0;
        if (recordRows > 0) {
            shared.device.writeBuffer(view.lightRecordsBuffer, kProfilesVectors * 4 * sizeof(float), std::as_bytes(std::span(view.writtenRecords)));
        }

        if (clustersChanged && view.culledLights) {
            view.lightCulling->dispatch(shared.composer, view.clusters, view.clusterBuffer);
        } else if (clustersChanged) {
            shared.device.writeBuffer(view.clusterBuffer, 0, view.clusters.getWords());
        }

        return;
    }

    // A dynamic image takes one region of a level in a frame, so the rows of the profiles, of the records and of the words that changed go up together, and a new image takes the cells of the table of rectangle lights with them.
    constexpr int kRecordRow = kLtcRows + kProfileRows;
    constexpr int kWordRows = kRecordRow + kLightRows;
    int firstRow = kWordRows;
    int endRow = 0;
    if (profilesChanged) {
        writeLightProfiles(view);
        firstRow = kLtcRows;
        endRow = kRecordRow;
    }

    if (view.recordsChanged) {
        const int recordRows = writeLightRecords(view);
        firstRow = std::min(firstRow, kRecordRow);
        endRow = std::max(endRow, kRecordRow + recordRows);
    }

    if (clustersChanged) {
        const int texelRows = writeClusterHalves(view, rows);
        firstRow = std::min(firstRow, kWordRows);
        endRow = kWordRows + texelRows;
    }

    if (made) {
        firstRow = 0;
    }

    if (endRow <= firstRow) {
        return;
    }

    const std::span<const float> pixels = std::span(view.lightPixels).subspan(static_cast<std::size_t>(firstRow) * kLightRowFloats, static_cast<std::size_t>(endRow - firstRow) * kLightRowFloats);
    shared.composer.addImageWrite({.image = view.lightImage.get(), .region = {0, firstRow, LightClusters3D::kWidth, endRow - firstRow}, .pixels = std::as_bytes(pixels)});
}

// The records of the lights of a view become the ones it holds, and on the portable tier they also fill the first rows of the texels of its data image, with zeros after the last one. This returns the count of the rows of texels that the records take.
int ViewLights3D::writeLightRecords(ViewState3D& view) {
    view.writtenRecords = view.lightRecords;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(view.writtenRecords));
    shared.stats.uploadedBytes += bytes.size();
    const int recordRows = static_cast<int>((view.writtenRecords.size() + kLightRecordsPerRow - 1) / kLightRecordsPerRow);
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        return recordRows;
    }

    const auto target = view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows + kProfileRows) * kLightRowFloats);
    std::ranges::copy(bytes, std::as_writable_bytes(std::span(target, view.lightPixels.end())).begin());
    const std::size_t floats = bytes.size() / sizeof(float);
    std::fill(target + static_cast<std::ptrdiff_t>(floats), target + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(recordRows) * kLightRowFloats), 0.0F);
    return recordRows;
}

// The profiles of the world of a view become the ones it holds, their samples one after another with zeros after the last one, which on the portable tier also fill the rows of the data image before the records.
void ViewLights3D::writeLightProfiles(ViewState3D& view) {
    const std::span<const lighting3d::LightProfile3D> profiles = view.world->getLightProfiles();
    view.writtenProfiles.assign(profiles.begin(), profiles.end());
    view.profileSamples.assign(kProfilesVectors * 4, 0.0F);
    for (std::size_t profile = 0; profile < profiles.size(); ++profile) {
        std::ranges::copy(profiles[profile].getSamples(), view.profileSamples.begin() + static_cast<std::ptrdiff_t>(profile * kProfileVectors * 4));
    }

    shared.stats.uploadedBytes += view.profileSamples.size() * sizeof(float);
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        return;
    }

    std::ranges::copy(view.profileSamples, view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows) * kLightRowFloats));
}

// The words of the clusters fill the rows of texels under the records, two words in a texel as the floats of their lower and upper halves, with zeros after the last one, and this returns the count of those rows.
int ViewLights3D::writeClusterHalves(ViewState3D& view, int rows) {
    const std::span<const std::uint16_t> halves = view.clusters.getHalves();
    const int texelRows = (rows + 1) / 2;
    const auto target = view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows + kProfileRows + kLightRows) * kLightRowFloats);
    for (std::size_t index = 0; index < halves.size(); ++index) {
        target[static_cast<std::ptrdiff_t>(index)] = static_cast<float>(halves[index]);
    }

    std::fill(target + static_cast<std::ptrdiff_t>(halves.size()), target + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(texelRows) * kLightRowFloats), 0.0F);
    return texelRows;
}

} // namespace haylen::graphics3d
