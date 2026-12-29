#include "3d/graphics/ViewCaptures3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ObliqueView3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

void ViewCaptures3D::forgetCaptures() {
    if (!captures.empty()) {
        CaptureJob& job = captures.front();
        job.step = CaptureStep::Measure;
        job.number = ++shared.captureNumber;
        job.frames = 0;
        job.restarts = 0;
        job.exposure = {};
    }

    if (!skies.empty()) {
        skies.front().drawn = 0;
    }
}

void ViewCaptures3D::dropEndedCaptures() {
    std::erase_if(captures, [](const CaptureJob& job) { return job.owner.isEnded(); });
    std::erase_if(skies, [](const SkyJob& job) { return job.owner.isEnded(); });
}

void ViewCaptures3D::finishSkyFace() {
    if (!skies.empty()) {
        ++skies.front().drawn;
    }
}

// The tiles cover the image in rows from its top-left corner, each core at most a tile on a side, and each part reaches the guard band past its core within the image, since the whole image shows nothing past its edges.
void ViewCaptures3D::planCapture(CaptureJob& job, int tileSize) {
    const auto band = static_cast<float>(Renderer3D::kGuardBand);
    const auto width = static_cast<float>(job.width);
    const auto height = static_cast<float>(job.height);
    for (int top = 0; top < job.height; top += tileSize) {
        for (int left = 0; left < job.width; left += tileSize) {
            const math::Rect2D core{static_cast<float>(left), static_cast<float>(top), static_cast<float>(std::min(tileSize, job.width - left)), static_cast<float>(std::min(tileSize, job.height - top))};
            const float partLeft = std::max(0.0F, core.x - band);
            const float partTop = std::max(0.0F, core.y - band);
            const float partRight = std::min(width, core.x + core.width + band);
            const float partBottom = std::min(height, core.y + core.height + band);
            job.tiles.push_back({.core = core, .part = {partLeft, partTop, partRight - partLeft, partBottom - partTop}});
        }
    }
}

// The sentences of what the capture changes: the exposure that holds, the resolution scale that meets on whole pixels, the viewport and the scissor it leaves out, and what each effect, antialiasing and effect of the lens of the camera changes within the reach of a tile.
std::vector<std::string> ViewCaptures3D::describeCapture(const CaptureJob& job, const Camera3D& camera) const {
    std::vector<std::string> changes;
    if (job.adapts) {
        changes.emplace_back("The automatic exposure measures the whole view once and holds in every tile.");
    }

    if (const float asked = ViewImages3D::findScale(camera, job.height); job.scale != asked) {
        changes.push_back(std::format("The capture draws at the resolution scale {} instead of {}, so its tiles meet on whole pixels.", job.scale, asked));
    }

    if (camera.viewport != math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F} || camera.scissor) {
        changes.emplace_back("The capture draws the whole view of the camera, without its viewport and its scissor.");
    }

    for (const std::string& name : camera.effects) {
        std::ranges::move(extensions.getEffects().find(name)->second->value->getTileChanges(job.reach), std::back_inserter(changes));
    }

    if (!camera.antialiasing.empty()) {
        std::ranges::move(extensions.getAntialiasings().find(camera.antialiasing)->second->value->getTileChanges(job.reach), std::back_inserter(changes));
    }

    for (const Camera3D::PostEffect& effect : camera.post.effects) {
        std::ranges::move(extensions.getPostEffects().find(effect.name)->second->value->getTileChanges(job.reach, effect.settings), std::back_inserter(changes));
    }

    return changes;
}

// The capture that runs adds the view of its step to the frame: the whole view at a size within `kExposureSide`, which measures the exposure and what the effects of every tile share, or its tile with the guard band, through the projection of that part of the whole image, into a target of the size of the part.
void ViewCaptures3D::drawCapture(CaptureJob& job, graphics::FrameSource& source) {
    // A tile hears only after its frame that levels of its meshes and textures or chunks of its terrain are on their way, so it draws on until they arrived, as far as its frames go.
    if (job.step == CaptureStep::Read && job.frames < Renderer3D::kMaxTileFrames && (shared.device.isStreaming() || job.world->isLoading())) {
        job.step = CaptureStep::Drawing;
    }

    if (job.step == CaptureStep::Read) {
        readCapture(job);
        return;
    }

    if (job.step == CaptureStep::Reading) {
        return;
    }

    if (shared.capturedSky.id != job.id) {
        shared.capturedSky = {.id = job.id};
    }

    shared.capturedSky.tile = job.number;
    static_cast<void>(ViewState3D::followCamera(*job.world, job.origin, job.camera));
    const bool measures = job.step == CaptureStep::Measure;
    const CaptureTile whole{.core = {0.0F, 0.0F, static_cast<float>(job.width), static_cast<float>(job.height)}, .part = {0.0F, 0.0F, static_cast<float>(job.width), static_cast<float>(job.height)}};
    const CaptureTile& tile = measures ? whole : job.tiles[job.tile];
    const float shrink = measures ? std::min(1.0F, static_cast<float>(Renderer3D::kExposureSide) / static_cast<float>(std::max(job.width, job.height))) : 1.0F;
    const int width = std::max(1, static_cast<int>(std::lround(tile.part.width * shrink)));
    const int height = std::max(1, static_cast<int>(std::lround(tile.part.height * shrink)));
    const math::Vec2 kept = job.target.isValid() ? job.target.getSize() : math::Vec2{};
    if (static_cast<int>(kept.x) != width || static_cast<int>(kept.y) != height) {
        job.target = shared.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
    }

    const math::Vec2 wholeSize{static_cast<float>(job.width), static_cast<float>(job.height)};
    if (std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(job.camera, wholeSize)) {
        job.camera = std::move(*background);
    }

    const auto [format, samples] = cameraChecks.checkCamera(job.camera);
    const math::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    const math::Mat4 wholeProjection = job.camera.getProjectionMatrix(wholeSize, shared.depth.depthRange, shared.depth.reversedDepth);
    const ViewSight3D sight{
        .camera = &job.camera,
        .position = job.camera.position,
        .width = width,
        .height = height,
        .viewMatrix = job.camera.getViewMatrix(),
        .projection = measures ? job.camera.getProjectionMatrix(size, shared.depth.depthRange, shared.depth.reversedDepth) : ViewState3D::cropProjection(wholeProjection, tile.part, job.width, job.height),
        .area = {0.0F, 0.0F, size.x, size.y},
        .tile = {.x = static_cast<int>(tile.part.x), .y = static_cast<int>(tile.part.y), .width = measures ? width : job.width, .height = measures ? height : job.height, .reach = measures ? 0 : Renderer3D::kGuardBand, .capture = job.id},
        .wholeProjection = measures ? std::nullopt : std::optional(wholeProjection),
        .capture = job.number,
        .tileFrame = job.frames,
        .lockedExposure = job.exposure,
        .measuresWhole = measures,
    };
    shared.captureInto(job.target, math::Color::transparent(), [&] { shared.composer.addEntry(source, viewPlanner.addView(job.world, sight, {0.0F, 0.0F, size.x, size.y}, samples, format), 0); });
}

// The read of a tile lands on the frame thread, where the core of the tile goes into its place in the image, and the next tile or the end of the capture follows. A read of a capture that left, since its owner ended, lands on nothing.
void ViewCaptures3D::readCapture(CaptureJob& job) {
    job.step = CaptureStep::Reading;
    // clang-format off
    shared.device.readTarget(job.target, [this, number = job.number](const core::Result<graphics::Image>& read) {
        if (captures.empty() || captures.front().number != number) {
            return;
        }

        CaptureJob& running = captures.front();
        if (!read.isOk()) {
            const Renderer3D::CaptureCallback done = std::move(running.done);
            captures.erase(captures.begin());
            done(read.getFailure());
            return;
        }

        const CaptureTile& tile = running.tiles[running.tile];
        const graphics::Image::Area core{.x = static_cast<int>(tile.core.x - tile.part.x), .y = static_cast<int>(tile.core.y - tile.part.y), .width = static_cast<int>(tile.core.width), .height = static_cast<int>(tile.core.height)};
        running.image.blit(read.getValue(), core, static_cast<int>(tile.core.x), static_cast<int>(tile.core.y));
        ++running.tile;
        if (running.tile < running.tiles.size()) {
            running.step = CaptureStep::Drawing;
            running.number = ++shared.captureNumber;
            running.frames = 0;
            running.restarts = 0;
            return;
        }

        Renderer3D::Capture capture{.image = std::move(running.image), .tiles = static_cast<int>(running.tiles.size()), .changes = std::move(running.changes)};
        const Renderer3D::CaptureCallback done = std::move(running.done);
        captures.erase(captures.begin());
        done(std::move(capture));
    }, captureReads.getLifetime());
    // clang-format on
}

// After a frame, the view of the whole image of a capture hands its exposure to the tiles, and a tile whose effects and antialiasing hold still, or that drew `kMaxTileFrames` frames, waits for its read, which `drawCapture` starts once nothing of it loads.
void ViewCaptures3D::finishCaptureFrame(ViewState3D& view) {
    CaptureJob& job = captures.front();
    if (view.measuresWhole) {
        job.exposure = view.adapts ? view.adapted[view.adaptedIndex] : graphics::RenderTarget{};
        view.adapted = {};
        job.step = CaptureStep::Drawing;
        job.number = ++shared.captureNumber;
        job.frames = 0;
        job.restarts = 0;
        return;
    }

    // A tile waits for every sample of its paths, unless the world goes on changing under it.
    if (view.tracer && view.tracer->isGathering()) {
        job.restarts += view.tracer->startedOver() ? 1U : 0U;
        if (job.restarts < Renderer3D::kMaxTileFrames) {
            return;
        }
    }

    // The light of the sky arrives some frames after a tile first asked for it, and the tile then starts over, so every tile gathers the same noise from its first frame on.
    const bool lights = view.awaitsSky || (view.sight.captured && view.environment && view.environment->follows);
    if (lights && job.restarts < Renderer3D::kMaxTileFrames) {
        ++job.restarts;
        job.number = ++shared.captureNumber;
        job.frames = 0;
        return;
    }

    ++job.frames;
    if (!view.settling || job.frames >= Renderer3D::kMaxTileFrames) {
        job.step = CaptureStep::Read;
    }
}

// The faces of a sky draw in one frame, each a view of a right angle into an image of half floats, and they draw again in every frame until one drew all of them whole.
void ViewCaptures3D::drawSkyFaces(SkyJob& job, graphics::FrameSource& source) {
    static_cast<void>(ViewState3D::followCamera(*job.world, job.origin, job.camera));
    const int side = job.resolution;
    const math::Vec2 size{static_cast<float>(side), static_cast<float>(side)};
    const auto [format, samples] = cameraChecks.checkCamera(ViewState3D::makeSkyCamera(job.camera, 0));
    job.drawn = 0;
    for (std::size_t face = 0; face < ViewState3D::kSkyFaces.size(); ++face) {
        const Camera3D camera = ViewState3D::makeSkyCamera(job.camera, face);
        graphics::RenderTarget& target = job.targets[face];
        if (!target.isValid()) {
            target = shared.device.createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}});
        }

        const ViewSight3D sight{.camera = &camera, .position = camera.position, .width = side, .height = side, .viewMatrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix(size, shared.depth.depthRange, shared.depth.reversedDepth), .area = {0.0F, 0.0F, size.x, size.y}, .feedsWorld = true, .skyFace = true};
        shared.captureInto(target, math::Color::transparent(), [&] { shared.composer.addEntry(source, viewPlanner.addView(job.world, sight, sight.area, samples, format), 0); });
    }
}

// The faces hold the clouds that the views drew, and no sky but an atmosphere takes layers of them.
void ViewCaptures3D::giveSky(const SkyJob& job) {
    lighting3d::Environment3D environment = job.environment;
    lighting3d::Environment3D::Options options = environment.getOptions();
    for (std::size_t face = 0; face < ViewState3D::kSkyFaces.size(); ++face) {
        options.faces[face] = job.targets[face].getTexture();
    }

    options.sky = lighting3d::Environment3D::Sky::Faces;
    options.clouds = {};
    environment.setOptions(options);
}

void ViewCaptures3D::capture(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::CaptureOptions& options, Renderer3D::CaptureCallback done, core::Lifetime owner) {
    if (!world) {
        throw std::invalid_argument("A capture of a 3D view needs a render world to draw.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("A capture draws one view, so it takes a camera without stereo.");
    }

    if (options.width < 1 || options.height < 1 || options.width > graphics::Image::kMaxSide || options.height > graphics::Image::kMaxSide) {
        throw std::invalid_argument(std::format("A capture of a 3D view must be from 1 to {} pixels on a side.", graphics::Image::kMaxSide));
    }

    // The resolution scale rounds to a 64th, so the tiles, which start at multiples of 64 pixels, start on whole pixels of the views that draw them.
    camera.checkScale();
    const float asked = ViewImages3D::findScale(camera, options.height);
    const float scale = std::max(1.0F, std::round(asked * static_cast<float>(Renderer3D::kTileAlignment))) / static_cast<float>(Renderer3D::kTileAlignment);
    const int largest = shared.device.getGpu().getCapabilities().maxTextureSize;
    const int fitting = static_cast<int>(std::floor((static_cast<float>(largest) / std::max(scale, 1.0F) - 2.0F * Renderer3D::kGuardBand) / Renderer3D::kTileAlignment)) * Renderer3D::kTileAlignment;
    if (fitting < Renderer3D::kTileAlignment) {
        throw std::invalid_argument(std::format("This device holds images of {} pixels on a side, too few for a tile of a capture with its guard band at the resolution scale {}. Lower the resolution scale of the camera.", largest, scale));
    }

    const int tileSize = options.tileSize == 0 ? std::min(Renderer3D::kTileSize, fitting) : options.tileSize;
    if (tileSize < Renderer3D::kTileAlignment || tileSize > fitting || tileSize % Renderer3D::kTileAlignment != 0) {
        throw std::invalid_argument(std::format("The tile size of a capture must be a multiple of {} from {} to {}, the largest tile that this device draws with its guard band at the resolution scale {}.", Renderer3D::kTileAlignment, Renderer3D::kTileAlignment, fitting, scale));
    }

    Camera3D drawn = camera;
    drawn.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    drawn.scissor.reset();
    drawn.resolutionScale = scale;
    drawn.renderHeight.reset();
    static_cast<void>(cameraChecks.checkCamera(drawn));

    const math::DVec3 origin = world->getOrigin();
    CaptureJob job{.world = std::move(world), .camera = drawn, .origin = origin, .width = options.width, .height = options.height, .scale = scale, .reach = static_cast<int>(std::lround(static_cast<float>(Renderer3D::kGuardBand) * scale))};
    job.step = CaptureStep::Measure;
    job.adapts = postChain.canAdapt(drawn);
    job.id = ++shared.captureNumber;
    job.number = job.id;
    job.image = graphics::Image(options.width, options.height);
    job.changes = describeCapture(job, camera);
    job.done = owner.guard(std::move(done));
    job.owner = owner;
    planCapture(job, tileSize);
    captures.push_back(std::move(job));
    shared.shaders.preload();
}

void ViewCaptures3D::captureSky(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, lighting3d::Environment3D environment, const Renderer3D::SkyOptions& options, Renderer3D::SkyCallback done, core::Lifetime owner) {
    if (!world) {
        throw std::invalid_argument("A capture of a sky needs a render world to draw.");
    }

    if (options.resolution < 1 || options.resolution > lighting3d::Environment3D::kMaxResolution) {
        throw std::invalid_argument(std::format("The resolution of a captured sky must be from 1 to {} pixels.", lighting3d::Environment3D::kMaxResolution));
    }

    if (camera.obliquePlane) {
        throw std::invalid_argument("A sky looks in every direction, so the camera that captures it takes no oblique plane.");
    }

    if (camera.clear == Camera3D::Clear::Image) {
        throw std::invalid_argument("A sky looks in every direction, so the camera that captures it clears to a color instead of a background image, which fits one view.");
    }

    static_cast<void>(cameraChecks.checkCamera(ViewState3D::makeSkyCamera(camera, 0)));
    const math::DVec3 origin = world->getOrigin();
    skies.push_back({.world = std::move(world), .camera = camera, .origin = origin, .environment = std::move(environment), .resolution = options.resolution, .done = owner.guard(std::move(done)), .owner = owner});
    shared.shaders.preload();
}

// The environment takes the faces in the frame after the one that drew all of them whole, so no sky lacks what still compiled or the light that was still on its way.
void ViewCaptures3D::drawNextSky(graphics::FrameSource& source) {
    if (!skies.empty() && skies.front().drawn == ViewState3D::kSkyFaces.size()) {
        const SkyJob sky = std::move(skies.front());
        skies.erase(skies.begin());
        giveSky(sky);
        sky.done({});
    }

    if (skies.empty()) {
        return;
    }

    try {
        drawSkyFaces(skies.front(), source);
    } catch (const std::invalid_argument& error) {
        const Renderer3D::SkyCallback done = std::move(skies.front().done);
        skies.erase(skies.begin());
        done(core::Failure::from(error));
    }
}

void ViewCaptures3D::drawNextCapture(graphics::FrameSource& source) {
    if (captures.empty()) {
        return;
    }

    try {
        drawCapture(captures.front(), source);
    } catch (const std::invalid_argument& error) {
        const Renderer3D::CaptureCallback done = std::move(captures.front().done);
        captures.erase(captures.begin());
        done(core::Failure::from(error));
    }
}

} // namespace haylen::graphics3d
