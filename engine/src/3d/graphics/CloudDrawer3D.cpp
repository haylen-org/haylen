#include "3d/graphics/CloudDrawer3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"

namespace haylen::graphics3d {

// What a mirror or water shows takes half of the steps, since its waves and its size hide the difference, and a capture keeps the whole quality.
CloudVolumes3D::Detail CloudDrawer3D::getCloudDetail(const ViewState3D& view) const noexcept {
    const float share = (view.feedsWorld ? 0.5F : 1.0F) * (view.capture != 0 ? 1.0F : shared.adaptation.cloudStepScale);
    // clang-format off
    const auto take = [share](int count) {
        return std::max(static_cast<int>(std::lround(static_cast<float>(count) * share)), 1);
    };
    // clang-format on
    return {.pixels = static_cast<int>(1.0F / shared.quality.clouds.resolution), .steps = take(shared.quality.clouds.steps), .lightSteps = take(shared.quality.clouds.lightSteps)};
}

void CloudDrawer3D::marchClouds(ViewState3D& view) {
    if (!view.marchesClouds) {
        view.cloudImages = {};
        return;
    }

    shared.composer.pushDebugGroup("haylen-cloudvolumes3d");
    std::array<CloudVolumes3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    const CloudVolumes3D::Result result = cloudVolumes.march(view.cloudImages, makeCloudFrame(view, eyes));
    view.settling = result.settling || view.settling;
    shared.stats.passes += result.passes;
    shared.stats.drawCalls += result.passes;
    shared.composer.popDebugGroup();
}

// The clouds take the light that the sky draws with.
void CloudDrawer3D::layClouds(const ViewState3D& view, bool adds) {
    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    std::array<CloudVolumes3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    const CloudVolumes3D::Target target{
        .format = view.format,
        .depthFormat = view.depthFormat,
        .samples = view.samples,
        .light = options.background.intensity * options.intensity * view.exposure * view.sky->scale,
        .compresses = view.compresses,
        .unsignedLight = view.unsignedLight,
        .adds = adds,
        .fog = ViewState3D::fogsBackground(view) ? std::optional(CloudVolumes3D::Fog{.lights = view.lightsBuffer.getGpuBuffer(), .cells = binder.getFogCells(view)}) : std::nullopt,
    };
    cloudVolumes.lay(view.cloudImages, makeCloudFrame(view, eyes), target);
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

CloudVolumes3D::Frame CloudDrawer3D::makeCloudFrame(const ViewState3D& view, std::array<CloudVolumes3D::Eye, gpu::Device::kMultiviewViews>& eyes) const {
    const auto count = static_cast<std::size_t>(ViewState3D::getViews(view));
    const std::array<float, 4> place = ViewState3D::getSkyPlace(view);
    for (std::size_t index = 0; index < count; ++index) {
        const ViewState3D& eye = index == 0 ? view : shared.views[*view.partner];
        const std::array<float, 16>& rows = eye.viewMatrix.values;
        const std::array<float, 16> clip = (eye.projection * ViewState3D::getTurn(eye.viewMatrix)).values;
        eyes[index] = {
            .position = eye.camera.position,
            .toWorld = shared.getSkyToWorld(eye.steadyProjection, eye.viewMatrix),
            .toPrevious = eye.previousSteadyProjection * ViewState3D::getTurn(eye.previousViewMatrix),
            .forward = {-rows[2], -rows[6], -rows[10]},
            .pixel = std::abs(place[1] / eye.steadyProjection.values[5]),
            .slope = {clip[2], clip[6], clip[10], clip[14]},
            .reconstruction = shared.makeReconstruction(eye),
        };
    }

    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    return {
        .eyes = std::span<const CloudVolumes3D::Eye>(eyes.data(), count),
        .width = view.width,
        .height = view.height,
        .corner = {view.tile.x, view.tile.y},
        .place = place,
        .depth = view.surfaceDepths[view.depthIndex].get(),
        .farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F,
        .motion = view.motion.get(),
        .continues = view.history,
        .still = view.stillFrames > 0,
        .drifts = CloudLayers3D::isMoving(options) && view.world->getTimeScale() > 0.0F && !skyLights.drawsCapture(view),
        .detail = getCloudDetail(view),
        .options = options,
        .sight = view.sight,
        .layers = environments.getClouds(),
        .sky = *view.sky,
        .horizon = static_cast<float>(AirOptics3D(options.atmosphere).getHorizon(view.sight.height)),
    };
}

bool CloudDrawer3D::blends(const ViewState3D& view, const std::vector<Material3D>& materials) noexcept {
    return !view.passes.empty() || std::ranges::any_of(materials, [](const Material3D& material) { return DrawItem3D::getDrawQueue(material) == DrawItem3D::Queue::Blend || material.hasWireframe(); });
}

// An instance draws whole, behind the clouds once enough of them lie between the eye and the point it sorts by to hide most of it, and before them again only once they became half as many, so one at their edge never flickers.
bool CloudDrawer3D::isBehindClouds(ViewState3D& view, math::Vec3 point, std::uint64_t arrival) {
    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    const std::size_t body = CloudVolumes3D::findVolume(options);
    const lighting3d::Environment3D::CloudLayer& layer = *options.clouds[body];
    const math::Vec3 away = point - ViewState3D::getSightCamera(view).position;
    const auto base = static_cast<float>(view.sight.clouds[body].y);
    const float lowest = std::max(std::min(away.y, 0.0F), base);
    const float highest = std::min(std::max(away.y, 0.0F), base + layer.thickness);
    if (highest < lowest) {
        return false;
    }

    const float rise = std::abs(away.y);
    const float share = rise > 0.0F ? (highest - lowest) / rise : 1.0F;
    const float hidden = share * away.getLength() * layer.coverage * layer.density / layer.thickness;
    const bool wasBehind = std::ranges::binary_search(view.previousClouded, arrival);
    if (hidden < (wasBehind ? kLeavesClouds : kEntersClouds)) {
        return false;
    }

    view.cloudedInstances.push_back(arrival);
    return true;
}

std::size_t CloudDrawer3D::findCloudsCopied(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::size_t end) {
    if (!view.marchesClouds || !view.transmits) {
        return ViewState3D::kNoDraw;
    }

    const auto first = std::ranges::find_if(view.draws, [](const DrawItem3D& draw) { return DrawItem3D::getDrawQueue(draw) >= DrawItem3D::Queue::Blend && (draw.key & SurfaceBits3D::kBeforeClouds) != 0; });
    const auto index = static_cast<std::size_t>(first - view.draws.begin());
    if (index == 0 || index >= end || DrawItem3D::getDrawQueue(view.draws[index - 1]) != DrawItem3D::Queue::Blend) {
        return ViewState3D::kNoDraw;
    }
    return Material3D::isTransmissive(DrawItem3D::getDrawMaterial(view, instances, *first).getOptions()) ? index : ViewState3D::kNoDraw;
}

} // namespace haylen::graphics3d
