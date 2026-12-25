#include "3d/graphics/WorldEffects3D.hpp"

#include <algorithm>
#include <span>
#include <vector>

#include "3d/graphics/ViewFog3D.hpp"
#include "3d/graphics/ViewLights3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

bool WorldEffects3D::reachView(const ViewState3D& view, std::size_t taken) {
    if (view.prepares && (view.like.effects || holdEffects(*view.world))) {
        return true;
    }

    const auto lights = std::span(view.lightCandidates).first(taken);
    const bool shines = std::ranges::any_of(lights, [&view](const ViewState3D::LightCandidate& light) { return needsProgram(view, light.place); });
    return shines || fogView(view) || !view.decals.empty() || !view.reflectionProbes.empty() || !view.lightProbeGrids.empty();
}

bool WorldEffects3D::fogView(const ViewState3D& view) {
    return view.fog.has_value() || !view.fogVolumes.empty() || ViewFog3D::seesAir(view);
}

std::size_t WorldEffects3D::leaveOut(ViewState3D& view, std::size_t taken) {
    view.fog.reset();
    view.seesAir = false;
    view.fogVolumes.clear();
    view.decals.clear();
    view.reflectionProbes.clear();
    view.lightProbeGrids.clear();

    const auto first = view.lightCandidates.begin();
    const auto last = first + static_cast<std::ptrdiff_t>(taken);
    const auto kept = std::remove_if(first, last, [&view](const ViewState3D::LightCandidate& light) { return needsProgram(view, light.place); });
    const auto left = static_cast<std::size_t>(kept - first);
    view.lightCandidates.erase(kept, last);
    return left;
}

// A light without a place shines on every surface, and so does its cookie.
void WorldEffects3D::gather(ViewState3D& view, std::size_t taken) {
    view.effectReaches.clear();
    view.effectsReachAll = false;
    for (const ViewState3D::DecalCandidate& candidate : view.decals) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[candidate.place].options;
        view.effectReaches.push_back({.center = decal.position, .radius = decal.size.getLength() * 0.5F});
    }

    for (const ViewState3D::BoxCandidate& candidate : view.reflectionProbes) {
        const lighting3d::ReflectionProbe3D& probe = view.world->getReflectionProbes()[candidate.place].probe;
        view.effectReaches.push_back({.center = probe.position, .radius = probe.getReach()});
    }

    for (const ViewState3D::BoxCandidate& candidate : view.lightProbeGrids) {
        const lighting3d::LightProbeGrid3D& grid = view.world->getLightProbeGrids()[candidate.place].grid;
        view.effectReaches.push_back({.center = grid.position, .radius = grid.getReach(candidate.level)});
    }

    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    for (const ViewState3D::LightCandidate& candidate : std::span(view.lightCandidates).first(taken)) {
        if (!needsProgram(view, candidate.place)) {
            continue;
        }

        const lighting3d::Light3D& light = lights[candidate.place];
        view.effectsReachAll = view.effectsReachAll || !light.isPositional();
        view.effectReaches.push_back({.center = light.position, .radius = light.range});
    }

    view.effectsReachAll = view.effectsReachAll || view.effectReaches.size() > kMostReaches;
}

// An instance that no view culls may draw anywhere, so its bounds tell nothing.
bool WorldEffects3D::reachInstance(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    if (view.effectReaches.empty() && !view.effectsReachAll) {
        return false;
    }

    if (view.effectsReachAll || instances.culled[place] == 0) {
        return true;
    }

    const math::Sphere3D& bounds = instances.bounds[place];
    // clang-format off
    return std::ranges::any_of(view.effectReaches, [&bounds](const math::Sphere3D& reach) {
        const float distance = reach.radius + bounds.radius;
        return math::Vec3::distanceSquared(reach.center, bounds.center) <= distance * distance;
    });
    // clang-format on
}

bool WorldEffects3D::needsProgram(const lighting3d::Light3D& light) noexcept {
    return light.isArea() || light.cookie.isValid() || light.profile.has_value();
}

// The clouds and the water give the sun a picture that it shines through as a cookie.
bool WorldEffects3D::needsProgram(const ViewState3D& view, std::uint32_t light) {
    return needsProgram(ViewState3D::getLights(view)[light]) || ViewLights3D::shinesThroughPicture(view, light);
}

bool WorldEffects3D::holdEffects(const RenderWorld3D& world) {
    // clang-format off
    return std::ranges::any_of(world.getDecals(), [](const RenderWorld3D::Decal& decal) { return decal.options.visible; })
        || std::ranges::any_of(world.getReflectionProbes(), [](const RenderWorld3D::ReflectionProbe& held) { return held.probe.visible; })
        || std::ranges::any_of(world.getLightProbeGrids(), [](const RenderWorld3D::LightProbeGrid& held) { return held.grid.visible; })
        || std::ranges::any_of(world.getFogVolumes(), [](const RenderWorld3D::FogVolume& held) { return held.volume.visible; })
        || std::ranges::any_of(world.getLights(), [](const lighting3d::Light3D& light) { return light.visible && needsProgram(light); });
    // clang-format on
}

} // namespace haylen::graphics3d
