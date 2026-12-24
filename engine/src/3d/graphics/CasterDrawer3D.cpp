#include "3d/graphics/CasterDrawer3D.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/Deformations3D.hpp"
#include "3d/graphics/InstanceCulling3D.hpp"
#include "3d/graphics/MeshDeformation3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// A caster that a compute program bends waits for that program as it waits for its pipeline, since the positions it draws come from both.
bool CasterDrawer3D::waitsForCaster(gpu::Device::Pipeline pipeline, std::uint32_t casterBits) {
    if ((casterBits & ShadowPlanner3D::kPreskinnedBit) == 0 || preskinned) {
        return shared.waitsForPipeline(pipeline);
    }

    bendsCasters = true;
    shared.pipelineWaits.add();
    return true;
}

void CasterDrawer3D::loadTiles() {
    tilesShader = shared.shaders.get("shadowtiles3d");
    tilesShader->prepare(shared.device);
}

void CasterDrawer3D::loadPreskinning() {
    if (MeshDeformation3D::preskins(shared.device.getGpu().getCapabilities()) && !shared.shaders.getFeatures().findMissingPackage(kPreskinProgram)) {
        graphics::Shader shader = shared.shaders.get(kPreskinProgram);
        shader.prepare(shared.device);
        preskinProgram.emplace(shared.device, std::move(shader), kPreskinProgram);
    }
}

// The occluders draw their depth through the caster variants of their surface shaders with the projection of the view, whose jitter their copies draw through too.
void CasterDrawer3D::drawPyramid(ViewState3D& view) {
    view.pyramidFrame = shared.frame;
    view.pyramid.prepare(shared.device, view.width, view.height, shared.deviceSupport.getDepthFormat(), shared.depth.reversedDepth);
    const gpu::Device::DepthStencilAttachment attachment{.image = view.pyramid.getImage(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    shared.composer.beginPass({.depthStencil = attachment, .label = "haylen-occluders3d-pass"});
    ++shared.stats.passes;
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    shared.device.getGpu().applyViewport(pixels);
    shared.device.getGpu().applyScissor(pixels);
    CasterPass pass{.format = shared.deviceSupport.getDepthFormat(), .samples = 1, .label = "haylen-occluders3d", .view = &view, .stream = &view.stream, .viewBlock = view.block, .instances = view.world->getInstances()};
    pass.viewBlock.viewProjection = view.viewProjection.values;
    for (const DrawItem3D& draw : view.occluderDraws) {
        drawCaster(pass, draw);
    }

    shared.composer.endPass();
    view.pyramid.build(shared.device, shared.composer, {.first = copyCulling.getCullingPipeline(CopyCulling3D::CullingProgram::FirstLevel), .later = copyCulling.getCullingPipeline(CopyCulling3D::CullingProgram::Level)});
}

// The skinned and morphed casters of every world that the frame draws bend before the first shadow map. While `preskin3d` compiles, the casters that it bends wait with it and stay listed for the next frame.
void CasterDrawer3D::preskinCasters() {
    bendsCasters = bendsCasters || std::ranges::any_of(shared.buffers, [](const WorldBuffer3D& buffer) { return buffer.drawn && buffer.deformations.getPositions().isValid(); });
    preskinned = preskinProgram && bendsCasters && preskinProgram->isReady(shared.device);
    if (!preskinned) {
        return;
    }

    const gpu::Device::Pipeline pipeline = preskinProgram->getPipeline(shared.device);
    for (WorldBuffer3D& buffer : shared.buffers) {
        if (buffer.drawn) {
            buffer.deformations.preskin(shared.device, shared.composer, pipeline);
        }
    }
}

// A skinned or morphed caster of depth takes the positions that a compute program bent, while a caster whose hooks read its normals or tangents, a transparent caster and a caster of the two eyes of a pass of two views bend their vertices themselves.
bool CasterDrawer3D::takesPreskinned(std::uint32_t casterBits) noexcept {
    constexpr std::uint32_t kDeformed = ShadowPlanner3D::kSkinBit | ShadowPlanner3D::kMorphBit;
    constexpr std::uint32_t kBendsItself = ShadowPlanner3D::kNormalBit | ShadowPlanner3D::kTangentBit | ShadowPlanner3D::kTransmittanceBit | ShadowPlanner3D::kCausticsBit | ShadowPlanner3D::kStereoBit;
    return (casterBits & kDeformed) != 0 && (casterBits & kBendsItself) == 0;
}

// The bits of the program that draws a surface into the depths, the moments, the transmittance or the planar shadow of a pass of casters. A cut opens the mesh, so a clipped caster of a shadow casts from both of its faces unless its material names them, and the light that enters the opening finds the far wall.
std::uint32_t CasterDrawer3D::getCasterBits(const CasterPass& pass, const Mesh3D& mesh, const Material3D& material, bool clips) const noexcept {
    std::uint32_t bits = ShadowPlanner3D::getCasterBits(mesh, material, pass.shadows, pass.transmittance);
    bits |= pass.moments ? ShadowPlanner3D::kMomentsBit : 0U;
    bits |= pass.planar ? ShadowPlanner3D::kPlanarBit : 0U;
    bits |= pass.stereoBlock ? ShadowPlanner3D::kStereoBit : 0U;
    if (pass.caustics && DrawItem3D::focusesCaustics(material)) {
        bits |= ShadowPlanner3D::kCausticsBit | (mesh.has(MeshData3D::Semantic::Normal) ? ShadowPlanner3D::kNormalBit : 0U);
    }

    if (clips && !pass.transmittance) {
        const bool opens = pass.shadows && material.getOptions().shadowFaces == Material3D::ShadowFaces::Auto;
        bits |= ShadowPlanner3D::kMaskBit | (opens ? ShadowPlanner3D::kDoubleSidedBit : 0U);
    }

    return pass.shadows && preskinProgram && takesPreskinned(bits) ? bits | ShadowPlanner3D::kPreskinnedBit : bits;
}

// Starts the pipelines of a caster, whole and clipped where its material or its clip group cuts its shadows, and counts each one while it compiles, without a draw, so a preparation touches no shadow that the views show.
void CasterDrawer3D::prepareCaster(const CasterPass& pass, const DrawItem3D& caster) {
    const Mesh3D& mesh = pass.instances.meshes[caster.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(caster.level)[caster.submesh];
    if (!DrawItem3D::getIndexRange(mesh, submesh)) {
        return;
    }

    const Material3D& material = DrawItem3D::getMaterial(pass.instances.materials[caster.place], submesh.material);
    const bool clipped = pass.shadows && ClipOwners3D::ofShadow(pass.instances, caster.place, material).cuts();
    for (const bool clips : {false, true}) {
        if (clips && !clipped) {
            continue;
        }

        const std::uint32_t bits = getCasterBits(pass, mesh, material, clips);
        static_cast<void>(waitsForCaster(pipelines.getCasterPipeline(variants.getSurfaceShader(material), bits | DrawItem3D::getDrawBits(caster, mesh), mesh, pass.format, pass.samples, pass.label), bits));
    }
}

// The casters of a world that prepares compile for every kind of shadow map that its lights in sight draw, wherever the casters stand, and for the depth of the occluders of a view that hides copies, with the programs that cull them.
void CasterDrawer3D::prepareCasters(const ViewState3D& view) {
    bool depths = false;
    bool moments = false;
    const auto take = [&](lighting3d::Light3D::ShadowFilter filter) { (DrawItem3D::isMoments(filter) ? moments : depths) = true; };
    for (std::size_t cascade = 0; cascade < view.shadows.cascadeCount; ++cascade) {
        take(view.shadows.cascades[cascade].filter);
    }

    for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
        take(planner.getFilter(view.shadows.quality.resolve(view.world->getLights()[request.light]).filter));
    }

    const bool hides = !copyCulling.getCullingPrograms().empty() && copyCulling.hidesCopies(view);
    if (!copyCulling.getCullingPrograms().empty()) {
        const bool planes = copyCulling.isCullingReady(InstanceCulling3D::Test::Planes);
        const bool occluders = !hides || copyCulling.isCullingReady(InstanceCulling3D::Test::Occluders);
        if (!planes || !occluders) {
            shared.pipelineWaits.add();
        }
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    CasterPass shadow{.label = "haylen-shadow3d", .view = &view, .viewBlock = view.block, .instances = instances, .shadows = true};
    CasterPass transmittance{.format = kTransmittanceFormat, .label = "haylen-transmittance3d", .view = &view, .viewBlock = view.block, .instances = instances, .shadows = true, .transmittance = true};
    const CasterPass occluder{.format = shared.deviceSupport.getDepthFormat(), .label = "haylen-occluders3d", .view = &view, .viewBlock = view.block, .instances = instances};
    shadow.format = shared.deviceSupport.getShadowFormat().value_or(shadow.format);
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        transmittance.caustics = CausticsBlock{};
    }

    bool transmits = false;
    for (const ViewState3D::PreparedInstance& prepared : view.prepared) {
        const std::span<const MeshData3D::Submesh> submeshes = instances.meshes[prepared.place].getSubmeshes(prepared.level);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = DrawItem3D::getMaterial(instances.materials[prepared.place], submeshes[submesh].material);
            const ShadowPlanner3D::Cast cast = instances.castsShadows[prepared.place] != 0 ? planner.getCast(material) : ShadowPlanner3D::Cast::None;
            for (const bool mirrored : {false, true}) {
                if (instances.getCopyCount(prepared.place, mirrored) == 0) {
                    continue;
                }

                const DrawItem3D caster{.key = mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = prepared.place, .submesh = submesh, .level = prepared.level};
                if (cast == ShadowPlanner3D::Cast::Transmittance && (depths || moments)) {
                    transmits = true;
                    prepareCaster(transmittance, caster);
                }

                if (cast == ShadowPlanner3D::Cast::Depth && depths) {
                    shadow.moments.reset();
                    prepareCaster(shadow, caster);
                }

                if (cast == ShadowPlanner3D::Cast::Depth && moments) {
                    shadow.moments = MomentsBlock{};
                    prepareCaster(shadow, caster);
                }

                if (hides && DrawItem3D::getDrawQueue(material) == DrawItem3D::Queue::Opaque && !ViewState3D::isUntoned(material) && material.hasCaster() && DrawItem3D::writesDepth(material.getOptions())) {
                    prepareCaster(occluder, caster);
                }
            }
        }
    }

    // A transparent caster that shows nowhere yet is in no tile, so no tile of the preparation clears its part of the transmittance map.
    if (transmits) {
        static_cast<void>(shared.waitsForPipeline(getWhitePipeline()));
    }
}

// Draws a submesh of an instance, or a run of instances, with the caster variant of its surface shader, which writes its depth, and the moments of its depth for a pass of moments. A masked or hashed caster reads the alpha of its material. A hashed one casts a shadow against the noise of the texels of the atlas, which spreads its thresholds evenly over every few texels, so the filter of the shadows gathers them into the share of its alpha, and the noise turns with the frames of a view whose antialiasing gathers them, which gathers the shadows of the turns too. A hashed caster of the depth of a target casts against noise that stays on its surface. A skinned or morphed caster bends as its surface does, and reads the positions that a compute program bent for a shadow map, where the device bends them.
void CasterDrawer3D::drawCaster(CasterPass& pass, const DrawItem3D& caster) {
    const bool joins = !pass.stereoBlock;
    if (joins && caster.follows) {
        return;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const Mesh3D& mesh = pass.instances.meshes[caster.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(caster.level)[caster.submesh];
    const Material3D& material = DrawItem3D::getMaterial(pass.instances.materials[caster.place], submesh.material);
    const std::uint32_t bits = getCasterBits(pass, mesh, material, caster.clips != 0);
    const bool focuses = (bits & ShadowPlanner3D::kCausticsBit) != 0;
    const bool bent = (bits & ShadowPlanner3D::kPreskinnedBit) != 0;
    const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const gpu::Device::Pipeline pipeline = pipelines.getCasterPipeline(variants.getSurfaceShader(material), bits | DrawItem3D::getDrawBits(caster, mesh), mesh, pass.format, pass.samples, pass.label);
    if (pipeline != pass.applied.pipeline) {
        if (waitsForCaster(pipeline, bits)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        if (pass.stereoBlock) {
            gpu.applyUniforms(SurfaceSlots3D::kViewBlock, std::as_bytes(std::span(&*pass.stereoBlock, 1)));
        } else {
            gpu.applyUniforms(SurfaceSlots3D::kViewBlock, std::as_bytes(std::span(&pass.viewBlock, 1)));
        }

        if (pass.moments) {
            gpu.applyUniforms(kCasterMomentsBlock, std::as_bytes(std::span(&*pass.moments, 1)));
        }

        if (focuses) {
            gpu.applyUniforms(kCasterCausticsBlock, std::as_bytes(std::span(&*pass.caustics, 1)));
        }

        pass.applied = {.pipeline = pipeline};
    }

    gpu::Device::Bindings bindings;
    const int copies = binder.bindMesh(bindings, mesh, material, shared.buffers[pass.view->buffer], *pass.stream, caster, pass.instances, joins);
    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        binder.bindMaterialTextures(bindings, material);
    } else if ((bits & (ShadowPlanner3D::kTextureBit | ShadowPlanner3D::kProjectedBit)) != 0) {
        binder.bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & ShadowPlanner3D::kExtensionsBit) != 0) {
        binder.bindMaps(bindings, material);
    }

    if (bent) {
        bindings.storageBuffers[Deformations3D::kPositionsStorage] = shared.buffers[pass.view->buffer].deformations.getPositions().getGpuBuffer();
    }

    if (focuses) {
        bindings.textures[SurfaceSlots3D::kShadowDepthsSlot] = shadowImages.shadowAtlas.getResource()->getImage();
        bindings.textures[SurfaceSlots3D::kCausticsMomentsSlot] = pass.causticsMoments;
        bindings.samplers[SurfaceSlots3D::kNearestSamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }

    if (bindings != pass.applied.bindings) {
        gpu.applyBindings(bindings);
        pass.applied.bindings = bindings;
    }

    if (pass.applied.material != &material || pass.applied.version != material.getVersion() || pass.applied.clips != caster.clips) {
        const MeshState3D::AlphaDraw alpha = getCasterAlphaDraw(options, pass.transmittance);
        const ClipOwners3D owners = pass.shadows ? ClipOwners3D::ofShadow(pass.instances, caster.place, material) : ClipOwners3D::ofSurface(&ViewState3D::getSightCamera(*pass.view), pass.instances, caster.place, material);
        const ClipPlanes3D clip = caster.clips != 0 ? owners.gather() : ClipPlanes3D{};
        binder.applyMaterial(pipeline, material, alpha, pass.alphaNoise, *pass.view, pass.viewBlock.viewProjection, clip, {}, {AppliedState3D::kEveryLayer, true}, pass.ray);
        pass.applied.material = &material;
        pass.applied.version = material.getVersion();
        pass.applied.clips = caster.clips;
    }

    const std::size_t instances = binder.drawRange(*pass.stream, caster, *range, copies, joins);
    shared.stats.shadowCasters += pass.shadows ? instances : 0U;
}

// The clear of a tile writes the farthest depth through a depth test that always passes, and the blur writes the half floats of the moments.
gpu::Device::Pipeline CasterDrawer3D::getTilesPipeline(bool blur) {
    const std::uint64_t key = blur ? 1U : 0U;
    if (const gpu::Device::Pipeline found = tilesShader->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    if (blur) {
        const gpu::Device::ColorTarget color{.format = kMomentsFormat};
        const graphics::Shader::Program& program = tilesShader->getProgram(shared.device, "shadowtiles3d_blur");
        return tilesShader->keepPipeline(key, shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-moments3d-blur"}));
    }

    const gpu::Device::DepthStencil depthStencil{.format = *shared.deviceSupport.getShadowFormat(), .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = true};
    const graphics::Shader::Program& program = tilesShader->getProgram(shared.device, "shadowtiles3d_clear");
    return tilesShader->keepPipeline(key, shared.device.makePipeline({.program = program.program.get(), .depthStencil = depthStencil, .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-shadows3d-clear"}));
}

// The clear of a part of the transmittance map writes white with the farthest depth, which the triangle of the clear of a tile of depths carries to its fragments.
gpu::Device::Pipeline CasterDrawer3D::getWhitePipeline() {
    constexpr std::uint64_t kKey = 2U;
    if (const gpu::Device::Pipeline found = tilesShader->findPipeline(kKey); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kTransmittanceFormat};
    const graphics::Shader::Program& program = tilesShader->getProgram(shared.device, "shadowtiles3d_white");
    return tilesShader->keepPipeline(kKey, shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-transmittance3d-clear"}));
}

// A caster draws a hashed surface against its noise and a masked one against its cutoff, and a transparent caster lets through the share of the light that the alpha of a blended surface leaves uncovered.
MeshState3D::AlphaDraw CasterDrawer3D::getCasterAlphaDraw(const Material3D::Options& options, bool transmittance) noexcept {
    if (transmittance && options.alphaMode == Material3D::AlphaMode::Blend) {
        return MeshState3D::AlphaDraw::Blend;
    }

    return options.alphaMode == Material3D::AlphaMode::Hashed ? MeshState3D::AlphaDraw::Hashed : MeshState3D::AlphaDraw::Solid;
}

} // namespace haylen::graphics3d
