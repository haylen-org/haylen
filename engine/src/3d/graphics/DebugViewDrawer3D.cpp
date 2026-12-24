#include "3d/graphics/DebugViewDrawer3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MaskInk3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/Substitutes3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// The debug view that a view shows: the one of its camera, or else the one of every camera, in the views that people see, never in captures, picks and what the world reads.
DebugView3D DebugViewDrawer3D::findDebugView(const ViewSight3D& sight) const noexcept {
    // A view of an impostor draws the values of its surfaces as the debug views do, the base color first.
    if (sight.impostor) {
        return DebugView3D::BaseColor;
    }

    if (sight.capture != 0 || sight.prepares || sight.picks || sight.feedsWorld) {
        return DebugView3D::None;
    }

    return sight.camera->debugView != DebugView3D::None ? sight.camera->debugView : shared.debugView;
}

// Every debug view reads the depth and the normals of the G-buffer, the motion of its surfaces for the velocity, and the mask of the surfaces for the views that draw their layers.
void DebugViewDrawer3D::checkDebugView(DebugView3D value) const {
    if (value == DebugView3D::None) {
        return;
    }

    const bool masked = value == DebugView3D::Wireframe || value == DebugView3D::Overdraw || value == DebugView3D::Lods;
    const std::array<std::string_view, 2> needed{"gbuffer", masked ? "outline" : value == DebugView3D::Velocity ? "motion" : "gbuffer"};
    if (const std::optional<std::string_view> missing = shared.shaders.getFeatures().findMissing(needed)) {
        throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(*missing));
    }

    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    if (!shared.deviceSupport.samplesDepth()) {
        throw std::invalid_argument("This device samples no depth image of the format of 3D views, which the debug views of 3D read.");
    }

    if (value == DebugView3D::Velocity && !capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        throw std::invalid_argument("This device draws into no images of half floats, which the debug view \"velocity\" keeps the motion of the surfaces in.");
    }
}

// The camera of a debug view keeps what places the view and drops what changes the light of its surfaces after they drew, so a value reaches the screen as it is.
void DebugViewDrawer3D::takeDebugCamera(Camera3D& target, const Camera3D& given) {
    target = given;
    target.effects.clear();
    target.post = {};
    target.post.toneMapping = "none";
    target.autoExposure.reset();
    target.antialiasing.clear();
    target.samples = 1;
    target.transparency = Camera3D::Transparency::Sorted;
    target.depthPrepass = false;
    const bool clearsColor = given.clear != Camera3D::Clear::None && given.clear != Camera3D::Clear::Depth;
    target.clear = clearsColor ? Camera3D::Clear::Color : given.clear;
    target.background = {};
}

void DebugViewDrawer3D::prepareDebugView(ViewState3D& view) {
    if (view.debugView != DebugView3D::None && !debugViewShader) {
        debugViewShader = shared.shaders.get("inspect3d");
    }

    const bool masked = view.debugView == DebugView3D::Wireframe || view.debugView == DebugView3D::Overdraw || view.debugView == DebugView3D::Lods;
    if (masked) {
        view.debugMask.prepare(shared.device, view.width, view.height, 1, 1, shared.deviceSupport.getDepthFormat());
    } else {
        view.debugMask.release();
    }

    if (!Substitutes3D::draws(view.debugView) || view.impostor) {
        view.debugValues = {};
        return;
    }

    if (view.debugValues.isValid() && view.debugWidth == view.width && view.debugHeight == view.height && view.debugFormat == view.format) {
        return;
    }

    view.debugValues = shared.device.makeImage({.width = view.width, .height = view.height, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-debug3d-values"});
    view.debugWidth = view.width;
    view.debugHeight = view.height;
    view.debugFormat = view.format;
}

// A debug view covers the image of the view with one triangle that reads the G-buffer, the lists of the lights, and the values or the mask that the surfaces drew.
void DebugViewDrawer3D::drawDebugView(ViewState3D& view) {
    if (view.debugMask.getImage().isValid()) {
        drawDebugMask(view);
    } else if (view.debugValues.isValid()) {
        drawDebugValues(view, view.debugValues.get());
    }

    const Camera3D& camera = view.camera;
    const float farthest = std::isfinite(camera.farPlane) ? camera.farPlane : std::max(kDebugFarthest, camera.nearPlane * 2.0F);
    const bool orthographic = camera.projection == Camera3D::Projection::Orthographic;
    const bool clearsColor = camera.clear == Camera3D::Clear::Color;
    const float top = view.debugView == DebugView3D::Overdraw ? kDebugLayers : view.debugView == DebugView3D::Velocity ? kDebugMotion : kDebugLights;
    const ShadowPlanner3D::Plan& plan = shared.views[view.leader].shadows;
    const ViewEffect3D::Reconstruction reconstruction = shared.makeReconstruction(view);
    const DebugViewBlock block{
        .settings = {static_cast<float>(view.debugView), shared.depth.reversedDepth ? 0.0F : 1.0F, clearsColor ? 1.0F : 0.0F, top},
        .range = {camera.nearPlane, farthest, orthographic ? 1.0F : 0.0F, static_cast<float>(plan.cascadeCount)},
        .splits = plan.block.splits,
        .size = reconstruction.size,
        .offsets = reconstruction.offsets,
        .depth = reconstruction.depth,
    };

    gpu::Device::Bindings bindings;
    const gpu::Device::Sampler nearest = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[0] = view.surfaceDepths[view.depthIndex].get();
    bindings.textures[1] = view.surfaceNormals.get();
    if (view.debugMask.getImage().isValid()) {
        bindings.textures[2] = view.debugMask.getImage();
    } else if (view.debugValues.isValid()) {
        bindings.textures[2] = view.debugValues.get();
    } else {
        bindings.textures[2] = view.motion.isValid() ? view.motion.get() : shared.device.getWhiteTexture().getResource()->getImage();
    }

    bindings.samplers[0] = nearest;
    binder.bindLights(bindings, view, view.lightsBuffer);
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[SurfaceSlots3D::kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
    } else {
        bindings.textures[SurfaceSlots3D::kLightDataSlot] = view.lightImage.get();
        bindings.samplers[SurfaceSlots3D::kLightSamplerSlot] = nearest;
    }

    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *debugViewShader, "inspect3d", view.format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = view.target.getColorAttachment(0), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-debug3d-pass");
    ++shared.stats.passes;
    ++shared.stats.drawCalls;
}

// The surfaces of the G-buffer draw their values only where the depth that they wrote is the one that stayed, so what their alpha cuts away and what other surfaces hide keeps the value of the surface in sight. The base color shows the blended surfaces and the overlays over them too, as the view does.
void DebugViewDrawer3D::drawDebugValues(const ViewState3D& view, gpu::Device::Image values) {
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color{.image = values, .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-debug3d-values-pass"});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool colors = view.debugView == DebugView3D::BaseColor;
    const RenderWorld3D::Instances instances = view.world->getInstances();
    AppliedState3D applied;
    for (const DrawItem3D& draw : view.capDraws) {
        const Material3D* const substitute = draw.part == DrawItem3D::Part::CapFace ? variants.findSubstitute(view, draw, shared.getDrawMesh(instances, draw), DrawItem3D::getDrawMaterial(view, instances, draw)) : nullptr;
        if (substitute != nullptr) {
            surfaceDrawer.drawSurface(view, draw, *substitute, {.writesDepth = false, .depthTest = MeshState3D::DepthTest::Exact}, applied);
        }
    }

    for (const DrawItem3D& draw : view.draws) {
        const bool covers = DrawItem3D::getDrawQueue(draw) <= DrawItem3D::Queue::Mask;
        if (!covers && (!colors || view.impostor)) {
            break;
        }

        if (draw.part != DrawItem3D::Part::Surface || DrawItem3D::isCloud(instances, draw)) {
            continue;
        }

        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        const Material3D* const substitute = variants.findSubstitute(view, draw, instances.meshes[draw.place], material);
        if (substitute == nullptr) {
            continue;
        }

        // The depth of a surface that fades between two levels of detail or that clip planes cross already leaves its points out, which only the base color reads the mask of.
        DrawItem3D shown = draw;
        shown.fade = colors ? draw.fade : std::int8_t{0};
        shown.clips = colors ? draw.clips : 0U;
        MeshState3D meshState = DrawItem3D::getMeshState(view, shown, *substitute, false);
        meshState.writesDepth = false;
        if (covers) {
            meshState.depthTest = MeshState3D::DepthTest::Exact;
        }

        surfaceDrawer.drawSurface(view, shown, *substitute, meshState, applied);
    }

    shared.composer.endPass();
}

// The layers of the surfaces draw through the projection of the G-buffer, whose depth tells the edges in sight from the hidden ones, and every pass of a material counts as a layer of its own.
void DebugViewDrawer3D::drawDebugMask(ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color = view.debugMask.getColorAttachment();
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = view.debugMask.getDepthAttachment(shared.depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-debug3d-mask"});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool sums = view.debugView == DebugView3D::Overdraw;
    const bool levels = view.debugView == DebugView3D::Lods;
    const MaskInk3D::Layers layers = sums ? MaskInk3D::Layers::Sum : levels ? MaskInk3D::Layers::Nearest : MaskInk3D::Layers::Edges;
    const MaskDrawer3D::MaskView mask = maskDrawer.makeMaskView(view, true);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    AppliedState3D applied;
    for (const DrawItem3D& draw : view.draws) {
        const bool counted = DrawItem3D::coversMask(view, instances, draw) || (sums && draw.pass != 0 && draw.part == DrawItem3D::Part::Surface);
        if (!counted || DrawItem3D::isCloud(instances, draw)) {
            continue;
        }

        // The style of the mask holds bytes, one step for each layer and for each level past the first.
        const float value = (levels ? static_cast<float>(draw.level) + 1.0F : 1.0F) / 255.0F;
        maskDrawer.drawMaskSurface(view, mask, draw, {.value = value, .layers = layers}, 1, applied);
    }

    shared.composer.endPass();
}

} // namespace haylen::graphics3d
