#include "3d/graphics/ViewFog3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The fog of a view and its volumes glow around the strongest directional light that the view takes, which its candidates hold first.
void ViewFog3D::writeFog(ViewState3D& view, std::size_t globals) const {
    LightsBlock3D& block = view.lights;
    block.fogLight = {};
    block.fogNumbers = {};
    block.fogLimits = {};
    block.fogSun = {};
    block.fogSunLight = {};
    block.fogGrid = {};
    block.fogGridSize = {};
    block.start = {};
    if (const std::optional<math::Plane3D>& plane = view.camera.obliquePlane) {
        block.start = {plane->normal.x, plane->normal.y, plane->normal.z, plane->distance};
    }

    writeFogVolumes(view);
    if (view.fog) {
        writeFogOptions(view);
    }

    const float scattering = view.fog ? view.fog->getOptions().scattering : 0.0F;
    if (scattering == 0.0F && view.fogVolumes.empty()) {
        return;
    }

    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    const auto candidates = std::span(view.lightCandidates).first(globals);
    // clang-format off
    const auto sun = std::ranges::find_if(candidates, [lights](const ViewState3D::LightCandidate& candidate) { return lights[candidate.place].type == lighting3d::Light3D::Type::Directional; });
    // clang-format on
    if (sun == candidates.end()) {
        return;
    }

    const lighting3d::Light3D& light = lights[sun->place];
    const math::Color lit = light.getLinearColor();
    const float intensity = light.getStandardIntensity() * sun->share * light.fogIntensity;
    block.fogSun = {-light.direction.x, -light.direction.y, -light.direction.z, block.fogSun[3]};
    block.fogSunLight = {lit.r * intensity * scattering, lit.g * intensity * scattering, lit.b * intensity * scattering, scattering};
    block.fogVolumeSun = {lit.r * intensity, lit.g * intensity, lit.b * intensity, block.fogVolumeSun[3]};
}

void ViewFog3D::writeFogOptions(ViewState3D& view) {
    LightsBlock3D& block = view.lights;
    const lighting3d::Fog3D::Options& options = view.fog->getOptions();
    const bool linear = options.falloff == lighting3d::Fog3D::Falloff::Linear;
    const math::Color color = options.color.getLinear();
    const auto height = static_cast<float>(static_cast<double>(options.height) - view.world->getOrigin().y);
    block.fogLight = {color.r * options.intensity, color.g * options.intensity, color.b * options.intensity, static_cast<float>(options.falloff) + 1.0F};
    block.fogNumbers = {options.density, height, options.heightFalloff, options.startDistance};
    block.fogLimits = {options.maxOpacity, options.backgroundOpacity, linear ? 1.0F / (options.endDistance - options.startDistance) : 0.0F, block.environment[2] > 0.5F ? options.environment : 0.0F};
    block.fogSun[3] = options.anisotropy;
    block.fogSunLight[3] = options.scattering;
    block.fogVolumeNumbers[0] = options.volumetric ? 1.0F : 0.0F;
}

void ViewFog3D::writeFogVolumes(ViewState3D& view) {
    LightsBlock3D& block = view.lights;
    block.fogVolumeSun = {0.0F, 0.0F, 0.0F, static_cast<float>(view.fogVolumes.size())};
    block.fogVolumeNumbers = {};
    block.fogVolumes = {};
    const bool surrounded = block.environment[2] > 0.5F;
    for (std::size_t index = 0; index < view.fogVolumes.size(); ++index) {
        block.fogVolumes[index] = makeFogVolumeRecord(view.world->getFogVolumes()[view.fogVolumes[index].place].volume, surrounded, view.world->getTime());
    }
}

LightsBlock3D::FogVolumeRecord ViewFog3D::makeFogVolumeRecord(const lighting3d::FogVolume3D& volume, bool surrounded, double time) noexcept {
    const math::Vec3 half = volume.size * 0.5F;
    const std::array<float, 3> sides{half.x, half.y, half.z};
    const std::array<math::Vec3, 3> axes{volume.rotation.rotate({1.0F, 0.0F, 0.0F}), volume.rotation.rotate({0.0F, 1.0F, 0.0F}), volume.rotation.rotate({0.0F, 0.0F, 1.0F})};
    const bool rounded = volume.shape == lighting3d::FogVolume3D::Shape::Ellipsoid;
    const float cells = 1.0F / volume.noiseSize;
    const math::Color own = volume.color.getLinear();
    const math::Color tint = volume.tint.getLinear();

    // A volume without a fade ends within a small share of its size, so its fade divides by no 0.
    constexpr float kLeastFade = 1e-4F;
    LightsBlock3D::FogVolumeRecord record{
        .numbers = {volume.density, volume.anisotropy, rounded ? 1.0F : 0.0F, cells},
        .light = {own.r * volume.intensity, own.g * volume.intensity, own.b * volume.intensity, surrounded ? volume.environment : 0.0F},
        .fade = {0.0F, 0.0F, 0.0F, volume.noise},
        .scattering = {tint.r * volume.scattering, tint.g * volume.scattering, tint.b * volume.scattering, 0.0F},
    };
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        const math::Vec3 row = axes[axis] / sides[axis];
        record.rows[axis] = {row.x, row.y, row.z, -math::Vec3::dot(row, volume.position)};
        record.fade[axis] = std::clamp(volume.fadeDistance / sides[axis], kLeastFade, 1.0F);

        // The noise repeats after 256 cells, so its place wraps there and keeps its digits in a world that runs for days.
        constexpr double kPeriod = 256.0;
        const double moved = static_cast<double>(math::Vec3::dot(axes[axis], volume.noiseVelocity) * cells) * time;
        record.noise[axis] = static_cast<float>(-std::fmod(moved, kPeriod));
    }

    // The share of the light of an ellipsoid follows the square of the distance from its middle, whose fade starts as deep as that of its shortest axis.
    if (rounded) {
        const float depth = std::clamp(volume.fadeDistance / std::min({half.x, half.y, half.z}), kLeastFade, 1.0F);
        const float whole = 1.0F - (1.0F - depth) * (1.0F - depth);
        record.fade = {whole, whole, whole, volume.noise};
    }

    return record;
}

bool ViewFog3D::seesAir(const ViewState3D& view) {
    const std::optional<lighting3d::Environment3D>& environment = ViewState3D::getEnvironment(view);
    if (!view.seesAir || !environment) {
        return false;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    return options.sky == lighting3d::Environment3D::Sky::Atmosphere && options.atmosphere.aerialPerspective;
}

// The air of an atmosphere lies over the surfaces of a view as it lies in its sky: the light of the sun and the moon that arrives at the eye, whether or not it dims their light on the surfaces, and the light that the air scattered before, whose mean over every direction the bake of the environment holds.
void ViewFog3D::writeAir(ViewState3D& view) {
    LightsBlock3D& block = view.lights;
    block.airGas = {};
    block.airHaze = {};
    block.airHazeExtinction = {};
    block.airScattered = {};
    block.airToward = {};
    block.airLight = {};
    if (!seesAir(view)) {
        return;
    }

    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    const AirOptics3D optics(options.atmosphere);
    const AirOptics3D::Numbers& numbers = optics.getNumbers();
    block.airGas = numbers[0];
    block.airHaze = numbers[1];
    block.airHazeExtinction = numbers[2];
    const math::Vec3 around = view.environment ? view.environment->meanLight : math::Vec3{};
    block.airScattered = {around.x, around.y, around.z, static_cast<float>(options.atmosphere.seaLevel - view.world->getOrigin().y)};
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const SkyBodies3D::Body& body = *bodies[index];
        const math::Vec3 light = body.getShine() * optics.getArriving(view.sight.height, body) * options.intensity;
        block.airToward[index] = {body.toward.x, body.toward.y, body.toward.z, 0.0F};
        block.airLight[index] = {light.x, light.y, light.z, 0.0F};
    }
}

// A volumetric fog and the volumes of fog of a view gather in a grid of the view the light that they scatter and that of the light probes in sight, and any other fog is a function of the ray alone. The volumes of a view without a volumetric fog reach as far in the grid as the farthest of them, at most as far as such a fog does by default. The second eye of a pair that draws in one pass of two views reads the grid of the first, and the picks, the debug views, the views that ready materials, the faces of the reflection probes and the views whose image the world reads take the function. A view that already shows the fog without its grid keeps it until the programs of the grid compiled, and one that starts waits for them.
void ViewFog3D::planFog(ViewState3D& view) {
    view.gathersFog = false;
    view.awaitsFog = false;
    const lighting3d::Fog3D::Options fog = view.fog ? view.fog->getOptions() : lighting3d::Fog3D::Options{};
    const bool volumetric = fog.volumetric && (fog.scattering > 0.0F || (fog.environment > 0.0F && !view.lightProbeGrids.empty()));
    // clang-format off
    const bool probed = !view.lightProbeGrids.empty();
    const bool clouded = std::ranges::any_of(view.fogVolumes, [&view, probed](const ViewState3D::BoxCandidate& candidate) {
        const lighting3d::FogVolume3D& volume = view.world->getFogVolumes()[candidate.place].volume;
        return volume.scattering > 0.0F || (volume.environment > 0.0F && probed);
    });
    // clang-format on
    const bool gathers = volumetric || clouded;
    const bool asked = gathers && !view.picks && view.debugView == DebugView3D::None && !view.prepares && !view.probeFace && !view.feedsWorld && view.eyeLayer != 1;
    const bool runs = !asked || shared.deviceSupport.getSupport(Degradation3D::Kind::VolumetricFog).state == ViewEffect3D::Support::State::Supported;
    shared.degradations.add(Degradation3D::Kind::VolumetricFog, !runs && volumetric ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::VolumetricFog), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::FogVolumes, !runs && clouded ? view.fogVolumes.size() : 0, shared.deviceSupport.getReason(Degradation3D::Kind::FogVolumes), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::FogVolumesCut, view.fogVolumesCut, "A 3D view shows a bounded number of volumes of fog, those that cover the most of it, so the others do not show. Join small volumes that lie close together into larger ones.");
    if (!asked || !runs) {
        view.fogGrid = {};
        return;
    }

    if (!fogPrograms) {
        fogPrograms.emplace(shared.device, shared.shaders);
    }

    if (!fogPrograms->isReady(shared.device, shared.views[view.leader].shadows.hasTiles())) {
        view.awaitsFog = !view.continues;
        view.fogGrid.forget();
        return;
    }

    const bool paired = view.eyeLayer == 0;
    const ViewState3D& second = paired ? shared.views[*view.partner] : view;
    const std::array<FogGrid3D::Eye, 2> eyes{makeFogEye(view), makeFogEye(second)};
    const math::Mat4 clusters = paired ? view.groupProjection * view.group.getViewMatrix() : view.steadyProjection * view.viewMatrix;
    const FogGrid3D::Frame planned{
        .eyes = std::span(eyes).first(paired ? 2 : 1),
        .width = view.width,
        .height = view.height,
        .scale = view.scale,
        .left = view.tile.x,
        .top = view.tile.y,
        .reach = volumetric ? fog.volumetricDistance : getFogVolumesReach(view),
        .quality = shared.quality.fog,
        .clusters = clusters,
        .jitters = view.jittered,
        .continues = view.continues,
        .number = view.slotFrame,
        .exposure = view.exposure,
    };
    const FogGrid3D::Place place = view.fogGrid.plan(shared.device, planned);
    view.lights.fogGrid = place.grid;
    view.lights.fogGridSize = place.size;
    view.gathersFog = true;
    shared.stats.uploadedBytes += planned.eyes.size() * FogGrid3D::kEyeBlockSize;
}

float ViewFog3D::getFogVolumesReach(const ViewState3D& view) {
    constexpr float kNearest = 1.0F;
    float reach = kNearest;
    for (const ViewState3D::BoxCandidate& candidate : view.fogVolumes) {
        const lighting3d::FogVolume3D& volume = view.world->getFogVolumes()[candidate.place].volume;
        reach = std::max(reach, math::Vec3::distance(volume.position, view.camera.position) + volume.getReach());
    }

    return std::min(reach, lighting3d::Fog3D::Options{}.volumetricDistance);
}

FogGrid3D::Eye ViewFog3D::makeFogEye(const ViewState3D& view) noexcept {
    return {.viewMatrix = view.viewMatrix, .projection = view.steadyProjection, .previousViewMatrix = view.previousViewMatrix, .previousProjection = view.previousSteadyProjection};
}

// The lights of the fog shine through the shadows of the view that leads the group.
void ViewFog3D::fillFog(const ViewState3D& view) {
    const ViewState3D& leader = shared.views[view.leader];
    const gpu::Device::Image cookies = decalAtlas.getImage();
    view.fogGrid.fill(shared.device, shared.composer, *fogPrograms,
                      {
                          .lights = view.lightsBuffer.getGpuBuffer(),
                          .shadows = leader.shadowsBuffer.getGpuBuffer(),
                          .records = view.lightRecordsBuffer.getGpuBuffer(),
                          .clusters = view.clusterBuffer.getGpuBuffer(),
                          .atlas = shadowImages.shadowAtlas.isValid() ? shadowImages.shadowAtlas.getResource()->getImage() : gpu::Device::Image{},
                          .atlasSampler = shadowImages.shadowSampler.get(),
                          .layers = lightLayers.getImage(),
                          .cookies = cookies.isValid() ? cookies : shared.device.getWhiteTexture(gpu::Device::TextureType::Array).getResource()->getImage(),
                          .linearSampler = shared.linearSampler,
                          .shadowed = leader.shadows.hasTiles(),
                      });
}

} // namespace haylen::graphics3d
