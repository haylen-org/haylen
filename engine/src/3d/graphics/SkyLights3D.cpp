#include "3d/graphics/SkyLights3D.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

// A light that comes in almost along the water would stretch the picture without end.
const RenderWorld3D::Caustics* SkyLights3D::findCaustics(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept {
    constexpr float kLowest = -0.1F;
    const std::optional<RenderWorld3D::Caustics>& caustics = world.getCaustics();
    const bool shines = light.type == lighting3d::Light3D::Type::Directional && light.direction.y < kLowest && !light.cookie.isValid();
    return caustics && shines ? &*caustics : nullptr;
}

// The camera names the environment of the view, or else its world does, and the view takes the bake of that environment, turned by the rotation of its sky and then, for the environment of the world, by the environment rotation of the world. A device that bakes no environments draws the view without one, which the log says once.
void SkyLights3D::findEnvironment(ViewState3D& view) {
    const bool named = view.getEnvironment().has_value();
    if (!named && view.camera.clear == Camera3D::Clear::Environment) {
        throw std::invalid_argument("A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.");
    }

    takeSky(view);
    const bool lacks = named && !view.picks && !EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities());
    shared.degradations.add(Degradation3D::Kind::Environment, lacks ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::Environment), core::Log::Level::Info);
    const bool flattens = !shared.deviceSupport.marchesClouds() && shared.asksForCloudVolume(view);
    shared.degradations.add(Degradation3D::Kind::VolumetricClouds, flattens ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::VolumetricClouds), core::Log::Level::Info);
}

// A view asks for its sky as the app draws it, so the frame knows that its light still bakes, and once more as the frame ends, when its world holds the lights that the view draws. A view whose new sky is one of a shader goes on with the environment that it showed until that shader compiled and its light is there.
void SkyLights3D::takeSky(ViewState3D& view) {
    chooseSky(view);

    // The ambient light of a sky is on its way until the GPU handed it back after the bake, also after a change of the sky, whose old light the views of the app show meanwhile.
    if (view.awaitsSky || (view.environment && (!view.environment->ambient || view.environment->changes))) {
        view.waits.add(ViewWaits3D::Part::Sky);
    }
}

void SkyLights3D::chooseSky(ViewState3D& view) {
    if (view.skyFrame + 1 < shared.frame || view.skyWorld.lock() != view.world) {
        view.shownEnvironment.reset();
        view.skyTarget.reset();
    }

    view.skyFrame = shared.frame;
    view.skyWorld = view.world;
    view.heldEnvironment.reset();
    view.awaitsSky = false;
    view.sharpSky = false;
    takeEnvironment(view);

    const std::optional<lighting3d::Environment3D>& own = view.getOwnEnvironment();
    if (view.picks || !own || !EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities())) {
        return;
    }

    const lighting3d::Environment3D::Options& options = own->getOptions();
    const bool shows = view.showsSkyShader();
    if (shows && view.skyTarget) {
        const gpu::Device::PipelineState progress = skyShaders.getState(options.shader, *view.skyTarget, view.skyViews);
        view.sharpSky = progress == gpu::Device::PipelineState::Ready;
        view.awaitsSky = skyDrawer.awaitsSkyMotion(view, options.shader) || progress == gpu::Device::PipelineState::Compiling;
    }

    const bool lit = view.environment && (view.environment->ambient || options.sky != lighting3d::Environment3D::Sky::Shader);
    view.awaitsSky = view.awaitsSky || !lit || view.environment->pending;
    view.settling = view.settling || view.awaitsSky;
    if (!view.awaitsSky && !shows) {
        view.shownEnvironment = own->getId();
    }

    const bool replaces = view.shownEnvironment && *view.shownEnvironment != own->getId();
    if (!view.awaitsSky || !replaces || view.keepsPicture()) {
        return;
    }

    if (const lighting3d::Environment3D* shown = environments.findReady(*view.shownEnvironment)) {
        environments.excuse(*own, view.sight, shared.frame);
        view.heldEnvironment = *shown;
        takeEnvironment(view);
    }
}

bool SkyLights3D::holdsSkyTime(const ViewState3D& view) const noexcept {
    return drawsCapture(view) || (view.traces && view.tracer && view.tracer->shows());
}

bool SkyLights3D::drawsCapture(const ViewState3D& view) const noexcept {
    return view.capture != 0 && shared.capturedSky.tile == view.capture;
}

double SkyLights3D::findSkyTime(const ViewState3D& view, double now) {
    if (!holdsSkyTime(view)) {
        return now;
    }

    if (view.capture == 0) {
        return view.skyTime;
    }

    if (!shared.capturedSky.time) {
        shared.capturedSky.time = now;
    }

    return *shared.capturedSky.time;
}

void SkyLights3D::takeEnvironment(ViewState3D& view) {
    view.sky.reset();
    view.cloudShadows = {};
    view.dimsLights = false;
    view.marchesClouds = false;
    const std::optional<lighting3d::Environment3D>& environment = view.getEnvironment();
    if (view.picks || !environment) {
        view.environment.reset();
        return;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    view.sight = SkySight3D::find(*view.world, options, view.getSkyEye(), view.getWorldTurn());

    // The tiles of a capture stand at one time, for the clouds, for their shadows and for the light of the sky alike.
    if (drawsCapture(view)) {
        view.sight.time = findSkyTime(view, view.sight.time);
        view.sight.captured = CloudLayers3D::isMoving(options) || (options.sky == lighting3d::Environment3D::Sky::Shader && SkyShader3D::readsTime(options.shader));
    }

    environments.getClouds().place(view.sight, *environment, shared.frame);
    view.environment = environments.request(*environment, view.sight, shared.frame);
    view.ambientIntensity = options.ambientIntensity;
    if (!holdsAir) {
        view.environmentRotation = (view.getWorldTurn() * options.rotation).getNormalized();
        return;
    }

    view.environmentRotation = math::Quat::identity();
    view.arriving = findArriving(options, view.sight);
    if (CloudLayers3D::isVisible(options)) {
        shadeLights(view);
    }

    if (isDimming(options, view.sight)) {
        dimLights(view);
    }

    if (view.environment && view.camera.clear == Camera3D::Clear::Environment && options.background.blur == 0.0F) {
        view.sky = environments.requestSky(options.atmosphere, view.sight, shared.frame);
        view.marchesClouds = shared.deviceSupport.marchesClouds() && shared.asksForCloudVolume(view);
    }

    if (view.marchesClouds) {
        cloudVolumes.request(shared.frame);
    }
}

// A light throws one picture, so one with a cookie or over the caustics of a water takes the clouds evenly.
void SkyLights3D::shadeLights(ViewState3D& view) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        if (!bodies[index]->shines()) {
            continue;
        }

        const lighting3d::Light3D& light = view.world->getLights()[bodies[index]->place];
        const bool throwsPicture = light.cookie.isValid() || findCaustics(*view.world, light) != nullptr;
        view.cloudShadows[index] = environments.getClouds().findShadow(*view.getEnvironment(), view.sight, *bodies[index], throwsPicture);
        view.arriving[index] = view.arriving[index] * view.cloudShadows[index].light;
    }
}

std::array<math::Vec3, 2> SkyLights3D::findArriving(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) {
    if (!options.atmosphere.dimsLights) {
        return {math::Vec3{1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, 1.0F}};
    }

    const AirOptics3D optics(options.atmosphere);
    return {optics.getArriving(sight.height, sight.bodies.sun), optics.getArriving(sight.height, sight.bodies.moon) * optics.getMoonShare(sight)};
}

bool SkyLights3D::isDimming(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept {
    return options.sky == lighting3d::Environment3D::Sky::Atmosphere && (options.atmosphere.dimsLights || CloudLayers3D::isVisible(options) || sight.bodies.moon.phase < 1.0F);
}

// The copy of the lights keeps its memory, and takes the lights of the world again only when one of them changed.
void SkyLights3D::dimLights(ViewState3D& view) {
    const RenderWorld3D& world = *view.world;
    const std::span<const lighting3d::Light3D> lights = world.getLights();
    if (view.dimmedWorld.lock() != view.world || view.dimmedVersion != world.getLightsVersion() || view.dimmedLights.size() != lights.size()) {
        view.dimmedLights.assign(lights.begin(), lights.end());
        view.dimmedWorld = view.world;
        view.dimmedVersion = world.getLightsVersion();
    }

    view.dimsLights = SkyDrawer3D::dimBodies(view.sight, view.arriving, view.dimmedLights);
}

} // namespace haylen::graphics3d
