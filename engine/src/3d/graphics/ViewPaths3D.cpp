#include "3d/graphics/ViewPaths3D.hpp"

#include <memory>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::graphics3d {

// The views that the app sees trace the paths of their cameras, while those that answer the engine, such as picks and the faces of reflection probes, draw their surfaces.
void ViewPaths3D::choosePaths(ViewState3D& view, const ViewSight3D& sight) {
    const Camera3D& camera = *sight.camera;
    const bool asked = camera.pathTracing && view.debugView == DebugView3D::None && !sight.picks && !sight.prepares && !sight.probeFace && !sight.measuresWhole && !sight.cells;
    const ViewEffect3D::Support support = asked ? shared.deviceSupport.getSupport(Degradation3D::Kind::PathTracing) : ViewEffect3D::Support{};
    view.traces = asked && support.state == ViewEffect3D::Support::State::Supported;
    view.pathRefusal = {};
    shared.degradations.add(Degradation3D::Kind::PathTracing, asked && !view.traces ? 1 : 0, support.reason, core::Log::Level::Info);
    if (!view.traces) {
        view.tracer.reset();
        return;
    }

    if (sight.eye) {
        view.pathRefusal = "The views of two eyes trace no paths, since the head of the person moves in every frame. Give the path tracing to a camera of one view.";
    } else if (camera.obliquePlane) {
        view.pathRefusal = "A camera with an oblique plane traces no paths. Take the plane away from the camera that traces them.";
    } else if (!camera.clipPlanes.empty()) {
        view.pathRefusal = "A camera with clip planes traces no paths. Take the planes away from the camera that traces them.";
    }
}

// The view shows its paths from the frame that gives every pixel a sample, and its surfaces until then.
void ViewPaths3D::planPaths(ViewState3D& view, const WorldBuffer3D& buffer) {
    if (!view.traces) {
        return;
    }

    if (!pathPrograms) {
        pathPrograms.emplace(shared.device, shared.shaders);
    }

    if (!view.tracer) {
        view.tracer = std::make_unique<PathTracer3D>(shared.device, viewLights.getLtcCells());
    }

    PathTracer3D::Frame planned{
        .options = *view.camera.pathTracing,
        .scene = *buffer.scene,
        .lightList = view.lightList,
        .viewMatrix = view.viewMatrix,
        .projection = view.steadyProjection,
        .nearPlane = view.camera.nearPlane,
        .width = view.width,
        .height = view.height,
        .layers = view.camera.layers,
        .surroundings = PathTracer3D::Surroundings::find(*view.world, view.camera),
        .refusal = view.pathRefusal,
        .worldChanged = buffer.changed,
        .gpuTime = shared.gpuTime,
        .interval = shared.frameInterval,
    };
    if (view.environment) {
        const EnvironmentBaker3D::Bake& bake = *view.environment;
        planned.sky = PathTracer3D::Sky{.cube = bake.cube, .turn = ViewState3D::getSkyTurn(view.environmentRotation), .diffuse = view.ambientIntensity * bake.light, .reflected = bake.reflectionIntensity, .lastLevel = bake.levels - 1, .number = bake.number, .revision = bake.steadyRevision};
    }

    view.tracer->update(*pathPrograms, planned);
    if (view.tracer->startedOver() && view.capture == 0) {
        view.skyTime = buffer.time;
    }

    view.traced = view.tracer->shows() ? buffer.scene.get() : nullptr;
    const PathTracing3D::Progress& progress = view.tracer->getProgress();
    shared.degradations.add(Degradation3D::Kind::PathTracing, progress.state == PathTracing3D::State::Unsupported ? 1 : 0, progress.reason, core::Log::Level::Info);
}

// The image lies over the background, with the depth of the opaque surfaces that it shows, so what the view draws after it stands among them.
void ViewPaths3D::drawPaths(const ViewState3D& view, AppliedState3D& applied) {
    surfaceDrawer.drawDepthSurfaces(view, DrawItem3D::Queue::Mask, ViewState3D::getViewBits(view), true, true);
    view.tracer->draw(*pathPrograms, shared.pipelineWaits, {.format = view.format, .depthFormat = view.depthFormat, .samples = view.samples, .exposure = view.exposure, .compresses = view.compresses, .fitsGamut = view.unsignedLight, .lights = view.lightsBuffer.getGpuBuffer(), .fogCells = binder.getFogCells(view)});
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
    applied = {};
}

} // namespace haylen::graphics3d
