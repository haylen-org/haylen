#include "3d/graphics/ViewPlanner3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/TargetDepth3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// A view takes its slot with what it draws through and where it lands, inside the scissor of its camera, and returns its place among the views of the frame.
std::size_t ViewPlanner3D::addView(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight, const math::Rect2D& destination, int samples, gpu::Device::PixelFormat format) {
    ViewState3D& view = viewImages.takeSlot(world, sight);
    const Camera3D& given = *sight.camera;
    const DebugView3D shown = debugViewDrawer.findDebugView(sight);
    const bool sameCamera = view.givenCamera == given && view.debugView == shown;
    const bool debugged = view.debugView != DebugView3D::None || shown != DebugView3D::None;
    view.debugView = shown;
    if (shown != DebugView3D::None && !sameCamera) {
        DebugViewDrawer3D::takeDebugCamera(view.debugCamera, given);
    }

    // A slot that drew the frame before for the app shows a picture, which stays on the screen whatever its view asks for next.
    const bool drew = view.drawnFrame + 1 == shared.frame && view.capture == 0;
    view.shows = drew && sight.capture == 0 && !sight.probeFace && !sight.skyFace && !sight.impostor && !sight.cells;
    const Camera3D& asked = shown == DebugView3D::None ? given : view.debugCamera;
    const bool held = view.comingCamera != 0;
    const bool holds = readiness.holdsCamera(view, world, asked, view.shows && !debugged);
    if (holds) {
        samples = view.samples;
        format = view.format;
    }

    const Camera3D& camera = holds ? view.heldCamera : asked;
    const bool onScreen = sight.capture == 0 && !sight.cells && shared.composer.reachesScreen();
    viewPaths.choosePaths(view, sight, camera);
    const bool dynamic = sight.capture == 0 && !camera.renderHeight && !view.traces && camera.dynamicResolution.value_or(onScreen);
    const float scale = ViewImages3D::findScale(camera, sight.height) * (dynamic ? shared.adaptation.resolutionScale : 1.0F);
    const int width = ViewImages3D::scaleSide(sight.width, scale);
    const int height = ViewImages3D::scaleSide(sight.height, scale);

    // A slot that drew the frame before over the same area with the same cuts of its camera keeps what it drew through, for the motion and its antialiasing, and one that drew it at the same size too keeps the history of its effects.
    view.continues = view.drawnFrame + 1 == shared.frame && view.areaWidth == sight.width && view.areaHeight == sight.height && view.cuts == camera.cuts && view.capture == sight.capture;
    view.history = view.continues && view.width == width && view.height == height;
    if (view.continues) {
        view.previousViewMatrix = view.viewMatrix;
        view.previousProjection = view.projection;
        view.previousSteadyProjection = view.steadyProjection;
        view.previousViewProjection = view.viewProjection;
        view.previousReconstruction = shared.makeReconstruction(view);
        view.previousJitter = view.jitter;
    }

    // The matrices and the camera of the frame before look at the same places of the world from the origin that it has now.
    const math::DVec3 moved = world->getOrigin() - view.origin;
    view.origin = world->getOrigin();
    if (view.continues && moved != math::DVec3{}) {
        const math::Mat4 back = math::Mat4::fromLinear(math::Mat3::identity(), moved.toVec3());
        view.previousViewMatrix = view.previousViewMatrix * back;
        view.previousViewProjection = view.previousViewProjection * back;
        view.givenCamera.shiftOrigin(moved);
        shared.parameters.forgetDrawn();
    }

    // The renderer counts its frames from 1, so a slot that never drew holds the frame 0 and starts its own count at 0.
    view.slotFrame = view.drawnFrame == 0 ? 0 : view.slotFrame + 1;
    view.cuts = camera.cuts;
    view.capture = sight.capture;
    view.settling = false;
    view.number = sight.number;
    view.cells = sight.cells;
    view.onScreen = onScreen;

    // The image of a frame that reads the screen back holds the colors of sRGB alone, whatever the display shows.
    const bool displays = view.onScreen && shared.composer.getCurrentDestination() == 0;
    view.peak = displays ? shared.screenHeadroom : 1.0F;
    view.wideGamut = displays && shared.screenColorSpace == graphics::Texture::ColorSpace::DisplayP3 && camera.outputColorSpace == graphics::Texture::ColorSpace::Srgb;

    const std::array<float, 16>& rows = sight.viewMatrix.values;
    view.showsShadows = false;
    view.debug->begin({rows[0], rows[4], rows[8]}, {rows[1], rows[5], rows[9]}, world);
    view.tileFrame = sight.tileFrame;
    view.lockedExposure = sight.lockedExposure;
    view.measuresWhole = sight.measuresWhole;
    view.prepares = sight.prepares;
    view.like = sight.like;
    view.picks = sight.picks;
    view.feedsWorld = sight.feedsWorld;
    view.skyFace = sight.skyFace;
    view.without = sight.without;
    view.probeFace = sight.probeFace;
    view.impostor = sight.impostor;
    view.seesLiveProbes = false;
    view.grouped = sight.group != nullptr;
    view.leader = sight.leader.value_or(shared.viewCount);
    view.partner.reset();
    view.eyeLayer = -1;
    if (sight.group != nullptr) {
        view.group = *sight.group;
        view.groupProjection = sight.groupProjection;
    }

    const std::size_t into = shared.composer.getCurrentDestination();
    const bool writesTargetDepth = into != 0 && !sight.cells && TargetDepth3D::keepsDepth(shared.composer.getCaptureTarget(into));
    view.depthTarget = writesTargetDepth ? shared.composer.getCaptureTarget(into) : graphics::RenderTarget{};
    view.tile = sight.capture != 0 ? ViewState3D::scaleTile(sight.tile, scale) : ViewTile3D{.width = width, .height = height};
    view.areaTile = sight.capture != 0 ? sight.tile : ViewTile3D{.width = sight.width, .height = sight.height};

    view.cameraKept = view.history && sameCamera && held == holds;
    view.givenCamera = given;
    view.drawnFrame = shared.frame;
    view.waiting = false;
    view.coarse = false;
    view.measuredRates = false;
    view.world = world;
    view.camera = camera;
    view.camera.position = sight.position;
    view.camera.stereoEye = sight.eye.value_or(camera.stereoEye);

    // The view keeps the count that it draws, so one whose camera names none goes on with it while the programs of another quality compile.
    view.camera.samples = samples;
    skyLights.findEnvironment(view);
    view.seesAir = !sight.picks && shown == DebugView3D::None;
    view.fog = !view.seesAir ? std::nullopt : camera.fog ? camera.fog : world->getFog();
    view.area = sight.area;
    view.scissor = camera.scissor ? ViewState3D::placePart(*camera.scissor, destination).intersection(sight.area) : sight.area;
    view.channels = sight.channels;
    view.lines = sight.lines;
    view.parity = sight.parity;
    view.width = width;
    view.height = height;
    view.areaWidth = sight.width;
    view.areaHeight = sight.height;
    view.scale = scale;
    view.samples = samples;
    view.format = format;
    view.compresses = format == gpu::Device::PixelFormat::Rgba8Srgb;
    view.unsignedLight = format != gpu::Device::PixelFormat::Rgba16Float;
    // An antialiasing that gathers samples over frames moves the projection by its jitter of the frame, and the steady projection without it tells when the view holds still. A view whose antialiasing shows the image it kept draws without jitter, so the effects that read its depth after the antialiasing stay as still as that image.
    postChain.findAntialiasing(view, camera);
    const bool smaller = width <= sight.width && height <= sight.height && (width < sight.width || height < sight.height);
    view.upscales = view.antialiasingNeeds.upscales && camera.upscaling == Camera3D::Upscaling::Temporal && smaller;
    const int lightWidth = view.upscales ? sight.width : width;
    const int lightHeight = view.upscales ? sight.height : height;
    view.lightHolds = view.continues && view.lightWidth == lightWidth && view.lightHeight == lightHeight;
    view.lightWidth = lightWidth;
    view.lightHeight = lightHeight;
    const float enlarged = std::max(static_cast<float>(lightWidth) / static_cast<float>(width), static_cast<float>(lightHeight) / static_cast<float>(height));
    const bool showedPaths = std::exchange(view.traced, nullptr) != nullptr;
    const bool jitters = view.antialiasingNeeds.jitter && !(view.history && view.cameraKept && (view.resolved || showedPaths));
    view.jittered = jitters;
    view.jitter = jitters ? view.antialiasing->getJitter(ViewState3D::getEffectFrame(view), enlarged) : math::Vec2{};
    static_assert(std::has_single_bit(ViewEffect3D::kNoiseFrames) && kAlphaNoiseStride % 2 == 1);
    const std::uint64_t alphaStep = ViewState3D::getEffectFrame(view) % ViewEffect3D::kNoiseFrames * kAlphaNoiseStride % ViewEffect3D::kNoiseFrames;
    view.alphaNoise = jitters ? (static_cast<float>(alphaStep) + 0.5F) / static_cast<float>(ViewEffect3D::kNoiseFrames) : -1.0F;
    view.steadyProjection = sight.projection;
    view.viewMatrix = sight.viewMatrix;
    view.projection = view.antialiasingNeeds.jitter ? ViewState3D::applyJitter(sight.projection, view.jitter, width, height) : sight.projection;
    view.viewProjection = view.projection * sight.viewMatrix;
    view.planningViewProjection = sight.wholeProjection ? *sight.wholeProjection * sight.viewMatrix : view.viewProjection;
    view.planningProjection = sight.wholeProjection.value_or(sight.projection);
    if (sight.group != nullptr) {
        view.planningViewProjection = sight.groupProjection * sight.group->getViewMatrix();
        view.planningProjection = sight.groupProjection;
    }

    // An orthographic projection spreads its depth evenly along the distance already, so its views keep the depth of clip space.
    view.logarithmicDepth = camera.logarithmicDepth && camera.projection != Camera3D::Projection::Orthographic;
    view.prepassed = camera.depthPrepass && (!view.logarithmicDepth || shared.device.getGpu().getCapabilities().colorlessFragmentDepth);
    if (camera.depthPrepass && !view.prepassed && !prepassNoted) {
        prepassNoted = true;
        core::Log::info("This device loses the depth that a draw without color writes from its fragment stage, which logarithmic depth writes, so 3D views with logarithmic depth draw without their depth prepass here, with the same image.");
    }
    if (!view.continues) {
        view.previousViewMatrix = view.viewMatrix;
        view.previousProjection = view.projection;
        view.previousSteadyProjection = view.steadyProjection;
        view.previousViewProjection = view.viewProjection;
        view.previousJitter = view.jitter;
    }

    viewImages.placeDepth(view);
    if (!view.continues) {
        view.previousReconstruction = shared.makeReconstruction(view);
    }
    view.exposure = shown == DebugView3D::None ? camera.getAppliedExposure() : 1.0F;
    Camera3D::checkWhitePoint(camera.post.whitePoint);
    camera.post.grading.check();
    view.adapts = view.lockedExposure.isValid() || postChain.canAdapt(camera);

    // The view of the whole image of a capture takes its exposure at once, from images of its own.
    if (view.measuresWhole) {
        view.adapted = {};
    }
    postChain.findEffects(view);
    const RenderWorld3D::View shownView{.world = world, .camera = view.camera, .destination = view.onScreen ? shared.composer.getViewport().getVisibleRect() : destination, .pixels = {static_cast<float>(width), static_cast<float>(height)}, .viewer = sight.viewer.value_or(camera.position), .screenOrder = view.onScreen ? sight.order : std::nullopt, .hidden = sight.feedsWorld || sight.prepares};
    postChain.findPostEffects(view, shownView);
    const bool measures = sight.capture == 0 && !sight.probeFace && !sight.impostor && anchors.plan({.camera = given, .viewProjection = view.steadyProjection * view.viewMatrix, .worldChanged = world->hasChanged(), .frame = shared.frame});
    view.anchorCamera = measures ? &given : nullptr;
    view.sceneDepth.reset();
    view.weighs = camera.transparency == Camera3D::Transparency::Weighted && shared.deviceSupport.weighsTransparency(samples);
    view.tone = extensions.getToneMappings().find(camera.post.toneMapping)->second;
    if (sight.picks) {
        return shared.viewCount++;
    }

    const int wanted = camera.samples.value_or(shared.quality.samples.value_or(postChain.gathersSamples(camera) ? 0 : DeviceSupport3D::kDefaultSamples));
    const bool fewer = shown == DebugView3D::None && samples < wanted;
    shared.degradations.add(Degradation3D::Kind::ColorFormat, view.compresses && !camera.colorFormat ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::ColorFormat), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::Samples, fewer ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::Samples), core::Log::Level::Info);
    shared.degradations.add(Degradation3D::Kind::AutoExposure, camera.autoExposure && !view.adapts ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::AutoExposure));
    shared.stats.views += view.prepares ? 0U : 1U;
    world->seeParts(shownView);
    return shared.viewCount++;
}

// A view covers the viewport of its camera in the destination, in whole pixels that the resolution scale may not take past the largest image of the device, and a view whose viewport and scissor lie wholly outside the destination shows nothing, so it draws nothing. Each edge of the viewport rounds to the nearest pixel, so the image of the view lands on the pixels it covers without a resample, and views that share an edge meet without a gap or an overlap on every graphics API.
std::optional<ViewPlanner3D::Placement> ViewPlanner3D::placeView(const Camera3D& camera, const math::Rect2D& destination) {
    const math::Rect2D part = camera.getViewArea(destination);
    const float left = std::round(part.x);
    const float top = std::round(part.y);
    const math::Rect2D area{left, top, std::max(1.0F, std::round(part.getRight()) - left), std::max(1.0F, std::round(part.getBottom()) - top)};
    if (camera.scissor) {
        Camera3D::checkPart(*camera.scissor);
    }

    const auto [format, samples] = cameraChecks.checkCamera(camera);
    const math::Vec2 size{area.width, area.height};
    camera.checkScale();
    const int largest = shared.device.getGpu().getCapabilities().maxTextureSize;
    const float scale = ViewImages3D::findScale(camera, static_cast<int>(size.y));
    const int scaledWidth = ViewImages3D::scaleSide(static_cast<int>(size.x), scale);
    const int scaledHeight = ViewImages3D::scaleSide(static_cast<int>(size.y), scale);
    if (scaledWidth > largest || scaledHeight > largest) {
        throw std::invalid_argument(std::format("A 3D view of {} by {} pixels at the resolution scale {} draws {} by {} pixels, more than this device holds in an image, {} pixels on a side. Lower the {} of the camera.", size.x, size.y, scale, scaledWidth, scaledHeight, largest, camera.renderHeight ? "render height" : "resolution scale"));
    }

    const math::Rect2D shown = camera.scissor ? ViewState3D::placePart(*camera.scissor, destination).intersection(area) : area;
    if (shown.intersection(destination).isEmpty()) {
        return std::nullopt;
    }

    // A debug view draws one sample in each pixel, so the edges of its surfaces mix no values.
    const bool shows = shared.debugView != DebugView3D::None || camera.debugView != DebugView3D::None;
    return Placement{.area = area, .size = size, .format = format, .samples = shows ? 1 : samples};
}

} // namespace haylen::graphics3d
