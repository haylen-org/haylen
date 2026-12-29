#include "3d/graphics/ColorPass3D.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Draws the sorted draws of a view into its image, applying a pipeline, the bindings and the material block only when they change. The depth prepass draws the depth of the opaque surfaces first, and the sky queue draws between the masked surfaces and the blended ones.
void ColorPass3D::drawView(ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const bool weighing = view.weightedDraws > 0;
    gpu::Device::ColorAttachment color = shared.getViewColor(view, true, !view.split, view.transmits);
    const gpu::Device::DepthStencilAttachment depthAttachment = shared.getViewDepth(view, true, !view.split);
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-view3d-pass", .views = ViewState3D::getViews(view), .shadingRates = view.measuredRates ? view.shadingRates.getImage() : gpu::Device::Image{}});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool backgroundDepth = view.camera.background.depth.isValid();
    if (backgroundDepth) {
        skyDrawer.drawBackgroundDepth(view);
    }

    const bool prepassed = view.prepassed;
    if (prepassed) {
        surfaceDrawer.drawDepthSurfaces(view, DrawItem3D::Queue::Opaque, ViewState3D::getViewBits(view), true);
    }

    // The weighted surfaces draw in passes of their own after the pass of the view, and the overlays after them in the pass that lays them over the view.
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const std::size_t overlays = weighing ? findOverlays(view) : view.draws.size();
    view.cloudsCopied = CloudDrawer3D::findCloudsCopied(view, instances, overlays);
    const std::size_t lastPass = weighing ? view.draws.size() : findLastPass(view, 0, overlays, DrawPass::View);
    AppliedState3D applied;
    bool skyDrawn = !ViewState3D::showsBackground(view) && !ViewState3D::fogsBackground(view);
    if (view.traced != nullptr) {
        if (!skyDrawn) {
            skyDrawer.drawSky(view);
            skyDrawn = true;
        }

        viewPaths.drawPaths(view, applied);
    }

    surfaceDrawer.drawCaps(view, applied);
    DrawPass current = DrawPass::View;
    bool addedCleared = false;
    bool cloudsLaid = !view.marchesClouds;
    for (std::size_t index = 0; index < overlays; ++index) {
        const DrawItem3D& draw = view.draws[index];
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        const DrawItem3D::Queue queue = DrawItem3D::getQueue(material);
        const DrawItem3D::Queue drawQueue = DrawItem3D::getDrawQueue(draw);
        if (ViewState3D::isUntoned(material) || ViewState3D::showsPaths(view, draw, material)) {
            continue;
        }

        if (!skyDrawn && drawQueue >= DrawItem3D::Queue::Blend) {
            skyDrawer.drawSky(view);
            skyDrawn = true;
            applied = {};
        }

        if (weighing && DrawItem3D::isWeighted(view, instances, draw, material)) {
            continue;
        }

        // The clouds with a body lie over the sky and the blended surfaces behind them. A transmissive surface before them reads the light with the clouds, which the pass of the view ended without, so the view copies its light again.
        bool reopens = false;
        if (!cloudsLaid && drawQueue >= DrawItem3D::Queue::Blend && (draw.key & SurfaceBits3D::kBeforeClouds) != 0) {
            reopens = index == view.cloudsCopied && current != DrawPass::View;
            if (reopens) {
                shared.composer.endPass();
                beginBlendedPass(view, current, false, false, "haylen-cloudvolumes3d-lay-pass", true);
            }

            cloudDrawer.layClouds(view, current == DrawPass::Added);
            cloudsLaid = true;
            applied = {};
            if (reopens) {
                shared.composer.endPass();
                transparencyDrawer.copyLight(view);
            }
        }

        // The blended surfaces draw in a pass of their own where the transmissive ones read the light behind them, which the pass of the view ends to copy, where the view keeps the light that they add in the second color of its image, and where a cloud of splats draws, whose layer covers the view in a pass that starts there.
        const DrawPass pass = getDrawPass(view, material, drawQueue);
        const bool cloud = DrawItem3D::isCloud(instances, draw);
        const std::size_t cloudsEnd = cloud ? SplatLayer3D::findCloudsEnd(view, instances, index) : index;
        if (pass != current || cloud || reopens) {
            if (!reopens) {
                shared.composer.endPass();
            }

            if (view.transmits && current == DrawPass::View) {
                transparencyDrawer.copyLight(view);
            }

            if (cloud) {
                splatLayer.drawSplats(view, index, cloudsEnd);
            }

            beginBlendedPass(view, pass, !addedCleared, index == lastPass, view.transmits && current == DrawPass::View ? "haylen-transmission3d-pass" : "haylen-blended3d-pass");
            addedCleared = addedCleared || pass == DrawPass::Added;
            current = pass;
            applied = {};
        }

        // The splats of a run of clouds blended in the layer of the view, which covers the light behind them as one surface.
        if (cloud) {
            splatLayer.laySplats(view, instances.splats[draw.place]->getColorSpace(), pass == DrawPass::Added);
            index = cloudsEnd - 1;
            continue;
        }

        MeshState3D meshState = DrawItem3D::getMeshState(view, draw, material, pass == DrawPass::Added);

        // A blended surface that draws its depth first draws its color only where that depth is its own, on its nearest layer, and a double-sided blended surface draws its back faces before its front faces unless it takes a single pass.
        if (queue == DrawItem3D::Queue::Blend && options.depthWrite == Material3D::DepthWrite::Prepass && drawQueue != DrawItem3D::Queue::Overlay) {
            surfaceDrawer.drawDepthSurface(view, draw, ViewState3D::getViewBits(view), true, meshState.adds, applied);
            meshState.depthTest = MeshState3D::DepthTest::Equal;
            meshState.writesDepth = false;
        } else if (queue == DrawItem3D::Queue::Blend && options.doubleSided && !options.singlePass) {
            meshState.faces = MeshState3D::Faces::Back;
            surfaceDrawer.drawSurface(view, draw, meshState, applied);
            meshState.faces = MeshState3D::Faces::Front;
        }

        surfaceDrawer.drawSurface(view, draw, meshState, applied);
    }

    if (!skyDrawn) {
        skyDrawer.drawSky(view);
    }

    if (!cloudsLaid) {
        cloudDrawer.layClouds(view, current == DrawPass::Added);
    }

    shared.composer.endPass();
    if (weighing) {
        layOverlays(view, overlays, !addedCleared);
    } else {
        // The paths may show every surface that would draw in the passes after the one of the view, the last of which ends its image.
        if (view.traced != nullptr && view.split && current == DrawPass::View) {
            current = view.blendsAdded ? DrawPass::Added : DrawPass::Light;
            beginBlendedPass(view, current, !addedCleared, true, "haylen-blended3d-pass");
            shared.composer.endPass();
        }

        resolveAdded(view, current);
    }

    if (view.weighted) {
        viewImages.resolveView(view, view.target, 0);
        if (view.blendsAdded) {
            viewImages.resolveView(view, view.target, 1);
        }
    }
}

// The weighted surfaces of a view draw into their sums and their revealage, which a pass lays over the light of the view, and the overlays draw over them in that pass, or in passes of the light alone from an overlay cut by a mask on, in a view that keeps the light that its blended surfaces add.
void ColorPass3D::layOverlays(const ViewState3D& view, std::size_t overlays, bool clearsAdded) {
    transparencyDrawer.drawWeighted(view);
    const DrawPass laid = view.blendsAdded ? DrawPass::Added : DrawPass::Light;
    const std::size_t lastPass = view.blendsAdded ? findLastPass(view, overlays, view.draws.size(), laid) : overlays;
    beginBlendedPass(view, laid, clearsAdded, lastPass == overlays, "haylen-weighted3d-pass");
    transparencyDrawer.layWeighted(view);

    const RenderWorld3D::Instances instances = view.world->getInstances();
    DrawPass current = laid;
    AppliedState3D overlaid;
    for (std::size_t index = overlays; index < view.draws.size(); ++index) {
        const DrawItem3D& draw = view.draws[index];
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        if (ViewState3D::isUntoned(material) || ViewState3D::showsPaths(view, draw, material)) {
            continue;
        }

        const DrawPass pass = view.blendsAdded ? getDrawPass(view, material, DrawItem3D::getDrawQueue(draw)) : DrawPass::Light;
        if (pass != current) {
            shared.composer.endPass();
            beginBlendedPass(view, pass, false, index == lastPass, "haylen-blended3d-pass");
            current = pass;
            overlaid = {};
        }

        const MeshState3D meshState{.faces = options.doubleSided ? MeshState3D::Faces::Both : MeshState3D::Faces::Front, .writesDepth = false, .depthTest = MeshState3D::DepthTest::Always, .alpha = DrawItem3D::getAlphaDraw(options, view.samples, draw.clips != 0 && pass != DrawPass::Added), .adds = pass == DrawPass::Added, .render = RenderState3D::of(options)};
        surfaceDrawer.drawSurface(view, draw, meshState, overlaid);
    }

    shared.composer.endPass();
    resolveAdded(view, current);
}

// The place of the first overlay of a view that weighs, whose overlays draw after its weighted surfaces, past every draw of the other queues, which the order of the draws keeps before them.
std::size_t ColorPass3D::findOverlays(const ViewState3D& view) {
    const auto found = std::ranges::find_if(view.draws, [](const DrawItem3D& draw) { return DrawItem3D::getDrawQueue(draw) == DrawItem3D::Queue::Overlay; });
    return static_cast<std::size_t>(found - view.draws.begin());
}

// A draw of the blended queues draws in a pass of the blended surfaces in a view whose transmissive surfaces read the light behind them or that keeps the light that its blended surfaces add, into that light too unless an alpha mask cuts it, which only the programs of the surfaces that transmit in the view do there.
ColorPass3D::DrawPass ColorPass3D::getDrawPass(const ViewState3D& view, const Material3D& material, DrawItem3D::Queue queue) noexcept {
    if (!(view.transmits || view.blendsAdded || view.splatDraws > 0) || queue < DrawItem3D::Queue::Blend) {
        return DrawPass::View;
    }

    const Material3D::Options& options = material.getOptions();
    const bool cut = DrawItem3D::isMasked(options) && !(view.transmits && Material3D::isTransmissive(options));
    return view.blendsAdded && !cut ? DrawPass::Added : DrawPass::Light;
}

// The place of the draw from which the draws of a range draw in their last pass, past the weighted surfaces that a view draws apart, or the end of the range when they never leave the pass they start in, so that pass resolves the samples of the view as it ends.
std::size_t ColorPass3D::findLastPass(const ViewState3D& view, std::size_t first, std::size_t end, DrawPass pass) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    std::size_t last = first;
    for (std::size_t index = first; index < end; ++index) {
        const DrawItem3D& draw = view.draws[index];
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (ViewState3D::isUntoned(material) || ViewState3D::showsPaths(view, draw, material) || (view.weightedDraws > 0 && DrawItem3D::isWeighted(view, instances, draw, material))) {
            continue;
        }

        // Each run of clouds of splats starts a pass, which lays its layer over the view.
        const DrawPass drawn = getDrawPass(view, material, DrawItem3D::getDrawQueue(draw));
        const bool cloud = DrawItem3D::isCloud(instances, draw);
        if (drawn != pass || cloud || index == view.cloudsCopied) {
            last = index;
            pass = drawn;
        }

        if (cloud) {
            index = SplatLayer3D::findCloudsEnd(view, instances, index) - 1;
        }
    }

    return last;
}

// The samples of the added light of a view resolve as its last pass ends, and in a pass of their own after a last pass that drew the light alone.
void ColorPass3D::resolveAdded(const ViewState3D& view, DrawPass lastPass) {
    if (!view.blendsAdded || view.samples == 1 || view.weighted || lastPass == DrawPass::Added) {
        return;
    }

    const gpu::Device::ColorAttachment added{.image = view.target.getColorAttachment(1), .load = gpu::Device::Load::Keep, .resolve = view.target.getTexture(1).getResource()->getImage()};
    shared.composer.beginPass({.colors = std::span(&added, 1), .label = "haylen-added3d-resolve-pass"});
    ++shared.stats.passes;
    shared.composer.endPass();
}

// A pass of the blended surfaces keeps the light and the depth of the view, and takes the light that they add as its second color where they draw it, cleared in the first such pass, for both eyes at once in a pass of two views. Its last pass resolves the samples of both.
void ColorPass3D::beginBlendedPass(const ViewState3D& view, DrawPass pass, bool clearsAdded, bool last, std::string_view label, bool resolves) {
    std::array<gpu::Device::ColorAttachment, 2> colors{};
    colors[0] = shared.getViewColor(view, false, last, resolves);
    std::size_t count = 1;
    if (pass == DrawPass::Added) {
        const gpu::Device::Image added = view.eyeLayer == 0 ? view.stereoAdded.get() : view.target.getColorAttachment(1);
        colors[1] = {.image = added, .load = clearsAdded ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::transparent()};
        if (view.samples > 1 && !view.weighted && last) {
            colors[1].resolve = view.target.getTexture(1).getResource()->getImage();
        }

        count = 2;
    }

    const gpu::Device::DepthStencilAttachment depthAttachment = shared.getViewDepth(view, false, last);
    shared.composer.beginPass({.colors = std::span(colors.data(), count), .depthStencil = depthAttachment, .label = label, .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    shared.device.getGpu().applyViewport(pixels);
    shared.device.getGpu().applyScissor(pixels);
}

} // namespace haylen::graphics3d
