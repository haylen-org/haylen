#include "3d/graphics/WorldLight3D.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <string>

#include "3d/graphics/SkyBodies3D.hpp"
#include "3d/graphics/SkyDrawer3D.hpp"
#include "3d/graphics/SkyLights3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void WorldLight3D::forgetScenes() {
    traceMeshes.reset();
}

void WorldLight3D::showApp(bool shown) {
    appShown = shown;
}

// The scenes of the worlds whose views trace paths, see grids of light probes that follow them or read a volume of voxels take what changed there, with the lights as each of those views sees them, and those of the others leave. The grids and the volumes of a world take the lights and the sky as the first view that reads one of them does.
void WorldLight3D::updateScenes() {
    std::string_view untracedReason;
    probeWorlds.clear();
    for (std::size_t index = 0; index < shared.buffers.size(); ++index) {
        WorldBuffer3D& buffer = shared.buffers[index];
        tracedLights.clear();
        const ViewState3D* seer = nullptr;
        for (ViewState3D& view : std::span(shared.views).first(shared.viewCount)) {
            if (view.traces && view.buffer == index) {
                view.lightList = tracedLights.size();
                tracedLights.push_back(ViewState3D::getLights(view));
            }

            if ((view.seesLiveProbes || ViewState3D::readsVoxels(view)) && view.buffer == index && seer == nullptr) {
                seer = &view;
            }
        }

        const std::size_t probeLights = tracedLights.size();
        if (seer != nullptr) {
            tracedLights.push_back(ViewState3D::getLights(*seer));
        }

        if (!buffer.drawn || tracedLights.empty()) {
            buffer.scene.reset();
            continue;
        }

        if (!traceMeshes) {
            traceMeshes.emplace(shared.device, shared.jobs);
        }

        if (!buffer.scene) {
            buffer.scene = std::make_unique<TraceScene3D>(shared.device, shared.composer, shared.jobs, shared.shaders, *traceMeshes);
            buffer.sceneNumber = ++scenesMade;
        }

        const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
        buffer.scene->update(*world, tracedLights, seer != nullptr ? buffer.tracedChanged : buffer.changed, seer != nullptr, shared.frame);
        if (seer != nullptr) {
            LiveProbes3D::World& probed = probeWorlds.emplace_back(LiveProbes3D::World{.address = world.get(), .scene = buffer.scene.get(), .number = buffer.sceneNumber, .lightList = probeLights, .irradiance = seer->lights.irradiance, .surroundings = LiveProbes3D::addSurroundings(seer->lights.irradiance, ViewState3D::getLights(*seer))});
            if (seer->environment) {
                const EnvironmentBaker3D::Bake& bake = *seer->environment;
                probed.sky = LiveProbes3D::Sky{.cube = bake.cube, .turn = ViewState3D::getSkyTurn(seer->environmentRotation), .light = seer->ambientIntensity * bake.light, .level = static_cast<float>(bake.levels - 1) * 0.5F, .revision = bake.revision};
            }

            untracedReason = buffer.scene->getState() == TraceScene3D::State::Unsupported ? std::string_view(buffer.scene->getReason()) : untracedReason;
        }
    }

    planVoxels(untracedReason);
    lightProbeGrids.planRays(probeWorlds, radianceVolumes, shared.quality.lightProbes.raysPerFrame, !appShown);
    shared.stats.lightProbeRays = static_cast<std::size_t>(lightProbeGrids.getRayCount());
    shared.degradations.add(Degradation3D::Kind::LightProbeGridRays, lightProbeGrids.countUntraced(), untracedReason, core::Log::Level::Info);

    if (traceMeshes) {
        traceMeshes->collect(shared.frame);
    }
}

// A view of a world that the device cannot hold as a scene draws as one without a volume.
void WorldLight3D::planVoxels(std::string_view untracedReason) {
    const std::span<ViewState3D> shown = std::span(shared.views).first(shared.viewCount);
    for (ViewState3D& view : shown) {
        view.volume.reset();
        view.voxels.reset();
        if (ViewState3D::readsVoxels(view)) {
            const math::Vec3 center = view.camera.position + view.camera.getForward() * view.needs.voxelCenterDistance;
            view.volume = radianceVolumes.claim(*view.world, view.world->getOrigin() + math::DVec3::fromVec3(center), view.needs.voxelSize, shared.quality.voxels.resolution);
        }
    }

    radianceVolumes.plan(probeWorlds, shared.quality.voxels.blocksPerFrame, !appShown);
    shared.degradations.add(Degradation3D::Kind::Effect, radianceVolumes.countUntraced(), untracedReason, core::Log::Level::Info);
    for (ViewState3D& view : shown) {
        if (view.volume) {
            view.voxels = radianceVolumes.find(*view.volume, view.world->getOrigin());
        }
    }
}

// The paths meet the environment of the world alone, since a lightmap serves every camera, and its lights take the mean of the clouds, which move on after the bake.
void WorldLight3D::takeBakeSky() {
    bakeSky.reset();
    bakeSkyWaits = false;
    const LightmapBakes3D::Subject subject = lightmapBakes.getSubject();
    if (!subject.world || !shared.shadersRead) {
        return;
    }

    const RenderWorld3D& world = *subject.world;
    bakeLights.assign(world.getLights().begin(), world.getLights().end());
    const std::optional<lighting3d::Environment3D>& environment = world.getEnvironment();
    if (!environment) {
        return;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    SkySight3D sight = SkySight3D::find(world, options, subject.place);
    if (SkyLights3D::isDimming(options, sight)) {
        CloudLayers3D& clouds = environments.getClouds();
        clouds.place(sight, *environment, shared.frame);
        std::array<math::Vec3, 2> arriving = SkyLights3D::findArriving(options, sight);
        const std::array<const SkyBodies3D::Body*, 2> bodies{&sight.bodies.sun, &sight.bodies.moon};
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            arriving[index] = arriving[index] * clouds.findShadow(*environment, sight, *bodies[index], true).light;
        }

        static_cast<void>(SkyDrawer3D::dimBodies(sight, arriving, bakeLights));
    }

    if (!EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities())) {
        lightmapBakes.fail(core::Failure{.code = "unsupported", .message = std::string(shared.deviceSupport.getReason(Degradation3D::Kind::Environment))});
        return;
    }

    // The programs of a sky compile in the background, and the paths start once its cube is there.
    const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(*environment, sight, shared.frame);
    bakeSkyWaits = !bake || (!bake->complete && !bake->follows);
    if (!bake) {
        return;
    }

    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const math::Quat turn = holdsAir ? math::Quat::identity() : (world.getEnvironmentRotation() * options.rotation).getNormalized();
    bakeSky = LightmapBakes3D::Sky{.cube = bake->cube, .turn = ViewState3D::getSkyTurn(turn), .light = options.ambientIntensity * bake->light, .revision = bake->revision};
}

// The sky that the paths read draws first, whether a view of the frame asked for it or not. A bake keeps every sample that it takes, so the passes of what its paths read compile inside the frame.
void WorldLight3D::updateLightmapBake() {
    if (!lightmapBakes.isBaking() || !shared.shadersRead) {
        return;
    }

    if (!traceMeshes) {
        traceMeshes.emplace(shared.device, shared.jobs);
    }

    lightmapBakes.update({.number = shared.frame, .lights = bakeLights, .sky = bakeSky, .skyWaits = bakeSkyWaits, .gpuTime = shared.gpuTime, .interval = shared.frameInterval}, *traceMeshes);
    // clang-format off
    shared.composer.getRenderGraph().addStep("haylen-lightmap-bake3d", [this](const graphics::RenderGraph&) {
        shared.pipelineWaits.setPatient(false);
        lightLayers.render();
        environments.bake(shared.frame);
        if (lightmapBakes.isTracing()) {
            lightmapBakes.trace();
        }
    });
    // clang-format on
}

} // namespace haylen::graphics3d
