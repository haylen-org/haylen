#include "3d/graphics/SplatLayer3D.hpp"

#include <array>
#include <span>

#include "3d/graphics/SplatKeys3D.hpp"
#include "3d/graphics/SplatOrders3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Each view orders the splats of its clouds for its own eye once every view culled, without the jitter of its antialiasing, so the order of a still view stays, and the views of a group camera draw the clouds in the order of the view leading them.
void SplatLayer3D::orderSplats() {
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        ViewState3D& view = shared.views[index];
        if (view.leader != index || view.splatDraws == 0 || view.picks) {
            continue;
        }

        if (!splatDrawer) {
            splatDrawer.emplace(shared.device, shared.shaders, shared.depth.reversedDepth);
        }

        const SplatOrders3D::Sorts sorts = splatDrawer->getSorts(shared.composer, shared.jobs);
        const Camera3D& camera = ViewState3D::getSightCamera(view);
        SplatKeys3D::Sight sight{.viewProjection = view.grouped ? view.planningViewProjection : view.steadyProjection * view.viewMatrix, .depthRange = shared.depth.depthRange, .eye = camera.position};
        if (camera.projection == Camera3D::Projection::Orthographic) {
            sight.along = camera.getForward();
        }

        const RenderWorld3D::Instances instances = view.world->getInstances();
        for (const DrawItem3D& draw : view.draws) {
            if (DrawItem3D::isCloud(instances, draw)) {
                sight.model = instances.transforms[draw.place];
                view.splatOrders.order(sorts, getInstanceKey(instances, draw.place), *instances.splats[draw.place], sight);
            }
        }
    }

    // The orders of the clouds that no view of the frame draws leave with their handles of the clouds, those of the slots that no view takes included.
    for (ViewState3D& view : shared.views) {
        view.splatOrders.endFrame();
    }
}

// A slot that an instance left names another instance with its next generation.
std::uint64_t SplatLayer3D::getInstanceKey(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return (static_cast<std::uint64_t>(instances.generations[slot]) << 32U) | slot;
}

// The end of the run of clouds of one color space that the draw at the place starts, whose splats blend in one layer, since no other surface draws between them.
std::size_t SplatLayer3D::findCloudsEnd(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::size_t first) {
    const SplatData3D::ColorSpace colorSpace = instances.splats[view.draws[first].place]->getColorSpace();
    const std::uint64_t side = view.draws[first].key & SurfaceBits3D::kBeforeClouds;
    std::size_t end = first + 1;
    while (end < view.draws.size() && DrawItem3D::isCloud(instances, view.draws[end]) && (view.draws[end].key & SurfaceBits3D::kBeforeClouds) == side && instances.splats[view.draws[end].place]->getColorSpace() == colorSpace) {
        ++end;
    }

    return end;
}

// A view without clouds and the second eye of a pair that draws in one pass of two views keep no layer.
void SplatLayer3D::prepareSplats(ViewState3D& view) {
    if (view.splatDraws == 0 || view.eyeLayer == 1) {
        view.splatLayer = {};
        view.splatSamples = {};
        return;
    }

    const int layers = ViewState3D::getViews(view);
    const gpu::Device::PixelFormat format = shared.deviceSupport.getSplatFormat(view.samples);
    shared.degradations.add(Degradation3D::Kind::Splats, format == gpu::Device::PixelFormat::Rgba8 ? view.splatDraws : 0, shared.deviceSupport.getReason(Degradation3D::Kind::Splats), core::Log::Level::Info);
    const bool kept = view.splatLayer.isValid() && view.splatWidth == view.width && view.splatHeight == view.height && view.splatSampleCount == view.samples && view.splatLayers == layers;
    if (kept) {
        return;
    }

    view.splatWidth = view.width;
    view.splatHeight = view.height;
    view.splatSampleCount = view.samples;
    view.splatLayers = layers;
    view.splatLayer = shared.makeStepImage(view, view.width, view.height, format, "haylen-splats3d");
    view.splatSamples = {};
    if (view.samples > 1) {
        view.splatSamples = shared.device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-splats3d-samples"});
    }
}

SplatDrawer3D::Look SplatLayer3D::getSplatLook(const ViewState3D& view) const {
    SplatDrawer3D::Look look{.views = ViewState3D::getViews(view), .width = view.width, .height = view.height, .depthNumbers = view.depthNumbers, .logDepth = view.logarithmicDepth ? view.logDepth : std::array<float, 4>{}, .lights = view.lightsBuffer.getGpuBuffer(), .fogCells = binder.getFogCells(view)};
    if (view.camera.projection == Camera3D::Projection::Orthographic) {
        look.rays = math::Vec3{view.block.depthRow[0], view.block.depthRow[1], view.block.depthRow[2]};
    }

    look.eyes[0] = {.viewProjection = view.viewProjection, .position = view.camera.position};
    if (view.eyeLayer == 0) {
        const ViewState3D& second = shared.views[*view.partner];
        look.eyes[1] = {.viewProjection = second.viewProjection, .position = second.camera.position};
    }

    return look;
}

// The clouds of a run draw from the farthest to the nearest into the layer of the view, against the depth of the surfaces that the view drew before them, and blend there in their own color space.
void SplatLayer3D::drawSplats(const ViewState3D& view, std::size_t first, std::size_t end) {
    const bool resolves = view.samples > 1;
    const gpu::Device::ColorAttachment layer{.image = resolves ? view.splatSamples.get() : view.splatLayer.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::transparent(), .resolve = resolves ? view.splatLayer.get() : gpu::Device::Image{}};
    const gpu::Device::DepthStencilAttachment depthAttachment = shared.getViewDepth(view, false, false);
    shared.composer.beginPass({.colors = std::span(&layer, 1), .depthStencil = depthAttachment, .label = "haylen-splats3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    shared.device.getGpu().applyViewport(pixels);
    shared.device.getGpu().applyScissor(pixels);
    const SplatDrawer3D::Look look = getSplatLook(view);
    const SplatDrawer3D::Target target{.format = shared.deviceSupport.getSplatFormat(view.samples), .depthFormat = view.depthFormat, .samples = view.samples};
    for (std::size_t index = first; index < end; ++index) {
        drawCloud(view, view.draws[index], look, SplatDrawer3D::Part::Color, target);
    }

    shared.composer.endPass();
}

// A cloud whose pipeline still compiles counts as a draw that waits, as a surface does.
void SplatLayer3D::drawCloud(const ViewState3D& view, const DrawItem3D& draw, const SplatDrawer3D::Look& look, SplatDrawer3D::Part part, const SplatDrawer3D::Target& target) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const SplatOrders3D::Entry& order = shared.views[view.leader].splatOrders.get(getInstanceKey(instances, draw.place));
    if (splatDrawer->draw(order, instances.transforms[draw.place], instances.tints[draw.place], look, part, target)) {
        ++shared.stats.drawCalls;
        ++shared.stats.pipelineChanges;
        return;
    }

    shared.pipelineWaits.add();
}

// The layer covers the light of the view, or of both eyes at once, in the pass of its blended surfaces that runs.
void SplatLayer3D::laySplats(const ViewState3D& view, SplatData3D::ColorSpace colorSpace, bool adds) {
    splatDrawer->lay(shared.pipelineWaits, {.image = view.splatLayer.get(), .colorSpace = colorSpace, .compresses = view.compresses, .adds = adds, .format = view.format, .depthFormat = view.depthFormat, .samples = view.samples, .views = ViewState3D::getViews(view)});
    ++shared.stats.drawCalls;
    ++shared.stats.pipelineChanges;
}

} // namespace haylen::graphics3d
