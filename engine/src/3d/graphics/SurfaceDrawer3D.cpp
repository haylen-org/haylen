#include "3d/graphics/SurfaceDrawer3D.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// The opaque and masked surfaces of a view whose camera names effects draw their normals, their roughness and their depth into its G-buffer, one sample each, with their motion where the effects read it, before the effects read them. The draws of the view sort the blended surfaces last, and the G-buffer stops at the first of them. The depth images take turns, so the depth of the frame before stays.
void SurfaceDrawer3D::drawSurfaces(ViewState3D& view) {
    if (!ViewState3D::drawsGBuffer(view)) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const bool moving = view.motion.isValid();
    if (moving) {
        view.depthIndex ^= 1U;
    }

    const std::array<gpu::Device::ColorAttachment, 2> colors{{
        {.image = view.surfaceNormals.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()},
        {.image = view.motion.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()},
    }};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    shared.composer.beginPass({.colors = std::span(colors.data(), moving ? 2 : 1), .depthStencil = depthAttachment, .label = "haylen-gbuffer3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    drawDepthSurfaces(view, DrawItem3D::Queue::Mask, ViewState3D::getViewBits(view) | (moving ? SurfaceBits3D::kMotionBit : 0U), false);
    if (moving) {
        skyDrawer.drawSkyMotion(view);
    }
    shared.composer.endPass();
}

// Draws the surfaces of the draws of a view up to the last queue with the program of the G-buffer: into the G-buffer, or into the depth of the view for its depth prepass, whose pipelines write no color and which leaves out the surfaces that write no depth and those that test a stencil, which the pass of the view fills in the order of its draws. Both leave out the surfaces without tone mapping, which take no effect of the screen. The draws sort the queues in order, so the list stops at the first draw past the last queue.
void SurfaceDrawer3D::drawDepthSurfaces(const ViewState3D& view, DrawItem3D::Queue last, std::uint64_t passBits, bool prepass, bool pathsOnly) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    AppliedState3D applied;
    if (!prepass) {
        for (const DrawItem3D& draw : view.capDraws) {
            drawDepthSurface(view, draw, passBits, prepass, false, applied);
        }
    }

    for (const DrawItem3D& draw : view.draws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (DrawItem3D::getDrawQueue(draw) > last) {
            break;
        }

        if ((ViewState3D::isUntoned(material) && view.debugView == DebugView3D::None) || (prepass && (!DrawItem3D::writesDepth(material.getOptions()) || DrawItem3D::testsStencil(view, material)))) {
            continue;
        }

        if (pathsOnly && !ViewState3D::showsPaths(view, draw, material)) {
            continue;
        }

        drawDepthSurface(view, draw, passBits, prepass, false, applied);
    }
}

void SurfaceDrawer3D::drawDepthSurface(const ViewState3D& view, const DrawItem3D& draw, std::uint64_t passBits, bool prepass, bool adds, AppliedState3D& applied) {
    const bool joins = ViewState3D::getViews(view) == 1;
    if (joins && draw.follows) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = shared.getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
    const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    std::uint64_t bits = SurfaceVariants3D::getSurfaceBits(mesh, material, SurfaceVariants3D::getPipelineBits(mesh, material, false, false)) | DrawItem3D::getDrawBits(draw, mesh) | DrawItem3D::getCutBits(draw) | passBits;
    if ((passBits & SurfaceBits3D::kMotionBit) != 0 && mesh.getDeformation().keepsMotion) {
        bits |= stillness.followMotion(view, draw, mesh, material, bits);
    }

    if (view.debugView != DebugView3D::None && !variants.hasVariant(variants.getSurfaceShader(material), bits & ~(SurfaceBits3D::kLayoutBits | SurfaceBits3D::kContourNormalsBit), SurfaceVariants3D::Pass::Surfaces)) {
        variants.noteDebugShader(view, variants.getSurfaceShader(material), "gbuffer");
        return;
    }

    const gpu::Device::Pipeline pipeline = pipelines.getSurfacePipeline(variants.getSurfaceShader(material), bits, mesh, view, prepass, adds, DrawItem3D::getDrawState(draw, material));
    if (pipeline != applied.pipeline) {
        if (shared.leavesOut(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        viewImages.applyViewBlock(view);
        applied = {.pipeline = pipeline};
        ++shared.stats.pipelineChanges;
    }

    gpu::Device::Bindings bindings;
    const int copies = binder.bindMesh(bindings, mesh, material, shared.buffers[view.buffer], shared.getStream(view), draw, instances, joins);
    binder.bindLights(bindings, view, view.lightsBuffer);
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

    shared.applyStencilReference(view, draw, material, applied);

    // A surface of the G-buffer cuts its alpha as one sample does, against its cutoff or the noise of hashed alpha.
    if (applied.material != &material || applied.version != material.getVersion() || applied.fade != draw.fade || applied.clips != draw.clips) {
        binder.applyMaterial(pipeline, material, DrawItem3D::getAlphaDraw(material.getOptions(), 1), view.alphaNoise, view, view.block.viewProjection, DrawItem3D::getDrawClip(view, instances, draw, material), {}, {AppliedState3D::kEveryLayer, true}, std::nullopt, draw.fade);
        applied.material = &material;
        applied.version = material.getVersion();
        applied.fade = draw.fade;
        applied.clips = draw.clips;
    }

    if (view.cells) {
        binder.scissorCell(view, instances, draw);
    }

    binder.drawRange(shared.getStream(view), draw, *range, copies, joins);
}

// The surfaces without tone mapping draw after every other surface of the view, in the order of their queues, into an image of their own, which their pass clears, over the depth of the view, which they test and write as their materials say, through the projection without the jitter of the antialiasing, so their edges hold still while the antialiasing gathers frames. The samples of that color resolve as the pass ends, or by their weights in a pass of their own on a device that reads them one by one.
void SurfaceDrawer3D::drawUntoned(ViewState3D& view) {
    if (view.untonedDraws == 0) {
        view.untoned = {};
        return;
    }

    view.steadyBlock = view.block;
    view.steadyBlock.viewProjection = (view.steadyProjection * view.viewMatrix).values;
    const gpu::Device::Image resolved = view.untonedTarget.getTexture().getResource()->getImage();
    gpu::Device::ColorAttachment color{.image = view.untonedTarget.getColorAttachment(0), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    if (view.samples > 1 && !view.weighted) {
        color.store = gpu::Device::Store::Discard;
        color.resolve = resolved;
    }

    const bool keeps = view.camera.clear == Camera3D::Clear::None;
    const gpu::Device::Store store = keeps ? gpu::Device::Store::Store : gpu::Device::Store::Discard;
    gpu::Device::DepthStencilAttachment depthAttachment{.image = view.weighted ? view.sampleDepth.get() : view.target.getDepthAttachment(), .depthLoad = gpu::Device::Load::Keep, .depthStore = store};
    if (view.stencilDepth) {
        depthAttachment.stencilLoad = gpu::Device::Load::Keep;
        depthAttachment.stencilStore = store;
    }

    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-untoned3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    shared.device.getGpu().applyViewport(pixels);
    shared.device.getGpu().applyScissor(pixels);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    AppliedState3D applied;
    for (const DrawItem3D& draw : view.draws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        if (!ViewState3D::isUntoned(material)) {
            continue;
        }

        const Material3D::Options& options = material.getOptions();
        MeshState3D meshState{.faces = options.doubleSided ? MeshState3D::Faces::Both : MeshState3D::Faces::Front, .writesDepth = DrawItem3D::writesDepth(options), .alpha = DrawItem3D::getAlphaDraw(options, view.samples, draw.clips != 0), .render = RenderState3D::of(options), .steady = true};
        if (DrawItem3D::getDrawQueue(draw) == DrawItem3D::Queue::Overlay) {
            meshState.depthTest = MeshState3D::DepthTest::Always;
            meshState.writesDepth = false;
        } else if (DrawItem3D::getQueue(material) == DrawItem3D::Queue::Blend && options.doubleSided && !options.singlePass) {
            meshState.faces = MeshState3D::Faces::Back;
            drawSurface(view, draw, meshState, applied);
            meshState.faces = MeshState3D::Faces::Front;
        }

        drawSurface(view, draw, meshState, applied);
    }

    shared.composer.endPass();
    if (view.samples > 1 && view.weighted) {
        viewImages.resolveView(view, view.untonedTarget, 0);
    }

    view.untoned = resolved;
}

// The caps draw before every surface of the view and leave its stencil as they found it, 0, so a material with a stencil never meets their count.
void SurfaceDrawer3D::drawCaps(const ViewState3D& view, AppliedState3D& applied) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (const DrawItem3D& draw : view.capDraws) {
        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        drawSurface(view, draw, material, DrawItem3D::getMeshState(view, draw, material, false), applied);
    }
}

// An instance of a view on the screen that comes into the reach of an effect of the world, or leaves it, draws through the program it had until the other one compiled, so no frame waits for it. A view that nobody saw yet takes the larger program in the place of the smaller one too, since both draw the same surface where no effect reaches, so a world that a preparation readied shows at once.
gpu::Device::Pipeline SurfaceDrawer3D::choosePipeline(const ViewState3D& view, const Mesh3D& mesh, const Material3D& material, const MeshState3D& meshState, std::uint64_t bits) {
    const graphics::Shader& shader = variants.getSurfaceShader(material);
    const bool shows = shared.pipelineWaits.getQueue() == nullptr;
    const bool reached = (bits & SurfaceBits3D::kWorldEffectsBit) != 0;
    const std::uint64_t other = SurfaceVariants3D::switchWorldEffects(shared.views[view.leader], bits);
    const auto getWanted = [&] { return pipelines.getMeshPipeline(shader, meshState, bits, mesh, view); };
    const bool settled = (!shows && reached) || pipelines.isMeshPipelineReady(shader, meshState, bits, view) || !pipelines.isMeshPipelineReady(shader, meshState, other, view);
    if (settled || !pipelines.compilesAhead(getWanted)) {
        return getWanted();
    }

    // The draws left out ask for the frame that shows the program once it is ready, while the picture is whole without it.
    const std::size_t waited = shared.pipelineWaits.getCount();
    shared.pipelineWaits.add();
    shared.pipelineWaits.restore(waited);
    return pipelines.getMeshPipeline(shader, meshState, other, mesh, view);
}

// Draws a submesh of the view with the mesh program in the state, applying only what the draw before it did not.
void SurfaceDrawer3D::drawSurface(const ViewState3D& view, const DrawItem3D& draw, const MeshState3D& meshState, AppliedState3D& applied) {
    drawSurface(view, draw, DrawItem3D::getDrawMaterial(view, view.world->getInstances(), draw), meshState, applied);
}

void SurfaceDrawer3D::drawSurface(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, const MeshState3D& meshState, AppliedState3D& applied) {
    const bool joins = ViewState3D::getViews(view) == 1;
    if (joins && draw.follows) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = shared.getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const ViewState3D& leader = shared.views[view.leader];
    const bool transmits = view.transmits && Material3D::isTransmissive(material.getOptions());
    DrawBinder3D::checkCoordinates(mesh, material);
    const std::uint64_t bits = variants.getColorBits(view, draw, mesh, material, meshState.adds);

    // The blocks of the view and the material and the bindings go again with every pipeline, since a device may lose them with the pipeline before.
    const gpu::Device::Pipeline pipeline = choosePipeline(view, mesh, material, meshState, bits);
    if (ViewState3D::awaitsReflectionEnvironment(view, material)) {
        shared.pipelineWaits.add();
        return;
    }

    if (pipeline != applied.pipeline) {
        if (shared.leavesOut(pipeline)) {
            pipelines.reportRefusal(variants.getSurfaceShader(material), meshState, bits, pipeline);
            return;
        }

        gpu.applyPipeline(pipeline);
        if (meshState.steady) {
            gpu.applyUniforms(SurfaceSlots3D::kViewBlock, std::as_bytes(std::span(&view.steadyBlock, 1)));
        } else {
            viewImages.applyViewBlock(view);
        }

        if (transmits) {
            binder.applyTransmissionBlock(view);
        }

        applied = {.pipeline = pipeline};
        ++shared.stats.pipelineChanges;
    }

    shared.applyStencilReference(view, draw, material, applied);
    gpu::Device::Bindings bindings;
    const int copies = binder.bindMesh(bindings, mesh, material, shared.buffers[view.buffer], shared.getStream(view), draw, instances, joins);
    const ViewState3D::ReflectionEnvironment* reflection = ViewState3D::findReflectionEnvironment(view, material);
    binder.bindLights(bindings, view, reflection != nullptr ? reflection->buffer : view.lightsBuffer);
    const gpu::Device::Sampler clusterSampler = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if ((bits & SurfaceBits3D::kLitBit) != 0 && shared.deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[SurfaceSlots3D::kLightRecordsStorage] = view.lightRecordsBuffer.getGpuBuffer();
        bindings.storageBuffers[SurfaceSlots3D::kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
        bindings.storageBuffers[SurfaceSlots3D::kLtcStorage] = viewLights.getLtcBuffer().getGpuBuffer();
    } else if ((bits & SurfaceBits3D::kLitBit) != 0) {
        bindings.textures[SurfaceSlots3D::kLightDataSlot] = view.lightImage.get();
        bindings.samplers[SurfaceSlots3D::kLightSamplerSlot] = clusterSampler;
    }

    if ((bits & (SurfaceBits3D::kLitBit | SurfaceBits3D::kDisplayBit)) != 0) {
        bindings.samplers[SurfaceSlots3D::kLinearSamplerSlot] = shared.linearSampler;
        if (reflection != nullptr) {
            bindings.textures[SurfaceSlots3D::kEnvironmentSlot] = reflection->bake->cube;
        } else {
            bindings.textures[SurfaceSlots3D::kEnvironmentSlot] = view.environment ? view.environment->cube : shared.device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
        }
    }

    if ((bits & SurfaceBits3D::kLitBit) != 0) {
        bindings.textures[SurfaceSlots3D::kLightLayersSlot] = lightLayers.getImage();
    }

    if ((bits & SurfaceBits3D::kLitBit) != 0 && !transmits) {
        const gpu::Device::Image layers = decalAtlas.getImage();
        bindings.textures[SurfaceSlots3D::kDecalLayersSlot] = layers.isValid() ? layers : shared.device.getWhiteTexture(gpu::Device::TextureType::Array).getResource()->getImage();
    }

    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        binder.bindMaterialTextures(bindings, material);
    } else if (SurfaceVariants3D::readsBaseColor(bits)) {
        binder.bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & SurfaceBits3D::kDisplayBit) != 0) {
        binder.bindTexture(bindings, SurfaceSlots3D::kMatcapSlot, options.matcapTexture);
        if ((bits & SurfaceBits3D::kMapsBit) != 0) {
            binder.bindTexture(bindings, SurfaceSlots3D::kNormalTextureSlot, options.normalTexture);
        }
    } else if (SurfaceVariants3D::readsSurfaceTextures(bits)) {
        const std::array<const graphics::Texture*, kSurfaceTextures> surfaceTextures{&options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
        for (std::size_t index = 0; index < surfaceTextures.size(); ++index) {
            binder.bindTexture(bindings, index + 1, *surfaceTextures[index]);
        }
    }

    if ((bits & SurfaceBits3D::kExtensionsBit) != 0 && !material.hasShader()) {
        binder.bindMaps(bindings, material);
    }

    // A view of a group camera reads the shadows block of the view that leads the group. The search for the casters of the percentage-closer filters reads the depths of the atlas one by one through the sampler of single texels, and the variance filters blend the moments through the sampler that blends texels.
    if ((bits & SurfaceBits3D::kShadowBit) != 0) {
        const gpu::Device::Image atlas = shadowImages.shadowAtlas.isValid() ? shadowImages.shadowAtlas.getResource()->getImage() : shadowImages.shadowStandIn.get();
        bindings.uniformBuffers[SurfaceSlots3D::kShadowsBlock] = {.buffer = leader.shadowsBuffer.getGpuBuffer()};
        bindings.textures[SurfaceSlots3D::kShadowSlot] = atlas;
        bindings.samplers[SurfaceSlots3D::kShadowSlot] = shadowImages.shadowSampler.get();
        bindings.textures[SurfaceSlots3D::kShadowDepthsSlot] = atlas;
        bindings.samplers[SurfaceSlots3D::kNearestSamplerSlot] = clusterSampler;
    }

    // The images of the light of the screen read through the sampler of single texels, and one that no effect of the view writes is a texel, or an array of a texel for each eye in a pass of two views. The images tell the surfaces of the G-buffer, so a surface that stays out of it, such as a blended one, takes its whole light instead of the shadows and the reflections of the surface behind it.
    if ((bits & SurfaceBits3D::kOcclusionBit) != 0) {
        const bool stereo = (bits & SurfaceBits3D::kStereoBit) != 0;
        const bool measured = DrawItem3D::getDrawQueue(draw) <= DrawItem3D::Queue::Mask;
        const gpu::Device::Image black = stereo ? shared.blackLayers.get() : shared.blackTexel.get();
        const gpu::Device::Image white = stereo ? shared.whiteLayers.get() : shared.whiteTexel.get();
        bindings.textures[SurfaceSlots3D::kOcclusionSlot] = measured && view.occlusion.isValid() ? view.occlusion.get() : white;
        bindings.samplers[SurfaceSlots3D::kNearestSamplerSlot] = clusterSampler;
        bindings.textures[SurfaceSlots3D::kReflectionsSlot] = measured && view.reflections.isValid() ? view.reflections.get() : black;
        bindings.textures[SurfaceSlots3D::kIndirectSlot] = measured && view.indirect.isValid() ? view.indirect.get() : black;
    }

    // A soft surface reads the depth and the normals of the G-buffer through the sampler of single texels.
    if ((bits & SurfaceBits3D::kSoftBit) != 0) {
        bindings.textures[SurfaceSlots3D::kViewDepthSlot] = view.surfaceDepths[view.depthIndex].get();
        bindings.textures[SurfaceSlots3D::kViewNormalsSlot] = view.surfaceNormals.get();
        bindings.samplers[SurfaceSlots3D::kViewDepthSamplerSlot] = clusterSampler;
    }

    // A transmissive surface reads the depth of the G-buffer through the sampler of single texels, and the copy of the light of the view with its mip levels.
    if (transmits) {
        bindings.textures[SurfaceSlots3D::kViewDepthSlot] = view.surfaceDepths[view.depthIndex].get();
        bindings.textures[SurfaceSlots3D::kCopySlot] = view.lightCopy.get();
        bindings.samplers[SurfaceSlots3D::kCopySamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    const AppliedState3D::Receiver receiver = DrawItem3D::getReceiver(instances, draw.place, view.receiverLayers);
    if (applied.material != &material || applied.version != material.getVersion() || applied.receiver != receiver || applied.fade != draw.fade || applied.clips != draw.clips) {
        binder.applyMaterial(pipeline, material, meshState.alpha, view.alphaNoise, view, meshState.steady ? view.steadyBlock.viewProjection : view.block.viewProjection, DrawItem3D::getDrawClip(view, instances, draw, material), {}, receiver, std::nullopt, draw.fade);
        applied.material = &material;
        applied.version = material.getVersion();
        applied.receiver = receiver;
        applied.fade = draw.fade;
        applied.clips = draw.clips;
    }

    if (view.cells) {
        binder.scissorCell(view, instances, draw);
    }

    binder.drawRange(shared.getStream(view), draw, *range, copies, joins);
}

} // namespace haylen::graphics3d
