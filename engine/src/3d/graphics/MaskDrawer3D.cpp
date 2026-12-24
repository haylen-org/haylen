#include "3d/graphics/MaskDrawer3D.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "3d/graphics/Outline3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/SplatDrawer3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/SurfaceMask3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

void MaskDrawer3D::forgetEdges() {
    meshEdges.clear();
}

void MaskDrawer3D::collectEdges() {
    meshEdges.collect(shared.frame);
}

// The outlined instances of a view draw their mask one instance at a time, each with the style of its outline, after the view culled and sorted its draws, and the view keeps the part of its image that they reach, so the search and the edge stay inside it. The mask compares its surfaces with the depth of the G-buffer, so a device that samples no depth image draws no outline.
void MaskDrawer3D::collectOutlines(ViewState3D& view) {
    view.outlineDraws.clear();
    view.outlineStyles.clear();
    view.outline.begin();

    // An outline marks an instance for the person and gives no light, so the captures of the probes and of a sky leave it out.
    const bool capturesLight = view.probeFace || view.skyFace;
    if (view.world->getOutlinedCount() == 0 || view.debugView != DebugView3D::None || view.cells || capturesLight) {
        return;
    }

    if (!shared.deviceSupport.samplesDepth()) {
        shared.degradations.add(Degradation3D::Kind::Outlines, view.world->getOutlinedCount(), shared.deviceSupport.getReason(Degradation3D::Kind::Outlines));
        return;
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    const RecordStream3D& stream = shared.getStream(view);
    const math::Mat4 steady = view.steadyProjection * view.viewMatrix;
    for (const DrawItem3D& draw : view.capDraws) {
        if (const std::optional<RenderWorld3D::Outline>& outline = instances.outlines[draw.place]) {
            view.outlineDraws.push_back(draw);
            view.outlineStyles.push_back(view.outline.addStyle(*outline));
        }
    }

    for (const DrawItem3D& draw : view.draws) {
        if (!DrawItem3D::coversMask(view, instances, draw)) {
            continue;
        }

        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? stream.runPlaces[draw.first + member] : draw.place;
            const std::optional<RenderWorld3D::Outline>& outline = instances.outlines[place];
            if (!outline) {
                continue;
            }

            view.outlineDraws.push_back(DrawItem3D::takeCopy(draw, instances, member, place));
            view.outlineStyles.push_back(view.outline.addStyle(*outline));
            const math::Rect2D reach = ViewState3D::getPixelBounds(steady, instances.bounds[place], view.width, view.height);
            if (!reach.isEmpty()) {
                view.outline.addBounds(reach);
            }
        }
    }
}

// A view without outlines keeps none of their images, nor does the second eye of a pair whose first eye draws the outlines of both. The mask takes the samples of the view where the device draws them in its format, so the outline meets the smoothed edge of the instance.
void MaskDrawer3D::prepareOutlines(ViewState3D& view) {
    if (view.outlineDraws.empty() || view.eyeLayer == 1) {
        view.outline.release();
        return;
    }

    if (!outlineShader) {
        outlineShader = shared.shaders.get("outline3d");
    }

    const int samples = shared.deviceSupport.drawsSamples(view.samples, SurfaceMask3D::kFormat) ? view.samples : 1;
    view.outline.prepare(shared.device, view.width, view.height, samples, ViewState3D::getViews(view), getMaskDepthFormat(view));
}

// The mask draws through the projection of the view without the jitter of its antialiasing, so the outline holds still while the antialiasing gathers frames, and its own depth keeps the nearest outlined surface of each sample. The first eye of a pair that draws in one pass of two views draws the mask of both eyes at once.
void MaskDrawer3D::drawOutlines(ViewState3D& view) {
    if (view.outlineDraws.empty()) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color = view.outline.getMask().getColorAttachment();
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = view.outline.getMask().getDepthAttachment(shared.depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-outline3d-mask", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const MaskView mask = makeMaskView(view, false);
    AppliedState3D applied;
    for (std::size_t index = 0; index < view.outlineDraws.size(); ++index) {
        drawMaskSurface(view, mask, view.outlineDraws[index], {.value = view.outlineStyles[index]}, view.outline.getMask().getSamples(), applied);
    }

    shared.composer.endPass();
    view.outline.search(shared.device, shared.composer, *outlineShader, shared.getViewPixelsPerPoint(view));
    ++shared.stats.passes;
    ++shared.stats.drawCalls;
}

// The masks draw through the projections of the frame with the jitter of the antialiasing of the view or without it, for both eyes of a pair that draws in one pass of two views.
MaskDrawer3D::MaskView MaskDrawer3D::makeMaskView(const ViewState3D& view, bool jittered) const {
    MaskView mask{.block = view.block, .eyes = {}, .stereo = false, .depth = view.surfaceDepths[view.depthIndex].get()};
    const math::Mat4& projection = jittered ? view.projection : view.steadyProjection;
    mask.block.viewProjection = (projection * view.viewMatrix).values;
    if (view.eyeLayer != 0) {
        return mask;
    }

    const ViewState3D& second = shared.views[*view.partner];
    const math::Mat4& secondProjection = jittered ? second.projection : second.steadyProjection;
    mask.eyes = view.stereoBlock;
    mask.eyes.viewProjection[0] = mask.block.viewProjection;
    mask.eyes.viewProjection[1] = (secondProjection * second.viewMatrix).values;
    mask.stereo = true;
    return mask;
}

gpu::Device::Pipeline MaskDrawer3D::getMaskPipeline(const ViewState3D& view, const DrawItem3D& draw, const MaskInk3D& ink, int samples) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = shared.getDrawMesh(instances, draw);
    const Material3D& material = DrawItem3D::getPartedMaterial(view, instances, draw);
    return getOutlinePipeline(variants.getSurfaceShader(material), SurfaceVariants3D::getMaskBits(view, draw, mesh, material, ink), mesh, samples, ink.layers, getMaskState(view, draw));
}

// The masks of a view hold a stencil beside their depth for its caps, and the image of the picks holds one on every device that has the format. The surfaces of a mask test the nearest depth, whatever their materials test.
bool MaskDrawer3D::masksStencil(const ViewState3D& view) const noexcept {
    return view.picks ? shared.deviceSupport.getStencilDepthFormat().has_value() : !view.capDraws.empty() && view.debugView == DebugView3D::None;
}

gpu::Device::PixelFormat MaskDrawer3D::getMaskDepthFormat(const ViewState3D& view) const noexcept {
    return masksStencil(view) ? *shared.deviceSupport.getStencilDepthFormat() : shared.deviceSupport.getDepthFormat();
}

RenderState3D MaskDrawer3D::getMaskState(const ViewState3D& view, const DrawItem3D& draw) const noexcept {
    RenderState3D render = DrawItem3D::isCap(draw) ? DrawItem3D::getCapState(draw) : RenderState3D{};
    render.stencilDepth = masksStencil(view);
    return render;
}

// A surface of the overlay queue draws over everything in its view, so it stays in sight in a mask wherever it lies.
void MaskDrawer3D::drawMaskSurface(const ViewState3D& view, const MaskView& mask, const DrawItem3D& draw, const MaskInk3D& ink, int samples, AppliedState3D& applied) {
    gpu::Device& gpu = shared.device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = shared.getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = DrawItem3D::getPartedMaterial(view, instances, draw);
    std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const std::uint64_t bits = SurfaceVariants3D::getMaskBits(view, draw, mesh, material, ink);
    if (view.debugView != DebugView3D::None && !variants.hasVariant(variants.getSurfaceShader(material), bits & ~SurfaceBits3D::kLayoutBits, SurfaceVariants3D::Pass::Outline)) {
        variants.noteDebugShader(view, variants.getSurfaceShader(material), "outline");
        return;
    }

    // The edges of the triangles take two indices each, six for a triangle, and a frame whose edges are still read back shows nothing.
    const bool lines = ink.layers == MaskInk3D::Layers::Edges;
    const MeshEdges3D::Edges edges = lines ? meshEdges.find(mesh, shared.frame) : MeshEdges3D::Edges{};
    if (lines && edges.indices == nullptr) {
        if (edges.waits) {
            shared.pipelineWaits.add();
        }

        return;
    }

    if (lines) {
        range = DrawItem3D::IndexRange{.first = (range->first - mesh.getFirstIndex()) * 2, .count = range->count * 2};
    }

    const gpu::Device::Pipeline pipeline = getOutlinePipeline(variants.getSurfaceShader(material), bits, mesh, samples, ink.layers, getMaskState(view, draw));
    if (pipeline != applied.pipeline) {
        if (shared.waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        gpu.applyUniforms(SurfaceSlots3D::kViewBlock, mask.getBytes());
        applied = {.pipeline = pipeline};
        ++shared.stats.pipelineChanges;
    }

    if (DrawItem3D::isCap(draw)) {
        shared.applyStencilReference(0, applied);
    }

    gpu::Device::Bindings bindings;
    const int copies = binder.bindMesh(bindings, mesh, material, shared.buffers[view.buffer], shared.getStream(view), draw, instances);
    if (lines) {
        bindings.indexBuffer = edges.indices->getGpuBuffer();
    }

    binder.bindLights(bindings, view, view.lightsBuffer);
    bindings.textures[SurfaceSlots3D::kViewDepthSlot] = mask.depth;
    bindings.samplers[SurfaceSlots3D::kViewDepthSamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (material.hasShader()) {
        binder.bindMaterialTextures(bindings, material);
    } else if (SurfaceVariants3D::readsBaseColor(bits)) {
        binder.bindTexture(bindings, 0, material.getOptions().baseColorTexture);
    }

    if ((bits & SurfaceBits3D::kExtensionsBit) != 0) {
        binder.bindMaps(bindings, material);
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    if (applied.material != &material || applied.version != material.getVersion() || applied.ink != ink || applied.clips != draw.clips) {
        const Material3D::Options& options = material.getOptions();
        const bool numbered = ink.texel != MaskInk3D::Texel::None;
        const float tolerance = options.overlay ? 1.0F : Outline3D::kDepthTolerance;
        const float cut = options.alphaMode == Material3D::AlphaMode::Blend ? ink.minAlpha : 0.0F;
        binder.applyMaterial(pipeline, material, DrawItem3D::getAlphaDraw(options, 1), view.alphaNoise, view, mask.block.viewProjection, DrawItem3D::getDrawClip(view, instances, draw, material), {ink.value, numbered ? cut : tolerance, static_cast<float>(ink.texel), 0.0F});
        applied.material = &material;
        applied.version = material.getVersion();
        applied.ink = ink;
        applied.clips = draw.clips;
    }

    binder.drawIndices(*range, copies, ViewState3D::getViews(view) == 1);
    binder.countDraw(static_cast<std::size_t>(copies) * (range->count / (lines ? 6 : 3)));
}

// The pipelines of the masks live with the surface shader, one for each set of surface bits, count of samples and use of the layers, and write the share that the surface covers, the share in sight and its style. The nearest surface wins by the depth of the mask, while a sum and the edges take every surface, the edges with the highest of what the lines over a pixel write, so a line in sight covers a hidden one.
gpu::Device::Pipeline MaskDrawer3D::getOutlinePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, int samples, MaskInk3D::Layers layers, const RenderState3D& render) {
    const std::uint64_t key = pipelines.getStateKey(kOutlineKey | bits | (static_cast<std::uint64_t>(samples) << 23U) | (static_cast<std::uint64_t>(layers) << kMaskLayersShift), render);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::string name = variants.getVariant(shader, bits & ~SurfaceBits3D::kLayoutBits, SurfaceVariants3D::Pass::Outline);
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name, (bits & SurfaceBits3D::kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const SurfacePipelines3D::VertexInputs inputs = pipelines.getVertexInputs(shader, name, mesh);
    gpu::Device::ColorTarget color{.format = SurfaceMask3D::kFormat};
    color.writeMask = render.marks ? gpu::Device::ColorMask::None : gpu::Device::ColorMask::All;
    gpu::Device::DepthStencil depthStencil = pipelines.getDepthState(render);
    depthStencil.depthWrite = !render.marks;
    const bool lines = layers == MaskInk3D::Layers::Edges;
    if (layers != MaskInk3D::Layers::Nearest) {
        using Factor = gpu::Device::BlendFactor;
        const gpu::Device::BlendOperation operation = lines ? gpu::Device::BlendOperation::Maximum : gpu::Device::BlendOperation::Add;
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = operation, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One, .alphaOperation = operation};
        depthStencil.depthCompare = gpu::Device::CompareFunction::Always;
        depthStencil.depthWrite = false;
    }

    const bool doubleSided = lines || render.marks || ((bits >> 8U) & 1U) != 0;
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .primitive = lines ? gpu::Device::Primitive::Lines : gpu::Device::Primitive::Triangles,
        .indexType = mesh.getIndexType(),
        .colors = std::span(&color, 1),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = DrawItem3D::getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = shared.pipelineWaits.getQueue(),
        .label = "haylen-outline3d-mask",
    });
    return binder.keepPipeline(shader, key, program, std::move(made));
}

// Effects that name the same layers and stencil share one mask, apart from the effects of the scene, whose mask follows the jitter of the frame, as their light does. A frame that draws the masks of the frame before allocates nothing.
void MaskDrawer3D::collectPostMasks(ViewState3D& view) {
    view.postMaskCount = 0;
    view.postMaskOfEffect.assign(view.postEntries.size(), kNoMask);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const RecordStream3D& stream = shared.getStream(view);
    for (std::size_t index = 0; index < view.postEntries.size(); ++index) {
        const std::optional<Camera3D::PostMask>& mask = view.postEntries[index]->mask;
        if (!mask) {
            continue;
        }

        const bool jittered = view.postEffects[index]->getStage() == PostEffect3D::Stage::Scene;
        const auto kept = std::span(view.postMasks.data(), view.postMaskCount);
        const auto same = std::ranges::find_if(kept, [&](const ViewState3D::PostMaskPass& pass) { return pass.layers == mask->layers && pass.stencil == mask->stencil && pass.jittered == jittered; });
        if (same != kept.end()) {
            view.postMaskOfEffect[index] = static_cast<std::size_t>(same - kept.begin());
            continue;
        }

        if (view.postMaskCount == view.postMasks.size()) {
            view.postMasks.emplace_back();
        }

        ViewState3D::PostMaskPass& pass = view.postMasks[view.postMaskCount];
        pass.layers = mask->layers;
        pass.stencil = mask->stencil;
        pass.jittered = jittered;
        pass.draws.clear();
        // clang-format off
        const auto matches = [&instances, &pass](std::uint32_t place) {
            return (instances.layers[place] & pass.layers) != 0 && (!pass.stencil || instances.stencils[place] == *pass.stencil);
        };
        // clang-format on
        for (const DrawItem3D& draw : view.capDraws) {
            if (matches(draw.place)) {
                pass.draws.push_back(draw);
            }
        }

        for (const DrawItem3D& draw : view.draws) {
            if (!DrawItem3D::coversMask(view, instances, draw)) {
                continue;
            }

            for (std::uint32_t member = 0; member < draw.copies; ++member) {
                const std::uint32_t place = draw.copies > 1 ? stream.runPlaces[draw.first + member] : draw.place;
                if (matches(place)) {
                    pass.draws.push_back(DrawItem3D::takeCopy(draw, instances, member, place));
                }
            }
        }

        view.postMaskOfEffect[index] = view.postMaskCount;
        ++view.postMaskCount;
    }
}

// Each mask takes the samples of the view where the device draws them in the format of masks, so its edges keep the antialiasing of the view, and a layer for each eye of a pair that draws in one pass of two views. The masks that the frame does not use let go of their images, as do those of the second eye of such a pair, whose first eye draws the masks of both.
void MaskDrawer3D::preparePostMasks(ViewState3D& view) {
    const int samples = shared.deviceSupport.drawsSamples(view.samples, SurfaceMask3D::kFormat) ? view.samples : 1;
    for (std::size_t index = 0; index < view.postMasks.size(); ++index) {
        if (index < view.postMaskCount && view.eyeLayer != 1) {
            view.postMasks[index].mask.prepare(shared.device, view.width, view.height, samples, ViewState3D::getViews(view), getMaskDepthFormat(view));
        } else {
            view.postMasks[index].mask.release();
        }
    }
}

// The masks draw after the G-buffer, whose depth tells the surfaces of a mask in sight from those that other surfaces hide.
void MaskDrawer3D::drawPostMasks(ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    for (std::size_t index = 0; index < view.postMaskCount; ++index) {
        const ViewState3D::PostMaskPass& pass = view.postMasks[index];
        const gpu::Device::ColorAttachment color = pass.mask.getColorAttachment();
        shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = pass.mask.getDepthAttachment(shared.depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-post3d-mask", .views = ViewState3D::getViews(view)});
        ++shared.stats.passes;
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);

        const MaskView mask = makeMaskView(view, pass.jittered);
        const RenderWorld3D::Instances instances = view.world->getInstances();
        AppliedState3D applied;
        for (const DrawItem3D& draw : pass.draws) {
            if (!DrawItem3D::isCloud(instances, draw)) {
                drawMaskSurface(view, mask, draw, {}, pass.mask.getSamples(), applied);
            }
        }

        drawMaskClouds(view, pass);
        shared.composer.endPass();
    }
}

// The clouds of a mask cover it by their alpha over its surfaces, seen where no surface of the G-buffer hides their splats, through the projection of the mask.
void MaskDrawer3D::drawMaskClouds(const ViewState3D& view, const ViewState3D::PostMaskPass& pass) {
    if (view.splatDraws == 0) {
        return;
    }

    SplatDrawer3D::Look look = splatLayer.getSplatLook(view);
    if (!pass.jittered) {
        look.eyes[0].viewProjection = view.steadyProjection * view.viewMatrix;
        if (view.eyeLayer == 0) {
            const ViewState3D& second = shared.views[*view.partner];
            look.eyes[1].viewProjection = second.steadyProjection * second.viewMatrix;
        }
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    const SplatDrawer3D::Target target{.format = SurfaceMask3D::kFormat, .depthFormat = getMaskDepthFormat(view), .samples = pass.mask.getSamples(), .sceneDepth = view.surfaceDepths[view.depthIndex].get(), .tolerance = Outline3D::kDepthTolerance};
    for (const DrawItem3D& draw : pass.draws) {
        if (DrawItem3D::isCloud(instances, draw)) {
            splatLayer.drawCloud(view, draw, look, SplatDrawer3D::Part::Seen, target);
        }
    }
}

// The mix writes into the image of the stage, of the light or of the added light, that neither the light before the effect nor its result holds, for both eyes at once in a pass of two views.
gpu::Device::Image MaskDrawer3D::mixPostMask(const ViewState3D& view, std::size_t index, const std::array<graphics::GpuObject<gpu::Device::Image>, 3>& images, gpu::Device::Image before, gpu::Device::Image after) {
    if (!maskShader) {
        maskShader = shared.shaders.get("mask3d");
        maskShader->prepare(shared.device);
    }

    const ViewState3D::StepImages::Shape& shape = ViewState3D::getStageImages(view, view.postEffects[index]->getStage()).shape;
    const auto spare = std::ranges::find_if(images, [&](const graphics::GpuObject<gpu::Device::Image>& image) { return image.get() != before && image.get() != after; });
    const gpu::Device::Image target = spare->get();

    const ViewState3D::PostMaskPass& pass = view.postMasks[view.postMaskOfEffect[index]];
    const MaskBlock block{.settings = {view.postEntries[index]->mask->invert ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};
    gpu::Device::Bindings bindings;
    bindings.textures[0] = before;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[1] = after;
    bindings.samplers[1] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[2] = pass.mask.getImage();
    bindings.samplers[2] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const int layers = ViewState3D::getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *maskShader, "mask3d", {}, shape.format, gpu::Device::ColorMask::All, layers);
    const gpu::Device::ColorAttachment color{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, color, shape.width, shape.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-post3d-mix-pass", layers);
    return target;
}

// The outlines of the view draw over its image in its destination, and each eye of a pair that draws in one pass of two views draws its layer of the outlines that the first eye drew.
void MaskDrawer3D::drawOutlineEdge(const ViewState3D& view, const graphics::FramePass& pass, const math::Rect2D& clip) {
    const bool encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const Outline3D::Edge edge{
        .pass = pass,
        .area = view.area,
        .clip = clip,
        .pixelsPerPoint = shared.getViewPixelsPerPoint(view),
        .lines = static_cast<float>(view.lines),
        .parity = static_cast<float>(view.parity),
        .toOutput = ViewState3D::getOutputSpace(view.camera.outputColorSpace).toOutput,
        .encodes = encodes,
        .channels = view.channels,
        .seconds = shared.reducedMotion ? std::optional<double>() : shared.elapsedSeconds,
        .layer = view.eyeLayer,
    };
    const ViewState3D& drawn = view.eyeLayer == 1 ? shared.views[*view.partner] : view;
    if (drawn.outline.drawEdge(shared.device, *outlineShader, edge)) {
        ++shared.stats.drawCalls;
    }
}

} // namespace haylen::graphics3d
