#include "3d/graphics/TargetDepth3D.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

#include "3d/graphics/DrawItem3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void TargetDepth3D::beginDepths() {
    depthTargets.clear();
}

// A view whose destination is a render target with a depth attachment that outlives its passes writes the depth of its opaque and masked surfaces there, in its area and its scissor, through the caster variants of their surface shaders with the projection of its camera without the jitter of its antialiasing, so later passes and draws read the depth of what the target shows. The first view of the frame that writes into the target clears its depth, the nearest surface of the views that cover a pixel keeps its depth there, and a target with several samples resolves its depth into its depth texture after each view. A surface whose shader draws no depth alone, such as a sky, leaves none there.
void TargetDepth3D::drawTargetDepth(const ViewState3D& view) {
    if (!view.depthTarget.isValid()) {
        return;
    }

    const graphics::RenderTarget& target = view.depthTarget;
    const graphics::RenderTarget::Options& options = target.getOptions();
    const bool first = std::ranges::find(depthTargets, target) == depthTargets.end();
    if (first) {
        depthTargets.push_back(target);
    }

    gpu::Device::DepthStencilAttachment attachment{.image = target.getDepthAttachment(), .depthLoad = first ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    if (options.sampleCount > 1 && options.depthTexture) {
        attachment.resolve = target.getDepthTexture().getResource()->getImage();
        attachment.resolveMode = options.depthResolve;
    }

    shared.composer.beginPass({.depthStencil = attachment, .label = "haylen-depth3d-pass"});
    ++shared.stats.passes;
    const math::Rect2D clip = view.scissor.intersection({0.0F, 0.0F, target.getSize().x, target.getSize().y});
    if (clip.isEmpty()) {
        shared.composer.endPass();
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(view.area);
    gpu.applyScissor(clip);
    CasterDrawer3D::CasterPass pass{.format = *options.depthFormat, .samples = options.sampleCount, .label = "haylen-depth3d", .view = &view, .stream = &shared.getStream(view), .viewBlock = view.block, .instances = view.world->getInstances()};
    pass.viewBlock.viewProjection = (view.steadyProjection * view.viewMatrix).values;
    const math::Vec4 along = view.viewMatrix.getRow(2);
    float nearest = std::numeric_limits<float>::max();
    float farthest = 0.0F;
    for (const DrawItem3D& draw : view.draws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, pass.instances, draw);
        if (DrawItem3D::getDrawQueue(draw) > DrawItem3D::Queue::Mask) {
            break;
        }

        if (!DrawItem3D::writesDepth(material.getOptions()) || !material.hasCaster()) {
            continue;
        }

        casterDrawer.drawCaster(pass, draw);
        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? pass.stream->runPlaces[draw.first + member] : draw.place;
            const math::Sphere3D& bounds = pass.instances.bounds[place];
            const float distance = -(along.x * bounds.center.x + along.y * bounds.center.y + along.z * bounds.center.z + along.w);
            nearest = std::min(nearest, std::max(distance - bounds.radius, 0.0F));
            farthest = std::max(farthest, distance + bounds.radius);
        }
    }

    shared.composer.endPass();
    recordTargetDepth(view, target, first, nearest, farthest);
}

// The first view of a frame into a target replaces what the frame before recorded, and the later ones widen the distances that the record spans. The records of targets that no longer exist leave.
void TargetDepth3D::recordTargetDepth(const ViewState3D& view, const graphics::RenderTarget& target, bool first, float nearest, float farthest) {
    std::erase_if(targetDepthRecords, [](const TargetDepth& record) { return record.target.expired(); });
    auto found = std::ranges::find_if(targetDepthRecords, [&](const TargetDepth& record) { return record.target.lock() == target.getResource(); });
    if (found == targetDepthRecords.end()) {
        targetDepthRecords.push_back({.target = target.getResource()});
        found = std::prev(targetDepthRecords.end());
    }

    TargetDepth& record = *found;
    record.reconstruction = shared.makeReconstruction(view);
    if (first) {
        record.nearest = nearest;
        record.farthest = farthest;
        return;
    }

    record.nearest = std::min(record.nearest, nearest);
    record.farthest = std::max(record.farthest, farthest);
}

// A target keeps its depth from one pass to the next where it has a depth attachment and is not memoryless.
bool TargetDepth3D::keepsDepth(const graphics::RenderTarget& target) noexcept {
    return target.getOptions().depthFormat.has_value() && !target.getOptions().memoryless;
}

// The rows of an image of a transition: the numbers of the depth of its record, its nearest and farthest distances, the depth that a pixel without a surface holds, and whether a view filled its depth. A record without a surface spans a meter, which no pixel reads.
TargetDepth3D::TransitionImageRows TargetDepth3D::getTransitionRows(const graphics::RenderTarget& image) {
    const float cleared = shared.depth.reversedDepth ? 0.0F : 1.0F;
    const auto found = std::ranges::find_if(targetDepthRecords, [&](const TargetDepth& record) { return record.target.lock() == image.getResource(); });
    if (found == targetDepthRecords.end()) {
        return {.range = {0.0F, 1.0F, cleared, 0.0F}};
    }

    const bool drew = found->farthest > found->nearest;
    return {
        .size = found->reconstruction.size,
        .offsets = found->reconstruction.offsets,
        .depth = found->reconstruction.depth,
        .range = {drew ? found->nearest : 0.0F, drew ? found->farthest : 1.0F, cleared, 1.0F},
    };
}

} // namespace haylen::graphics3d
