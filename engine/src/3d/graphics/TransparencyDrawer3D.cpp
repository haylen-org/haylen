#include "3d/graphics/TransparencyDrawer3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/SplatDrawer3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// A view that weighs blended surfaces keeps the images of its weighted transparency at its size, with images of its samples that live in the memory of the tiles of a tile GPU for the passes that resolve them. The second eye of a pair that draws in one pass of two views keeps none, since the images of the first hold a layer for each eye, and a view gives back the images that it did not draw into for a while.
void TransparencyDrawer3D::prepareTransparency(ViewState3D& view) {
    if (view.eyeLayer == 1) {
        view.lightCopy = {};
        view.weightedSums = {};
        view.revealage = {};
        view.sumSamples = {};
        view.revealSamples = {};
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const int layers = ViewState3D::getViews(view);
    const gpu::Device::TextureType type = layers > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    if (view.transmits) {
        view.copyFrame = shared.frame;

        // The copy keeps a mip level down to one pixel where the device makes the smaller levels of the format of the view, and the shadows of a frame without an atlas read a stand-in of one texel, which no light reads.
        const bool levels = gpu.getCapabilities().getFormat(view.format).mipmaps;
        shared.degradations.add(Degradation3D::Kind::TransmissionBlur, levels ? 0 : view.transmissiveDraws, shared.deviceSupport.getReason(Degradation3D::Kind::TransmissionBlur), core::Log::Level::Info);
        const int count = levels ? static_cast<int>(std::bit_width(static_cast<unsigned>(std::max(view.width, view.height)))) : 1;
        const bool copyKept = view.lightCopy.isValid() && view.copyWidth == view.width && view.copyHeight == view.height && view.copyLevels == count && view.copyLayers == layers && view.copyFormat == view.format;
        if (!copyKept) {
            view.lightCopy = shared.device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .mipLevels = count, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-copy3d"});
            view.copyWidth = view.width;
            view.copyHeight = view.height;
            view.copyLevels = count;
            view.copyLayers = layers;
            view.copyFormat = view.format;
        }

        if (!shadowImages.shadowAtlas.isValid() && !shadowImages.shadowStandIn.isValid()) {
            shadowImages.shadowStandIn = shared.device.makeImage({.width = 1, .height = 1, .format = *shared.deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-shadows3d-stand-in"});
        }

        shadowMaps.prepareShadowSampler();
        viewImages.prepareScaleShader();
        shared.prepareScreenTexels();
    } else if (view.copyFrame + ViewState3D::kKeptFrames < shared.frame) {
        view.lightCopy = {};
    }

    if (view.weightedDraws == 0) {
        if (view.weightedFrame + ViewState3D::kKeptFrames < shared.frame) {
            view.weightedSums = {};
            view.revealage = {};
            view.sumSamples = {};
            view.revealSamples = {};
        }

        return;
    }

    view.weightedFrame = shared.frame;

    if (!weightedShader) {
        weightedShader = shared.shaders.get("weighted3d");
    }

    const bool kept = view.weightedSums.isValid() && view.weightedWidth == view.width && view.weightedHeight == view.height && view.weightedSamples == view.samples && view.weightedLayers == layers;
    if (kept) {
        return;
    }

    view.weightedWidth = view.width;
    view.weightedHeight = view.height;
    view.weightedSamples = view.samples;
    view.weightedLayers = layers;
    view.weightedSums = shared.device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .format = kSumsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-weighted3d-sums"});
    view.revealage = shared.device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .format = ViewImages3D::kRevealageFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-weighted3d-revealage"});
    view.sumSamples = {};
    view.revealSamples = {};
    if (view.samples > 1) {
        view.sumSamples = shared.device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = kSumsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-weighted3d-sum-samples"});
        view.revealSamples = shared.device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = ViewImages3D::kRevealageFormat, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-weighted3d-reveal-samples"});
    }
}

// The weighted surfaces add their weighted light and alpha into the sums in one pass and multiply the revealage by 1 minus their alpha in another, in any order, both tested against the depth of the view without writing it, and both for the two eyes at once in passes of two views.
void TransparencyDrawer3D::drawWeighted(const ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    const gpu::Device::DepthStencilAttachment depthAttachment = shared.getViewDepth(view, false, false);
    const bool resolves = view.samples > 1;
    const RenderWorld3D::Instances instances = view.world->getInstances();

    const gpu::Device::ColorAttachment sums{.image = resolves ? view.sumSamples.get() : view.weightedSums.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::transparent(), .resolve = resolves ? view.weightedSums.get() : gpu::Device::Image{}};
    shared.composer.beginPass({.colors = std::span(&sums, 1), .depthStencil = depthAttachment, .label = "haylen-weighted3d-sums-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    AppliedState3D added;
    for (const DrawItem3D& draw : view.draws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (DrawItem3D::isWeighted(view, instances, draw, material)) {
            const MeshState3D meshState{.faces = material.getOptions().doubleSided ? MeshState3D::Faces::Both : MeshState3D::Faces::Front, .writesDepth = false, .alpha = MeshState3D::AlphaDraw::Weighted};
            surfaceDrawer.drawSurface(view, draw, meshState, added);
        }
    }

    shared.composer.endPass();

    const gpu::Device::ColorAttachment revealed{.image = resolves ? view.revealSamples.get() : view.revealage.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::white(), .resolve = resolves ? view.revealage.get() : gpu::Device::Image{}};
    shared.composer.beginPass({.colors = std::span(&revealed, 1), .depthStencil = depthAttachment, .label = "haylen-reveal3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    AppliedState3D multiplied;
    for (const DrawItem3D& draw : view.draws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (DrawItem3D::isWeighted(view, instances, draw, material)) {
            drawRevealage(view, draw, multiplied, Revealed::Revealage);
        }
    }

    shared.composer.endPass();
}

// The blended surfaces of a view whose antialiasing reads its reactive mask draw their alpha into it once the view drew its surfaces, the overlays aside, tested against the depth of its opaque surfaces in the G-buffer without writing it, so each pixel holds how much the blended surfaces in front of the opaque ones cover it. A material that keeps `reactive` off leaves its surfaces out, as do the surfaces without tone mapping, which join the image after the antialiasing.
void TransparencyDrawer3D::drawReactive(const ViewState3D& view) {
    if (!view.reactive.isValid()) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment mask{.image = view.reactive.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
    shared.composer.beginPass({.colors = std::span(&mask, 1), .depthStencil = depthAttachment, .label = "haylen-reactive3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    AppliedState3D applied;
    for (const DrawItem3D& draw : view.draws) {
        if (DrawItem3D::isCloud(instances, draw)) {
            splatLayer.drawCloud(view, draw, splatLayer.getSplatLook(view), SplatDrawer3D::Part::Coverage, {.format = ViewImages3D::kRevealageFormat, .depthFormat = view.depthFormat});
            applied = {};
            continue;
        }

        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (DrawItem3D::getQueue(material) == DrawItem3D::Queue::Blend && DrawItem3D::getDrawQueue(draw) != DrawItem3D::Queue::Overlay && material.getOptions().reactive && !ViewState3D::isUntoned(material) && !ViewState3D::showsPaths(view, draw, material)) {
            drawRevealage(view, draw, applied, Revealed::Reactive);
        }
    }

    shared.composer.endPass();
}

// Draws the alpha of a blended surface into the revealage or the reactive mask with the variant of the revealage of its surface program.
void TransparencyDrawer3D::drawRevealage(const ViewState3D& view, const DrawItem3D& draw, AppliedState3D& applied, Revealed revealed) {
    gpu::Device& gpu = shared.device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = instances.meshes[draw.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
    const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const std::uint64_t pipelineBits = SurfaceVariants3D::getPipelineBits(mesh, material, false, false);
    const std::uint64_t bits = SurfaceVariants3D::getRevealBits(mesh, material, pipelineBits) | DrawItem3D::getDrawBits(draw, mesh) | ViewState3D::getViewBits(view);
    const gpu::Device::Pipeline pipeline = getRevealPipeline(variants.getSurfaceShader(material), bits, mesh, view, revealed);
    if (pipeline != applied.pipeline) {
        if (shared.waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        viewImages.applyViewBlock(view);
        applied = {.pipeline = pipeline};
        ++shared.stats.pipelineChanges;
    }

    gpu::Device::Bindings bindings;
    const int copies = binder.bindMesh(bindings, mesh, material, shared.buffers[view.buffer], shared.getStream(view), draw, instances);
    binder.bindLights(bindings, view, view.lightsBuffer);
    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        binder.bindMaterialTextures(bindings, material);
    } else if (SurfaceVariants3D::readsBaseColor(bits)) {
        binder.bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & SurfaceBits3D::kExtensionsBit) != 0) {
        binder.bindMaps(bindings, material);
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    if (applied.material != &material || applied.version != material.getVersion() || applied.clips != draw.clips) {
        binder.applyMaterial(pipeline, material, DrawItem3D::getAlphaDraw(material.getOptions(), 1), view.alphaNoise, view, view.block.viewProjection, DrawItem3D::getDrawClip(view, instances, draw, material));
        applied.material = &material;
        applied.version = material.getVersion();
        applied.clips = draw.clips;
    }

    binder.drawIndices(*range, copies, ViewState3D::getViews(view) == 1);
    binder.countDraw(static_cast<std::size_t>(copies) * (range->count / 3));
}

// The pipelines of the revealage live with the surface shader, one for each set of bits and count of samples, and multiply the revealage by 1 minus the alpha they draw, tested against the depth of the view without writing it. Those of the reactive mask draw one sample, since the depth of the G-buffer they test against holds one, and lay the alpha over what the mask holds, so it holds 1 minus the product of 1 minus the alpha of every surface.
gpu::Device::Pipeline TransparencyDrawer3D::getRevealPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view, Revealed revealed) {
    const bool reactive = revealed == Revealed::Reactive;
    const int samples = reactive ? 1 : view.samples;
    const std::uint64_t key = pipelines.getStateKey((reactive ? kReactiveKey : kRevealKey) | bits | (static_cast<std::uint64_t>(samples) << 21U), DrawItem3D::getViewState(view, {}));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::string name = variants.getVariant(shader, bits, SurfaceVariants3D::Pass::Reveal);
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name, ViewState3D::getViews(view));
    const SurfacePipelines3D::VertexInputs inputs = pipelines.getVertexInputs(shader, name, mesh);
    using Factor = gpu::Device::BlendFactor;
    const Factor source = reactive ? Factor::One : Factor::Zero;
    const gpu::Device::ColorTarget color{.format = ViewImages3D::kRevealageFormat, .blend = {.enabled = true, .sourceColor = source, .destinationColor = Factor::OneMinusSourceColor, .sourceAlpha = source, .destinationAlpha = Factor::OneMinusSourceAlpha}};
    const bool doubleSided = ((bits >> 8U) & 1U) != 0;
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less, .depthWrite = false};
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(&color, 1),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = DrawItem3D::getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = shared.pipelineWaits.getQueue(),
        .label = reactive ? "haylen-reactive3d" : "haylen-reveal3d",
    });
    return binder.keepPipeline(shader, key, program, std::move(made));
}

// Copies the light of the view, resolved into one sample, into the copy that transmissive surfaces read, both eyes at once in a pass of two views, and fills its smaller mip levels, which blur it for rough surfaces.
void TransparencyDrawer3D::copyLight(const ViewState3D& view) {
    if (view.weighted) {
        viewImages.resolveView(view, 0);
    }

    const int passViews = ViewState3D::getViews(view);
    const ViewImages3D::ScaleBlock block{.settings = {1.0F, 1.0F, 1.0F, 0.0F}, .size = {1.0F / static_cast<float>(view.width), 1.0F / static_cast<float>(view.height), 0.0F, 0.0F}};
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.eyeLayer == 0 ? view.stereoColor.get() : view.target.getTexture().getResource()->getImage();
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *viewImages.getScaleShader(), "scale3d", {}, view.format, gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment color{.image = view.lightCopy.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-copy3d-pass", passViews);
    ++shared.stats.passes;
    if (view.copyLevels > 1) {
        shared.device.getGpu().generateMipmaps(view.lightCopy.get());
    }
}

// Lays the weighted average of the light of the weighted surfaces over the view, premultiplied by the share of each pixel that they cover, into every sample of the view, or over both eyes at once in a pass of two views, with the depth of the view that the overlays after it draw with.
void TransparencyDrawer3D::layWeighted(const ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const bool adds = view.blendsAdded;
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.format) | (static_cast<std::uint64_t>(view.samples) << 8U) | (adds ? 1ULL << 16U : 0U) | (stereo ? 1ULL << 17U : 0U) | (view.stencilDepth ? 1ULL << 18U : 0U);
    gpu::Device::Pipeline pipeline = weightedShader->findPipeline(key);
    if (!shared.pipelineWaits.serves(pipeline)) {
        using Factor = gpu::Device::BlendFactor;
        const gpu::Device::ColorTarget color{.format = view.format, .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha}};
        const std::array<gpu::Device::ColorTarget, 2> colors{color, color};
        const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
        std::array<std::string_view, 2> features{};
        std::size_t count = 0;
        if (adds) {
            features[count++] = "additive";
        }

        if (stereo) {
            features[count++] = "stereo";
        }

        const std::optional<std::string> name = weightedShader->findVariant("weighted3d", std::span(features).first(count));
        const graphics::Shader::Program& program = weightedShader->getProgram(shared.device, name.value(), ViewState3D::getViews(view));
        pipeline = weightedShader->keepPipeline(key, shared.device.makePipeline({.program = program.program.get(), .colors = std::span(colors.data(), adds ? 2 : 1), .depthStencil = depthStencil, .sampleCount = view.samples, .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-weighted3d"}));
    }

    if (shared.waitsForPipeline(pipeline)) {
        return;
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    const gpu::Device::Sampler nearest = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[0] = view.weightedSums.get();
    bindings.textures[1] = view.revealage.get();
    bindings.samplers[0] = nearest;
    bindings.samplers[1] = nearest;
    gpu.applyBindings(bindings);
    const ViewOutput3D::TurnBlock turn{.turn = {ViewImages3D::kIdentity[0], ViewImages3D::kIdentity[1], ViewImages3D::kIdentity[4], ViewImages3D::kIdentity[5]}};
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
}

} // namespace haylen::graphics3d
