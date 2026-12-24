#include "3d/graphics/SkyDrawer3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

void SkyDrawer3D::loadSkyShader() {
    if (!skyShader) {
        skyShader = shared.shaders.get("sky3d");
        skyShader->prepareWithout(shared.device, CloudLayers3D::kFeature);
    }
}

void SkyDrawer3D::drawSky(ViewState3D& view) {
    if (ViewState3D::showsBackground(view)) {
        drawBackground(view);
    }

    if (ViewState3D::fogsBackground(view)) {
        drawBackgroundFog(view);
    }
}

// The fog in front of the background covers the pixels of the view that no opaque or masked surface covers, along the ray of each pixel.
void SkyDrawer3D::drawBackgroundFog(const ViewState3D& view) {
    loadSkyShader();
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::Pipeline pipeline = getSkyPipeline(view, SkyProgram::Fog);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    binder.bindLights(bindings, view, view.lightsBuffer);
    gpu.applyBindings(bindings);

    const math::Vec3 forward = view.camera.getForward();
    const float parallel = view.camera.projection == Camera3D::Projection::Orthographic ? 1.0F : 0.0F;
    const SkyFogBlock block{.toWorld = shared.getSkyToWorld(view).values, .place = ViewState3D::getSkyPlace(view), .facing = {forward.x, forward.y, forward.z, parallel}};
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
    if (view.eyeLayer == 0) {
        const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
        gpu.applyUniforms(kSkyEyesBlock, std::as_bytes(std::span(view.stereoBlock.eye)));
    } else {
        const SkyDepthBlock far{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&far, 1)));
    }

    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

// The background image covers the pixels of the view that no opaque or masked surface covers, at the farthest depth, fitted to the aspect of its projection, and draws over the clear color by its alpha, and each eye of a pass of two views shows its own image. The background of the environment covers them the same way, and a view whose device bakes no environment keeps the clear color there.
void SkyDrawer3D::drawBackground(ViewState3D& view) {
    loadSkyShader();
    if (view.camera.clear == Camera3D::Clear::Environment) {
        if (view.environment) {
            drawEnvironmentBackground(view);
        } else if (view.awaitsSky) {
            shared.pipelineWaits.add();
        }
        return;
    }

    if (view.camera.background.projection != Camera3D::BackgroundProjection::Flat) {
        drawPanoramaBackground(view);
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const SkyBlock block = getSkyBlock(view, background.transform * getBackgroundPlace(view, true));
    const SkyDepthBlock far{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};

    const bool stereo = view.eyeLayer == 0;
    const gpu::Device::Pipeline pipeline = getSkyPipeline(view, SkyProgram::Image);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    binder.bindTexture(bindings, 0, background.image);
    if (!stereo) {
        gpu.applyBindings(bindings);
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++shared.stats.drawCalls;
        ++shared.stats.pipelineChanges;
        return;
    }

    const ViewState3D& second = shared.views[*view.partner];
    const Camera3D::Background& secondBackground = second.camera.background;
    const SkyBlock secondBlock = getSkyBlock(second, secondBackground.transform * getBackgroundPlace(second, true));
    const SkyStereoBlock eyeBlock = joinSkyBlocks(block, secondBlock);
    binder.bindTexture(bindings, 1, secondBackground.image);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

// The depth of the background turns each distance along the view into the depth of the graphics API through the terms of the projection that hold the distance, which every projection of a camera without an oblique plane keeps apart from the place across the view. The draw comes first and covers every pixel, with the background image of a view that clears to it, so the surfaces that draw after it pass only where they stand nearer than what the image shows. Each eye of a pass of two views shows its own image and depth.
void SkyDrawer3D::drawBackgroundDepth(const ViewState3D& view) {
    loadSkyShader();
    gpu::Device& gpu = shared.device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const bool showsImage = view.camera.clear == Camera3D::Clear::Image;
    const bool stereo = view.eyeLayer == 0;
    const BackgroundDepthBlock block = getBackgroundDepthBlock(view);

    const gpu::Device::Pipeline pipeline = getBackgroundDepthPipeline(view, showsImage);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    binder.bindTexture(bindings, 0, background.image);
    binder.bindTexture(bindings, 1, background.depth);
    if (!stereo) {
        const SkyDepthBlock far{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyBindings(bindings);
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++shared.stats.drawCalls;
        ++shared.stats.pipelineChanges;
        return;
    }

    const ViewState3D& second = shared.views[*view.partner];
    const BackgroundDepthBlock secondBlock = getBackgroundDepthBlock(second);
    const BackgroundDepthStereoBlock eyeBlock{
        .image = joinSkyBlocks(block.image, secondBlock.image),
        .depthAcross = {block.depthAcross, secondBlock.depthAcross},
        .depthDown = {block.depthDown, secondBlock.depthDown},
        .depthTerms = {block.depthTerms, secondBlock.depthTerms},
        .depthPlace = block.depthPlace,
    };
    binder.bindTexture(bindings, 2, second.camera.background.image);
    binder.bindTexture(bindings, 3, second.camera.background.depth);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

// The block of the depth of the background of one view: its image, the rows that take a point of the view to the texture coordinates of its depth, the terms of its projection and the place of the depth.
SkyDrawer3D::BackgroundDepthBlock SkyDrawer3D::getBackgroundDepthBlock(const ViewState3D& view) const {
    const Camera3D::Background& background = view.camera.background;
    const math::Mat3 depthPlace = background.depthTransform * getBackgroundPlace(view, false);
    const std::array<float, 16>& projection = view.projection.values;
    const float farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F;
    const bool fromMinusOne = shared.depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;

    BackgroundDepthBlock block{
        .image = getSkyBlock(view, background.transform * getBackgroundPlace(view, true)),
        .depthAcross = {depthPlace.get(0, 0), depthPlace.get(0, 1), depthPlace.get(0, 2), 0.0F},
        .depthDown = {depthPlace.get(1, 0), depthPlace.get(1, 1), depthPlace.get(1, 2), 0.0F},
        .depthTerms = {projection[10], projection[14], projection[11], projection[15]},
        .depthPlace = {farDepth, fromMinusOne ? 1.0F : 0.0F, 0.0F, 0.0F},
    };
    block.image.pixels[2] = view.camera.clear == Camera3D::Clear::Image ? 1.0F : 0.0F;
    return block;
}

// The points of a tile move to their place in the whole image that it draws a part of, fitted to the background image or stretched over the view, and the transforms of the background then take them to where its image and its depth are read.
math::Mat3 SkyDrawer3D::getBackgroundPlace(const ViewState3D& view, bool fitsImage) const {
    const Camera3D::Background& background = view.camera.background;
    const std::array<float, 16>& projection = view.projection.values;
    const float aspect = view.capture != 0 ? static_cast<float>(view.tile.width) / static_cast<float>(view.tile.height) : std::abs(projection[5] / projection[0]);
    const std::array<float, 4> whole = fitsImage ? ViewState3D::getBackgroundFit(background, aspect) : std::array<float, 4>{1.0F, 1.0F, 0.0F, 0.0F};
    const float acrossShare = static_cast<float>(view.width) / static_cast<float>(view.tile.width);
    const float downShare = static_cast<float>(view.height) / static_cast<float>(view.tile.height);
    const float left = static_cast<float>(view.tile.x) / static_cast<float>(view.tile.width);
    const float top = static_cast<float>(view.tile.y) / static_cast<float>(view.tile.height);
    return math::Mat3::fromColumns({whole[0] * acrossShare, 0.0F, 0.0F}, {0.0F, whole[1] * downShare, 0.0F}, {whole[0] * left + whole[2], whole[1] * top + whole[3], 1.0F});
}

SkyDrawer3D::SkyBlock SkyDrawer3D::getSkyBlock(const ViewState3D& view, const math::Mat3& place) const {
    const Camera3D::Background& background = view.camera.background;
    return {
        .across = {place.get(0, 0), place.get(0, 1), place.get(0, 2), 0.0F},
        .down = {place.get(1, 0), place.get(1, 1), place.get(1, 2), 0.0F},
        .settings = {background.intensity * view.exposure, view.compresses ? 1.0F : 0.0F, background.fit == Camera3D::BackgroundFit::Contain ? 1.0F : 0.0F, background.image.isSampledEncoded() ? 1.0F : 0.0F},
        .pixels = {static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, view.unsignedLight ? 1.0F : 0.0F},
        .stereo = {static_cast<float>(background.layout), static_cast<float>(view.camera.stereoEye), 0.0F, 0.0F},
    };
}

// A panorama of the background looks along the direction of each pixel of the whole image that the view draws a part of, as the background of the environment does, into the equirectangular image through the transform of the background, turned by its rotation, and the eye of each view reads its half of a stereo image.
void SkyDrawer3D::drawPanoramaBackground(const ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const SkyBlock image = getSkyBlock(view, background.transform);
    const bool stereo = view.eyeLayer == 0;
    const gpu::Device::Pipeline pipeline = getSkyPipeline(view, SkyProgram::Panorama);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    binder.bindTexture(bindings, 0, background.image);
    if (!stereo) {
        SkyPanoramaBlock block{.place = ViewState3D::getSkyPlace(view), .image = image, .turn = getPanoramaTurn(background)};
        std::ranges::copy(shared.getSkyToWorld(view).values, block.toWorld.begin());
        const SkyDepthBlock far{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyBindings(bindings);
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++shared.stats.drawCalls;
        ++shared.stats.pipelineChanges;
        return;
    }

    // Each eye of a pass of two views shows the panorama of its own camera, which the vertex stage looks through the matrix of the eye.
    const ViewState3D& second = shared.views[*view.partner];
    const Camera3D::Background& secondBackground = second.camera.background;
    const SkyPanoramaStereoBlock eyeBlock{
        .image = joinSkyBlocks(image, getSkyBlock(second, secondBackground.transform)),
        .turn = {getPanoramaTurn(background), getPanoramaTurn(secondBackground)},
    };
    binder.bindTexture(bindings, 1, secondBackground.image);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

// The block of the background image of both eyes of a pass of two views, from the block of each eye.
SkyDrawer3D::SkyStereoBlock SkyDrawer3D::joinSkyBlocks(const SkyBlock& first, const SkyBlock& second) noexcept {
    return {.across = {first.across, second.across}, .down = {first.down, second.down}, .settings = {first.settings, second.settings}, .pixels = first.pixels, .stereo = {first.stereo, second.stereo}};
}

// The turn of a panorama around the up axis, its cosine and the negative of its sine, and 1 for a panorama of the half turn in front.
std::array<float, 4> SkyDrawer3D::getPanoramaTurn(const Camera3D::Background& background) noexcept {
    const float half = background.projection == Camera3D::BackgroundProjection::Equirect180 ? 1.0F : 0.0F;
    return {std::cos(background.rotation), -std::sin(background.rotation), half, 0.0F};
}

// The background of the environment looks along the direction of each pixel of the view, through the projection and the turn of the view without its position, into the reflection cube at the level of its blur, turned by the rotation of the sky after its own and lit by its own intensity.
void SkyDrawer3D::drawEnvironmentBackground(ViewState3D& view) {
    view.skyTarget = SkyShader3D::Target{.format = view.format, .depthFormat = view.depthFormat, .reversedDepth = shared.depth.reversedDepth, .samples = view.samples};
    view.skyViews = ViewState3D::getViews(view);
    if (ViewState3D::showsSkyShader(view) && drawSkyShader(view)) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    const lighting3d::Environment3D::Background& background = options.background;
    const math::Quat rotation = options.sky == lighting3d::Environment3D::Sky::Atmosphere ? math::Quat::identity() : (view.environmentRotation * background.rotation).getNormalized();
    const EnvironmentBaker3D::Bake& bake = *view.environment;
    const math::Mat4 toWorld = shared.getSkyToWorld(view);

    SkyEnvironmentBlock block{
        .place = ViewState3D::getSkyPlace(view),
        .settings = {background.intensity * view.exposure * (view.sky ? view.sky->scale * options.intensity : bake.light), view.compresses ? 1.0F : 0.0F, background.blur * static_cast<float>(bake.levels - 1), view.unsignedLight ? 1.0F : 0.0F},
        .turn = ViewState3D::getSkyTurn(rotation),
    };
    std::ranges::copy(toWorld.values, block.toWorld.begin());
    const SkyDepthBlock far{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};

    const bool holdsBodies = options.sky == lighting3d::Environment3D::Sky::Gradient || options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const bool stereo = view.eyeLayer == 0;
    const bool cloudy = ViewState3D::showsClouds(view);
    const gpu::Device::Pipeline pipeline = getSkyPipeline(view, cloudy ? SkyProgram::CloudyBodies : holdsBodies ? SkyProgram::Bodies : background.ground ? SkyProgram::Ground : SkyProgram::Environment);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = bake.cube;
    bindings.samplers[0] = shared.linearSampler;
    if (holdsBodies) {
        bindings.textures[1] = view.sky ? view.sky->table : shared.device.getWhiteTexture().getResource()->getImage();
        bindings.samplers[1] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat});
    }
    if (cloudy) {
        environments.getClouds().bind(bindings, *view.sky);
    }
    gpu.applyBindings(bindings);
    if (cloudy) {
        const CloudLayers3D::Block layers = CloudLayers3D::makeBlock(options, view.sight, view.sky->scale, view.marchesClouds ? CloudLayers3D::Share::Behind : CloudLayers3D::Share::Flat);
        gpu.applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&layers, 1)));
    }

    if (stereo) {
        const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    } else {
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&far, 1)));
    }

    if (holdsBodies) {
        const SkyBodiesBlock bodies = makeBodiesBlock(view, block);
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&bodies, 1)));
    } else if (background.ground) {
        const math::Vec3 first = ViewState3D::getGroundEye(view, *background.ground);
        const math::Vec3 second = stereo ? ViewState3D::getGroundEye(shared.views[*view.partner], *background.ground) : first;
        const SkyGroundBlock ground{
            .environment = block,
            .ground = {background.ground->radius, background.ground->height, 0.0F, 0.0F},
            .eye = {{{first.x, first.y, first.z, 0.0F}, {second.x, second.y, second.z, 0.0F}}},
        };
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&ground, 1)));
    } else {
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
    }

    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

bool SkyDrawer3D::awaitsSkyMotion(const ViewState3D& view, const graphics::Shader& shader) {
    return view.motion.isValid() && skyShaders.getMotionState(shader, view.depthFormat, shared.depth.reversedDepth, view.skyViews) == gpu::Device::PipelineState::Compiling;
}

// The shader runs for each pixel, so its sky stays sharp at any size of the view. A view shows the cube of the sky while its program compiles, and one that never showed a sky waits for it. The first frame of a sky waits for the program of its motion too, since the temporal effects would smear a sky that moves without it, while a view that starts to follow motion under a sky that it shows goes on with that sky.
bool SkyDrawer3D::drawSkyShader(ViewState3D& view) {
    const lighting3d::Environment3D& environment = *ViewState3D::getEnvironment(view);
    const lighting3d::Environment3D::Options& options = environment.getOptions();
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toWorld{shared.getSkyToWorld(view), view.skyViews > 1 ? shared.getSkyToWorld(shared.views[*view.partner]) : math::Mat4::identity()};
    const SkyShader3D::View shown{
        .toWorld = std::span(toWorld).first(static_cast<std::size_t>(view.skyViews)),
        .place = ViewState3D::getSkyPlace(view),
        .light = options.background.intensity * view.exposure * options.intensity,
        .compresses = view.compresses,
        .unsignedLight = view.unsignedLight,
    };
    const bool shows = view.shownEnvironment == environment.getId() && !ViewState3D::keepsPicture(view);
    const bool awaitsMotion = awaitsSkyMotion(view, options.shader) && !shows;
    const gpu::Device::PipelineState progress = skyShaders.getState(options.shader, *view.skyTarget, view.skyViews);
    if (progress == gpu::Device::PipelineState::Compiling || awaitsMotion) {
        view.settling = true;
        if (!view.shownEnvironment || ViewState3D::keepsPicture(view)) {
            shared.pipelineWaits.add();
        }
        return false;
    }

    // The second eye of a pass of two views draws no background of its own, so it takes what the pass showed.
    view.shownEnvironment = environment.getId();
    if (view.skyViews > 1) {
        ViewState3D& second = shared.views[*view.partner];
        second.shownEnvironment = view.shownEnvironment;
        second.skyTarget = view.skyTarget;
        second.skyViews = view.skyViews;
    }

    if (progress != gpu::Device::PipelineState::Ready) {
        return false;
    }

    skyShaders.draw(options.shader, options.values, getSkyMoment(view), shown, *view.skyTarget);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
    return true;
}

// The sun and the moon stay where the lights of the world come from while the background alone turns.
SkyShader3D::Moment SkyDrawer3D::getSkyMoment(const ViewState3D& view) {
    const math::Quat turn = ViewState3D::getEnvironment(view)->getOptions().background.rotation.getNormalized();
    SkyBodies3D bodies = view.sight.bodies;
    bodies.turn(turn.getInverse());
    return {.time = view.skyTime, .lights = view.feedsWorld, .bodies = bodies, .rotation = (view.environmentRotation * turn).getNormalized()};
}

// The disk of a body gives a surface that faces it the light of the body, so it holds that light over the angle that it covers. A view that the world reads shows no body, since the surfaces take that light from the lights already. The air dims the disk as it stands at its middle, its bottom and its top, since a low one reddens toward the horizon. A blurred background spreads the disks as the roughness of its level spreads a reflection, and shows them through the mean of its clouds.
SkyDrawer3D::SkyBodiesBlock SkyDrawer3D::makeBodiesBlock(const ViewState3D& view, const SkyEnvironmentBlock& environment) const {
    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const AirOptics3D optics(options.atmosphere);
    const double height = view.sight.height;
    const double horizon = holdsAir ? optics.getHorizon(height) : 0.0;
    SkyBodiesBlock block{.environment = environment, .sky = {view.sky ? 1.0F : 0.0F, static_cast<float>(horizon), static_cast<float>(AirTables3D::kSkyRows), holdsAir ? 0.0F : 1.0F}};
    if (view.feedsWorld) {
        return block;
    }

    const float light = options.intensity * options.background.intensity * view.exposure;
    const float blur = options.background.blur;
    const float shown = blur > 0.0F ? light * CloudLayers3D::getMeanLight(options) : light;
    std::size_t place = 0;
    for (const SkyBodies3D::Body& body : {view.sight.bodies.sun, view.sight.bodies.moon}) {
        const float covered = body.edge > 0.0F ? math::Math::kPi * body.edge * body.edge : 1.0F;
        math::Vec3 through{1.0F, 1.0F, 1.0F};
        if (holdsAir) {
            // clang-format off
            const auto fade = [&](float up) {
                const math::Vec3 share = optics.getThrough(height, static_cast<double>(body.toward.y) + static_cast<double>(up * body.edge));
                return math::Vec3{std::log(std::max(share.x, kDarkestShare)), std::log(std::max(share.y, kDarkestShare)), std::log(std::max(share.z, kDarkestShare))};
            };
            // clang-format on
            const math::Vec3 middle = fade(0.0F);
            const math::Vec3 top = fade(1.0F);
            const math::Vec3 bottom = fade(-1.0F);
            const math::Vec3 slope = (top - bottom) * 0.5F;
            const math::Vec3 bend = (top + bottom) * 0.5F - middle;
            block.slope[place] = {slope.x, slope.y, slope.z, 0.0F};
            block.bend[place] = {bend.x, bend.y, bend.z, 0.0F};
            through = {std::exp(middle.x), std::exp(middle.y), std::exp(middle.z)};
        }

        const math::Vec3 disk = (blur > 0.0F ? body.getShine() : body.light) * through * (shown / covered);
        block.toward[place] = {body.toward.x, body.toward.y, body.toward.z, body.edge};
        block.disk[place] = {disk.x, disk.y, disk.z, blur * blur * kBlurredDisk};
        ++place;
    }

    // A sharp moon in its phase shades its disk by the direction of the sun, and stars show in a sharp sky alone.
    const SkyBodies3D::Body& sun = view.sight.bodies.sun;
    const bool phased = holdsAir && options.atmosphere.moonPhases && sun.shines() && blur == 0.0F;
    block.sunward = {sun.toward.x, sun.toward.y, sun.toward.z, phased ? 1.0F : 0.0F};
    if (!holdsAir || blur > 0.0F) {
        return block;
    }

    const math::Vec3 overhead = optics.getThrough(height, 1.0);
    block.starTurn = ViewState3D::getSkyTurn(ViewState3D::getStarRotation(view));
    block.starAir = {-std::log(std::max(overhead.x, kDarkestShare)), -std::log(std::max(overhead.y, kDarkestShare)), -std::log(std::max(overhead.z, kDarkestShare)), options.starIntensity * light * optics.getDarkness(view.sight)};
    return block;
}

// The light of a body turns into a color with its largest channel at 1 and the intensity that goes with it, and a body whose light does not arrive neither lights nor casts shadows.
bool SkyDrawer3D::dimBodies(const SkySight3D& sight, const std::array<math::Vec3, 2>& arriving, std::span<lighting3d::Light3D> lights) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&sight.bodies.sun, &sight.bodies.moon};
    bool dims = false;
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const SkyBodies3D::Body& body = *bodies[index];
        if (!body.shines()) {
            continue;
        }

        const math::Vec3 light = body.getShine() * arriving[index];
        const float strongest = std::max({light.x, light.y, light.z});
        lighting3d::Light3D& dimmed = lights[body.place];
        dimmed.visible = strongest > 0.0F;
        dimmed.intensity = strongest;
        dimmed.temperature = lighting3d::Light3D::kWhiteTemperature;
        if (dimmed.visible) {
            const math::Vec3 color = light / strongest;
            dimmed.color = math::Color::fromLinear({color.x, color.y, color.z, 1.0F});
        }

        dims = true;
    }

    return dims;
}

// The clear values of the G-buffer already say that a sky without motion stayed, so a view whose camera and sky hold still draws nothing here.
void SkyDrawer3D::drawSkyMotion(ViewState3D& view) {
    if (!ViewState3D::getSkyRotation(view)) {
        return;
    }

    const bool stereo = view.eyeLayer == 0;
    const SkyMotion first = findSkyMotion(view);
    const SkyMotion second = stereo ? findSkyMotion(shared.views[*view.partner]) : first;
    const bool shaded = ViewState3D::showsSkyShader(view) && SkyShader3D::declaresMotion(ViewState3D::getEnvironment(view)->getOptions().shader, ViewState3D::getViews(view));
    const bool flowed = shaded && view.continues && view.previousSkyTime != view.skyTime;
    if (!first.moved && !second.moved && !flowed) {
        return;
    }

    if (shaded && drawSkyShaderMotion(view, first, second)) {
        ++shared.stats.drawCalls;
        ++shared.stats.pipelineChanges;
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const lighting3d::Environment3D::Ground* ground = ViewState3D::findSkyGround(view);
    const bool cloudy = ViewState3D::showsClouds(view);
    const gpu::Device::Pipeline pipeline = getSkyMotionPipeline(view, cloudy ? SkyMotionProgram::Clouds : ground != nullptr ? SkyMotionProgram::Ground : SkyMotionProgram::Far);
    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    const std::array<float, 4> pixels{static_cast<float>(view.width), static_cast<float>(view.height), shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F};
    if (ground != nullptr) {
        applyGroundMotion(view, pixels, *ground, first, second);
    } else if (cloudy) {
        applyCloudsMotion(view, pixels, first, second);
    } else if (stereo) {
        const SkyMotionStereoBlock block{.pixels = pixels, .toPrevious = {(first.toPrevious * shared.getSkyToWorld(view)).values, (second.toPrevious * shared.getSkyToWorld(shared.views[*view.partner])).values}};
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
    } else {
        const SkyMotionBlock block{.pixels = pixels, .toPrevious = (first.toPrevious * shared.getSkyToWorld(view)).values};
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
    }

    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

bool SkyDrawer3D::drawSkyShaderMotion(const ViewState3D& view, const SkyMotion& first, const SkyMotion& second) {
    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    const auto count = static_cast<std::size_t>(ViewState3D::getViews(view));
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toWorld{shared.getSkyToWorld(view), count > 1 ? shared.getSkyToWorld(shared.views[*view.partner]) : math::Mat4::identity()};
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toPrevious{first.toPrevious, second.toPrevious};
    const SkyShader3D::Motion motion{
        .toWorld = std::span(toWorld).first(count),
        .toPrevious = std::span(toPrevious).first(count),
        .place = ViewState3D::getSkyPlace(view),
        .pixels = {static_cast<float>(view.width), static_cast<float>(view.height)},
        .timeBefore = view.continues ? view.previousSkyTime : view.skyTime,
    };
    return skyShaders.drawMotion(options.shader, options.values, getSkyMoment(view), motion, view.depthFormat, shared.depth.reversedDepth);
}

void SkyDrawer3D::applyCloudsMotion(const ViewState3D& view, const std::array<float, 4>& pixels, const SkyMotion& first, const SkyMotion& second) {
    gpu::Device& gpu = shared.device.getGpu();
    const math::Mat4 toWorld = shared.getSkyToWorld(view);
    if (view.eyeLayer != 0) {
        const SkyCloudsMotionBlock block{.pixels = pixels, .toPrevious = (first.toPrevious * toWorld).values, .cloudsToPrevious = (first.cloudsToPrevious * toWorld).values, .cloudsSide = getCloudsSide(toWorld, first.side)};
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const math::Mat4 otherToWorld = shared.getSkyToWorld(shared.views[*view.partner]);
    const SkyCloudsMotionStereoBlock block{
        .pixels = pixels,
        .toPrevious = {(first.toPrevious * toWorld).values, (second.toPrevious * otherToWorld).values},
        .cloudsToPrevious = {(first.cloudsToPrevious * toWorld).values, (second.cloudsToPrevious * otherToWorld).values},
        .cloudsSide = {getCloudsSide(toWorld, first.side), getCloudsSide(otherToWorld, second.side)},
    };
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
}

// The row of the matrix that gives the height of a direction of the world, which grows toward the side of the clouds.
std::array<float, 4> SkyDrawer3D::getCloudsSide(const math::Mat4& toWorld, float side) noexcept {
    return {toWorld.values[1] * side, toWorld.values[5] * side, toWorld.values[9] * side, toWorld.values[13] * side};
}

void SkyDrawer3D::applyGroundMotion(const ViewState3D& view, const std::array<float, 4>& pixels, const lighting3d::Environment3D::Ground& ground, const SkyMotion& first, const SkyMotion& second) {
    gpu::Device& gpu = shared.device.getGpu();
    const std::array<float, 4> dome{ground.radius, ground.height, 0.0F, 0.0F};
    const std::array<float, 4> eye{view.groundEye.x, view.groundEye.y, view.groundEye.z, 0.0F};
    if (view.eyeLayer != 0) {
        const SkyGroundMotionBlock block{.pixels = pixels, .ground = dome, .toWorld = shared.getSkyToWorld(view).values, .toPrevious = first.toPrevious.values, .eye = eye};
        gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const ViewState3D& other = shared.views[*view.partner];
    const SkyGroundMotionStereoBlock block{
        .pixels = pixels,
        .ground = dome,
        .toWorld = {shared.getSkyToWorld(view).values, shared.getSkyToWorld(other).values},
        .toPrevious = {first.toPrevious.values, second.toPrevious.values},
        .eye = {{eye, {other.groundEye.x, other.groundEye.y, other.groundEye.z, 0.0F}}},
    };
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&block, 1)));
}

// The way back turns a direction of the world to where the sky stood in the frame before and looks at it through the camera of that frame, with the jitter of this one, as the surfaces do. A sky on a ground hands over the point of its picture that the ray meets, which the eye of the frame before saw from its own place. A view that measured no motion in the frame before knows no place where the sky stood then, so its sky stays.
SkyDrawer3D::SkyMotion SkyDrawer3D::findSkyMotion(ViewState3D& view) const {
    const math::Quat rotation = ViewState3D::getSkyRotation(view).value_or(math::Quat::identity());
    const lighting3d::Environment3D::Ground* ground = ViewState3D::findSkyGround(view);
    const math::Vec3 eye = ground != nullptr ? ViewState3D::getGroundEye(view, *ground) : math::Vec3{};
    const math::Quat rotationBefore = std::exchange(view.skyRotation, rotation);
    const math::Vec3 eyeBefore = std::exchange(view.groundEye, eye);
    const bool follows = std::exchange(view.skyMotionFrame, shared.frame) + 1 == shared.frame && view.continues;
    const bool turned = follows && rotationBefore != rotation;
    const bool walked = follows && eyeBefore != eye;
    const bool looked = view.steadyProjection != view.previousSteadyProjection || ViewState3D::getTurn(view.viewMatrix) != ViewState3D::getTurn(view.previousViewMatrix);

    const math::Quat back = turned ? (rotationBefore * rotation.getInverse()).getNormalized() : math::Quat::identity();
    const math::Vec3 seenFrom = ground != nullptr ? math::Vec3{0.0F, ground->height, 0.0F} - (walked ? eyeBefore : eye) : math::Vec3{};
    const math::Mat4 before = ViewState3D::applyJitter(view.previousSteadyProjection, view.jitter, view.width, view.height) * ViewState3D::getTurn(view.previousViewMatrix);
    const math::Mat4 toPrevious = before * math::Mat4::compose(seenFrom, back, {1.0F, 1.0F, 1.0F});
    if (!ViewState3D::showsClouds(view)) {
        view.skyClouds.reset();
        return {.toPrevious = toPrevious, .cloudsToPrevious = toPrevious, .moved = turned || walked || looked};
    }

    const CloudLayers3D::Places cloudsBefore = follows ? view.skyClouds.value_or(view.sight.clouds) : view.sight.clouds;
    view.skyClouds = view.sight.clouds;
    const CloudLayers3D::WayBack clouds = CloudLayers3D::getWayBack(ViewState3D::getEnvironment(view)->getOptions(), view.sight.clouds, cloudsBefore);
    const bool drifted = clouds.turn != math::Mat4::identity();
    return {.toPrevious = toPrevious, .cloudsToPrevious = before * clouds.turn, .side = clouds.side, .moved = turned || looked || drifted};
}

gpu::Device::Pipeline SkyDrawer3D::getSkyMotionPipeline(const ViewState3D& view, SkyMotionProgram program) {
    const graphics::Shader& shader = shared.shaders.get("skymotion3d");
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.depthFormat) | (stereo ? std::uint64_t{1} << 8U : 0U) | (static_cast<std::uint64_t>(program) << 9U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::array<gpu::Device::ColorTarget, 2> colors{{{.format = ViewEffect3D::kNormalsFormat}, {.format = ViewEffect3D::kMotionFormat}}};
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const std::string_view name = kSkyMotionPrograms[static_cast<std::size_t>(program) * 2 + (stereo ? 1 : 0)];
    const graphics::Shader::Program& made = shader.getProgram(shared.device, name, stereo ? gpu::Device::kMultiviewViews : 1);
    return shader.keepPipeline(key, shared.device.makePipeline({.program = made.program.get(), .colors = std::span(colors), .depthStencil = depthStencil, .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-skymotion3d"}));
}

// The sky of a pass of two views takes the matrix of each eye in its vertex stage, the first eye from its view and the second from the view of the other eye.
SkyDrawer3D::SkyStereoDepthBlock SkyDrawer3D::makeSkyStereoBlock(const ViewState3D& view) const {
    SkyStereoDepthBlock block{.farDepth = {shared.depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
    block.eyeToWorld[0] = shared.getSkyToWorld(view).values;
    block.eyeToWorld[1] = shared.getSkyToWorld(shared.views[*view.partner]).values;
    return block;
}

// The pipelines of the background image, of the panorama of the background and of the background of the environment live with the sky program, one for each program, count of samples, format, whether the view holds a stencil and count of views, and pass only at the farthest depth, which they do not write.
gpu::Device::Pipeline SkyDrawer3D::getSkyPipeline(const ViewState3D& view, SkyProgram program) {
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.samples) | (static_cast<std::uint64_t>(view.format) << 8U) | (view.stencilDepth ? std::uint64_t{1} << 16U : 0U) | (stereo ? std::uint64_t{1} << 17U : 0U) | (static_cast<std::uint64_t>(program) << 20U);
    if (const gpu::Device::Pipeline found = skyShader->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = view.format};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const std::string_view name = kSkyPrograms[static_cast<std::size_t>(program) * 2 + (stereo ? 1 : 0)];
    const graphics::Shader::Program& skyProgram = skyShader->getProgram(shared.device, name, stereo ? gpu::Device::kMultiviewViews : 1);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = shared.device.makePipeline({.program = skyProgram.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = view.samples, .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-sky3d"});
    return skyShader->keepPipeline(key, std::move(pipeline));
}

// The pipelines of the depth of the background write the depths that stand nearer than the depth of the view, every one after a clear, and the color of the background image only where the view clears to it, one for each count of samples, format, whether the view holds a stencil, whether it shows the image and count of views. A device that loses the depth of a draw without color writes keeps the color of the view through a blend that takes none of the draw.
gpu::Device::Pipeline SkyDrawer3D::getBackgroundDepthPipeline(const ViewState3D& view, bool showsImage) {
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.samples) | (static_cast<std::uint64_t>(view.format) << 8U) | (view.stencilDepth ? std::uint64_t{1} << 16U : 0U) | (std::uint64_t{1} << 19U) | (showsImage ? std::uint64_t{1} << 18U : 0U) | (stereo ? std::uint64_t{1} << 17U : 0U);
    if (const gpu::Device::Pipeline found = skyShader->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = view.format};
    if (showsImage) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    } else if (shared.device.getGpu().getCapabilities().colorlessFragmentDepth) {
        color.writeMask = gpu::Device::ColorMask::None;
    } else {
        color.blend = {.enabled = true, .sourceColor = Factor::Zero, .destinationColor = Factor::One, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    }

    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = true};
    const graphics::Shader::Program& program = skyShader->getProgram(shared.device, stereo ? "sky3d_depth_stereo" : "sky3d_depth", stereo ? gpu::Device::kMultiviewViews : 1);
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = view.samples, .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-sky3d-depth"});
    return skyShader->keepPipeline(key, std::move(made));
}

} // namespace haylen::graphics3d
