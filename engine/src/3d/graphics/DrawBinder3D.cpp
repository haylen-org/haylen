#include "3d/graphics/DrawBinder3D.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Deformations3D.hpp"
#include "3d/graphics/InstanceAttributes3D.hpp"
#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/MaterialBlocks3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

int DrawBinder3D::bindMesh(gpu::Device::Bindings& bindings, const Mesh3D& mesh, const Material3D& material, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, bool joins) const {
    const std::span<const graphics::Buffer> vertexBuffers = mesh.getVertexBuffers();
    for (std::size_t index = 0; index < vertexBuffers.size(); ++index) {
        bindings.vertexBuffers[index] = vertexBuffers[index].getGpuBuffer();
    }

    bindings.indexBuffer = mesh.getIndexBuffer().getGpuBuffer();
    if (const gpu::Device::Image image = mesh.getDeformationImage(); image.isValid()) {
        bindings.textures[Deformations3D::kWorldSlot] = buffer.deformations.getImage();
        bindings.textures[Deformations3D::kMeshSlot] = image;
    }

    // A world without attributes binds the white texture for the shaders that declare the image, whose instances count none, so they read none of its texels.
    const gpu::Device::Image attributes = buffer.attributes.getImage();
    bindings.textures[InstanceAttributes3D::kSlot] = attributes.isValid() ? attributes : shared.device.getWhiteTexture().getResource()->getImage();
    bindings.samplers[Deformations3D::kSamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    std::size_t records = vertexBuffers.size();
    if (draw.part == DrawItem3D::Part::Contour && mesh.getContourNormals().isValid()) {
        bindings.vertexBuffers[records] = mesh.getContourNormals().getGpuBuffer();
        ++records;
    }

    if (material.readsBarycentrics()) {
        if (!mesh.getBarycentrics().isValid()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the barycentric coordinates of its mesh, which the mesh lacks. Give them to the data of the mesh with \"meshTools.addBarycentrics\", or load its model with the option \"barycentrics\".", material.getOptions().shader.getName()));
        }

        bindings.vertexBuffers[records] = mesh.getBarycentrics().getGpuBuffer();
        ++records;
    }

    if (draw.part == DrawItem3D::Part::CapFace || draw.part == DrawItem3D::Part::CapWipe) {
        const bool modern = shared.deviceSupport.getTier() == Tier3D::Modern;
        if (modern) {
            bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = stream.caps.buffer.getGpuBuffer();
        }

        bindings.vertexBuffers[records] = (modern ? worldRecords.getInstanceIndices() : stream.caps.buffer).getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.cap * (modern ? RecordStream3D::kInstanceIndexSize : Renderer3D::kInstanceRecordSize));
        return 1;
    }

    if (draw.shells > 0) {
        bindShells(bindings, records, buffer, stream, draw, instances);
        return static_cast<int>(DrawItem3D::getDrawnCopies(draw, instances) * draw.shells);
    }

    // A draw whose copies the GPU culls reads the places that its task keeps, whose count the arguments of the task hold.
    if (joins && draw.culling > 0) {
        const std::uint32_t task = draw.culling - 1;
        bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = stream.culling.getTasks()[task].records;
        bindings.vertexBuffers[records] = stream.culling.getKept().getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(stream.culling.getTarget(task) * RecordStream3D::kInstanceIndexSize);
        return static_cast<int>(DrawItem3D::getCullingCopies(draw, instances));
    }

    // The joined draws of a pool find their instances from the first instance of their arguments, which count from the start of the stream.
    if (joins && draw.joined > 0) {
        bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexBuffers[records] = stream.buffer.getGpuBuffer();
        return 0;
    }

    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        return bindInstanceIndices(bindings, records, buffer, stream, draw, instances);
    }

    if (draw.copies > 1) {
        bindings.vertexBuffers[records] = stream.buffer.getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.first * Renderer3D::kInstanceRecordSize);
        return static_cast<int>(draw.copies);
    }

    if (!instances.batches[draw.place].batched) {
        bindings.vertexBuffers[records] = buffer.buffer.getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.place * Renderer3D::kInstanceRecordSize);
        return 1;
    }

    bindings.vertexBuffers[records] = (draw.range.listed ? stream.buffer : buffer.batches[draw.place].buffer).getGpuBuffer();
    bindings.vertexOffsets[records] = static_cast<int>(DrawItem3D::getFirstCopy(draw, instances) * Renderer3D::kInstanceRecordSize);
    return static_cast<int>(DrawItem3D::getDrawnCopies(draw, instances));
}

// The first of the joined draws of a pool draws all of them through their arguments. Returns the instances that the draw hands the GPU, which may cull some of them itself.
std::size_t DrawBinder3D::drawRange(const RecordStream3D& stream, const DrawItem3D& draw, const DrawItem3D::IndexRange& range, int copies, bool joins) {
    gpu::Device& gpu = shared.device.getGpu();
    if (joins && draw.culling == 0 && draw.joined > 0) {
        gpu.drawIndirect({.arguments = stream.argumentsBuffer.getGpuBuffer(), .offset = draw.arguments * sizeof(RecordStream3D::DrawArguments), .count = static_cast<int>(draw.joined)});
        std::size_t instances = 0;
        std::size_t triangles = 0;
        for (const RecordStream3D::DrawArguments& member : std::span(stream.arguments).subspan(draw.arguments, draw.joined)) {
            instances += member.instanceCount;
            triangles += std::size_t{member.instanceCount} * (member.indexCount / 3);
        }

        countDraw(triangles);
        return instances;
    }

    if (joins && draw.culling > 0) {
        gpu.drawIndirect(stream.culling.getDraw(draw.culling - 1));
    } else {
        drawIndices(range, copies, joins);
    }

    const auto instances = static_cast<std::size_t>(copies);
    countDraw(instances * (range.count / 3));
    return instances;
}

// The GPU counts the indices of one copy of a mesh that a compute program writes, in a pass of one view as every indirect draw. A draw of several copies takes every index, whose triangles past the count cover nothing.
void DrawBinder3D::drawIndices(const DrawItem3D::IndexRange& range, int copies, bool oneView) const {
    gpu::Device& gpu = shared.device.getGpu();
    if (oneView && copies == 1 && range.arguments.isValid()) {
        gpu.drawIndirect({.arguments = range.arguments});
    } else {
        gpu.draw(static_cast<int>(range.first), static_cast<int>(range.count), copies);
    }
}

bool DrawBinder3D::drawsInCell(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t cell = view.cells->findCell(instances.slots[place]);
    return cell != ViewCells3D::kNone && view.cells->hasChanged(cell) && !instances.splats[place];
}

// Nothing of an instance reaches a cell next to its own, whatever pose it takes.
void DrawBinder3D::scissorCell(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) {
    const math::Rect2D& area = view.cells->getArea(view.cells->findCell(instances.slots[draw.place]));
    shared.device.getGpu().applyScissor({area.x - view.area.x, area.y - view.area.y, area.width, area.height});
}

void DrawBinder3D::countDraw(std::size_t triangles) noexcept {
    ++shared.stats.drawCalls;
    shared.stats.triangles += triangles;
}

// On the modern tier a draw reads the records of its world, or of its batch, from their storage buffer, by the indices of the stream of its runs, or by the indices from 0 up at the place of a single instance or at the start of a batch.
int DrawBinder3D::bindInstanceIndices(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances) const {
    if (draw.copies > 1) {
        bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexBuffers[slot] = stream.buffer.getGpuBuffer();
        bindings.vertexOffsets[slot] = static_cast<int>(draw.first * RecordStream3D::kInstanceIndexSize);
        return static_cast<int>(draw.copies);
    }

    bindings.vertexBuffers[slot] = worldRecords.getInstanceIndices().getGpuBuffer();
    if (!instances.batches[draw.place].batched) {
        bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexOffsets[slot] = static_cast<int>(draw.place * RecordStream3D::kInstanceIndexSize);
        return 1;
    }

    bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = buffer.batches[draw.place].buffer.getGpuBuffer();
    if (draw.range.listed) {
        bindings.vertexBuffers[slot] = stream.buffer.getGpuBuffer();
    }

    bindings.vertexOffsets[slot] = static_cast<int>(DrawItem3D::getFirstCopy(draw, instances) * RecordStream3D::kInstanceIndexSize);
    return static_cast<int>(DrawItem3D::getDrawnCopies(draw, instances));
}

// The shells of a draw read the entries of its stream on the modern tier, whose records lie in the storage buffer of its world or of its batch, and the records of the shells themselves on the portable one.
void DrawBinder3D::bindShells(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances) const {
    bindings.vertexBuffers[slot] = stream.shells.buffer.getGpuBuffer();
    if (shared.deviceSupport.getTier() != Tier3D::Modern) {
        bindings.vertexOffsets[slot] = static_cast<int>(draw.firstShell * sizeof(RecordStream3D::ShellRecord));
        return;
    }

    const bool batched = instances.batches[draw.place].batched;
    bindings.storageBuffers[SurfaceSlots3D::kInstanceRecordsStorage] = (batched ? buffer.batches[draw.place].buffer : buffer.buffer).getGpuBuffer();
    bindings.vertexOffsets[slot] = static_cast<int>(draw.firstShell * RecordStream3D::kInstanceIndexSize);
}

// The draw block and the blocks of the material go to the slots that the program of the pipeline declares, the blocks of a surface shader of its own in the order of the blocks of the shader, which the bytes of the material follow. The draw block takes the rows of the matrix of the pass that give the w of a point and its depth in the framebuffer, which a device whose clip space runs from -1 to 1 takes to the range from 0 to 1 of the framebuffer, and the eye of the pass, the point that the matrix takes to a w of 0 in the middle of the clip space, which for a pass of parallel rays lies at infinity along the direction in which its depth grows away from it, with the position of each eye of a pass of two views, and the eyes that the cameras of the views of the pass see for. The cutoff of a material that is not masked is 0, so the programs that cut every material by its alpha cut it nowhere.
void DrawBinder3D::applyMaterial(gpu::Device::Pipeline pipeline, const Material3D& material, MeshState3D::AlphaDraw alpha, float noise, const ViewState3D& view, const std::array<float, 16>& viewProjection, const ClipPlanes3D& clip, const std::array<float, 4>& outline, const AppliedState3D::Receiver& receiver, const std::optional<std::array<float, 4>>& ray, std::int8_t fade) {
    gpu::Device& gpu = shared.device.getGpu();
    const Material3D::Options& options = material.getOptions();
    const auto declared = programBlocks.find(pipeline.id);
    const ProgramBlocks blocks = declared != programBlocks.end() ? declared->second : ProgramBlocks{};
    const auto declares = [blocks](int slot) { return (blocks.slots & (1U << static_cast<unsigned>(slot))) != 0; };
    if (declares(SurfaceSlots3D::kDrawBlock)) {
        const std::array<float, 4> clipW{viewProjection[3], viewProjection[7], viewProjection[11], viewProjection[15]};
        std::array<float, 4> clipDepth{viewProjection[2], viewProjection[6], viewProjection[10], viewProjection[14]};
        if (shared.depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne) {
            for (std::size_t column = 0; column < clipDepth.size(); ++column) {
                clipDepth[column] = (clipDepth[column] + clipW[column]) * 0.5F;
            }
        }

        const Camera3D::Eye secondEye = view.eyeLayer == 0 ? shared.views[*view.partner].camera.stereoEye : view.camera.stereoEye;

        // Only a masked surface has a cutoff, and one below every alpha keeps the whole of the others in the programs that cut. A cutoff above 1 lies so far past every alpha that the smoothed edges of a texture reach it nowhere.
        const float reached = options.alphaCutoff > 1.0F ? kHidingCutoff : options.alphaCutoff;
        const float cutoff = options.alphaMode == Material3D::AlphaMode::Mask ? reached : -1.0F;
        DrawBlock block{.settings = {cutoff, options.softDistance, static_cast<float>(alpha), noise}, .eye = view.block.eye, .time = view.block.time, .depth = view.depthNumbers, .outline = outline, .clipDepth = clipDepth, .clipW = clipW, .ray = ray ? *ray : shared.getRay(viewProjection)};
        block.eyeSides = {static_cast<float>(view.camera.stereoEye), static_cast<float>(secondEye), static_cast<float>(view.width) / static_cast<float>(view.lightWidth), ViewState3D::getFogKind(options)};
        const bool blends = options.alphaMode == Material3D::AlphaMode::Blend;
        const bool premultiplied = blends && options.blend == Material3D::Blend::Premultiplied;
        const bool adds = blends && options.blend == Material3D::Blend::Additive;
        block.material = {premultiplied ? 1.0F : 0.0F, options.flatShading ? 1.0F : 0.0F, options.dither ? 1.0F : 0.0F, adds ? 1.0F : 0.0F};
        block.receiver = {static_cast<float>(receiver.layers & 0xFFFFU), static_cast<float>(receiver.layers >> 16U), static_cast<float>(fade) / static_cast<float>(LodLevels3D::kSteps), receiver.shadows ? 1.0F : 0.0F};
        block.origin = {view.patternStart.x, view.patternStart.y, view.patternStart.z, 0.0F};
        block.facing = {view.block.depthRow[0], view.block.depthRow[1], view.block.depthRow[2], view.block.pixels[3]};
        if (view.eyeLayer == 0) {
            block.eyes = view.stereoBlock.eye;
        }

        const std::span<const math::Plane3D> planes = clip.getPlanes();
        for (std::size_t index = 0; index < planes.size(); ++index) {
            block.clipPlanes[index] = {planes[index].normal.x, planes[index].normal.y, planes[index].normal.z, planes[index].distance};
        }

        block.clipSets = {static_cast<float>(planes.size()), static_cast<float>(clip.getSetEnds()), 0.0F, 0.0F};
        gpu.applyUniforms(SurfaceSlots3D::kDrawBlock, std::as_bytes(std::span(&block, 1)).first(blocks.drawSize));
    }

    if (!material.hasShader()) {
        if (declares(SurfaceSlots3D::kMaterialBlock)) {
            const MaterialBlocks3D::Surface block = MaterialBlocks3D::makeSurface(options, static_cast<float>(alpha), noise);
            gpu.applyUniforms(SurfaceSlots3D::kMaterialBlock, std::as_bytes(std::span(&block, 1)));
        }

        if (declares(SurfaceSlots3D::kExtensionsBlock)) {
            const MaterialBlocks3D::Extensions block = MaterialBlocks3D::makeExtensions(options);
            gpu.applyUniforms(SurfaceSlots3D::kExtensionsBlock, std::as_bytes(std::span(&block, 1)));
        }

        return;
    }

    const std::span<const std::byte> bytes = material.getUniformBytes();
    const std::vector<graphics::Shader::Block>& surfaceBlocks = options.shader.getBlocks();
    std::size_t offset = 0;
    for (std::size_t index = 0; index < surfaceBlocks.size(); ++index) {
        const graphics::Shader::Block& block = surfaceBlocks[index];
        if (declares(block.slot)) {
            const std::optional<Parameters3D::Place> place = Parameters3D::findPlace(block);
            gpu.applyUniforms(block.slot, place ? packParameters(options.shader, index, place->ofView ? &view : nullptr, view.impostor.has_value()) : bytes.subspan(offset, block.size));
        }

        offset += block.size;
    }
}

// A block of parameters packs once in a frame for the scene, for the scene without its wind or for a view, whatever the draws that read it.
std::span<const std::byte> DrawBinder3D::packParameters(const graphics::Shader& shader, std::size_t block, const ViewState3D* view, bool still) {
    const std::size_t size = shader.getBlocks()[block].size;
    // clang-format off
    const auto found = std::ranges::find_if(packedParameters, [&](const PackedParameters& packed) {
        return packed.shader == shader && packed.version == shader.getVersion() && packed.block == block && packed.view == view && packed.still == still;
    });
    // clang-format on
    if (found != packedParameters.end()) {
        return std::span<const std::byte>(parameterBytes).subspan(found->offset, size);
    }

    const std::size_t offset = parameterBytes.size();
    parameterBytes.resize(offset + size);
    const std::span<std::byte> bytes = std::span<std::byte>(parameterBytes).subspan(offset, size);
    (view != nullptr ? view->camera.parameters : still ? shared.stillParameters : shared.parameters).pack(shader, block, bytes);
    packedParameters.push_back({.shader = shader, .version = shader.getVersion(), .block = block, .view = view, .still = still, .offset = offset});
    return bytes;
}

void DrawBinder3D::forgetParameters() noexcept {
    packedParameters.clear();
    parameterBytes.clear();
}

// A texture past the slots with a sampler of their own, which only surfaces of the engine declare, reads through a sampler of the view.
void DrawBinder3D::bindMaterialTextures(gpu::Device::Bindings& bindings, const Material3D& material) const {
    const graphics::Shader& shader = material.getOptions().shader;
    for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
        const graphics::Texture texture = material.getTextureAt(slot.slot);
        const graphics::Texture& bound = texture.isValid() ? texture : shared.device.getWhiteTexture(slot.type);
        const auto place = static_cast<std::size_t>(slot.slot);
        if (place < bindings.samplers.size()) {
            bindTexture(bindings, place, bound);
        } else {
            bindings.textures[place] = bound.getResource()->getImage();
        }
    }
}

// The pipelines of a surface shader live with it, and the renderer keeps the blocks that the program of each one declares.
gpu::Device::Pipeline DrawBinder3D::keepPipeline(const graphics::Shader& shader, std::uint64_t key, const graphics::Shader::Program& program, graphics::GpuObject<gpu::Device::Pipeline> made) {
    ProgramBlocks blocks{.drawSize = program.blockSizes[SurfaceSlots3D::kDrawBlock]};
    for (const int slot : program.blocks) {
        blocks.slots |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(slot));
    }

    programBlocks[made.get().id] = blocks;
    return shader.keepPipeline(key, std::move(made));
}

// The maps of the material read their texture array through a sampler that repeats, and a material without maps reads the white texture array.
void DrawBinder3D::bindMaps(gpu::Device::Bindings& bindings, const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    const graphics::Texture& mapTexture = options.mapTexture.isValid() ? options.mapTexture : shared.device.getWhiteTexture(gpu::Device::TextureType::Array);
    graphics::Texture::Options sampling = mapTexture.getOptions();
    sampling.setWrap(graphics::Texture::Wrap::Repeat);
    bindings.textures[SurfaceSlots3D::kMapTextureSlot] = mapTexture.getResource()->getImage();
    bindings.samplers[SurfaceSlots3D::kMapSamplerSlot] = shared.device.getSampler(sampling);
    if (material.isDisplaced()) {
        bindings.textures[SurfaceSlots3D::kDisplacementSlot] = mapTexture.getResource()->getImage();
        bindings.samplers[Deformations3D::kSamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }
}

// What reads texture coordinates needs a mesh that has them: stochastic tiling along them, the maps and the flakes, and a texture or a map that reads the second ones, since a mesh without them gives the first ones in their place. The textures of a projection read none.
void DrawBinder3D::checkCoordinates(const Mesh3D& mesh, const Material3D& material) {
    if (material.hasShader()) {
        return;
    }

    const Material3D::Options& options = material.getOptions();
    const bool projects = options.projection != Material3D::Projection::Uv;
    if (!mesh.has(MeshData3D::Semantic::Uv0)) {
        if (options.stochasticTiling && !projects) {
            throw std::invalid_argument("A material that tiles its textures at random along their texture coordinates draws on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or project the textures of the material along the world or the mesh with its \"projection\".");
        }

        if (projects && (Material3D::isSimple(options.model) || Material3D::isDisplay(options))) {
            throw std::invalid_argument(std::format("A material of the model \"{}\" projects its textures on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or the material the model \"lit\" or \"unlit\".", core::EnumNames<Material3D::Model>::name(options.model)));
        }

        if (options.model == Material3D::Model::Hair) {
            throw std::invalid_argument("The strands of a material of the model \"hair\" run along the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates.");
        }

        if (options.mapTexture.isValid() || options.flakes > 0.0F) {
            throw std::invalid_argument("The maps and the flakes of a material read the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates, or leave the map texture and the flakes out of the material.");
        }

        return;
    }

    const bool plain = Material3D::isSimple(options.model) || Material3D::isDisplay(options);
    if (plain && material.hasExtensions() && !mesh.has(MeshData3D::Semantic::Normal)) {
        throw std::invalid_argument(std::format("A material of the model \"{}\" reads its maps, its projection, its stochastic tiling and its normals in the space of the mesh on a mesh with normals, which the mesh it draws lacks. Give the mesh normals, or the material the model \"lit\" or \"unlit\".", core::EnumNames<Material3D::Model>::name(options.model)));
    }

    if (material.isDisplaced() && !mesh.has(MeshData3D::Semantic::Normal)) {
        throw std::invalid_argument("The displacement map of a material moves the vertices of the mesh it draws along their normals, which the mesh lacks. Give the mesh normals, or leave the displacement map out of the material.");
    }

    if (mesh.has(MeshData3D::Semantic::Uv1) || !Material3D::readsSecondCoordinates(options)) {
        return;
    }

    throw std::invalid_argument("A texture or a map of a material reads the second texture coordinates, which the mesh it draws lacks. Give the mesh second texture coordinates, or set the \"texCoord\" of its transform to 0.");
}

// A material without the texture of a slot reads the white texture of the device there.
void DrawBinder3D::bindTexture(gpu::Device::Bindings& bindings, std::size_t slot, const graphics::Texture& texture) const {
    const graphics::Texture& bound = texture.isValid() ? texture : shared.device.getWhiteTexture();
    bindings.textures[slot] = bound.getResource()->getImage();
    bindings.samplers[slot] = shared.device.getSampler(bound.getOptions());
}

// Every program that knows the fog declares the block of the lights and, on the modern tier, the cells of its grid.
void DrawBinder3D::bindLights(gpu::Device::Bindings& bindings, const ViewState3D& view, const graphics::Buffer& lights) const {
    bindings.uniformBuffers[SurfaceSlots3D::kLightsBlock] = {.buffer = lights.getGpuBuffer()};
    bindings.storageBuffers[SurfaceSlots3D::kFogStorage] = getFogCells(view);
}

gpu::Device::Buffer DrawBinder3D::getFogCells(const ViewState3D& view) const noexcept {
    return view.gathersFog ? view.fogGrid.getCells() : shared.noFogCells.getGpuBuffer();
}

// The transmissive surfaces of a view read the turn and the row of its camera, or of each eye in a pass of two views, and the size of the copy of its light.
void DrawBinder3D::applyTransmissionBlock(const ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    const std::array<float, 4> pixels{static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, static_cast<float>(view.copyLevels)};
    if (view.eyeLayer == 0) {
        const ViewState3D& second = shared.views[*view.partner];
        const StereoTransmissionBlock block{.viewProjection = {view.viewProjection.values, second.viewProjection.values}, .depthRow = {view.block.depthRow, second.block.depthRow}, .pixels = pixels};
        gpu.applyUniforms(SurfaceSlots3D::kTransmissionBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const TransmissionBlock block{.viewProjection = view.viewProjection.values, .depthRow = view.block.depthRow, .pixels = pixels};
    gpu.applyUniforms(SurfaceSlots3D::kTransmissionBlock, std::as_bytes(std::span(&block, 1)));
}

} // namespace haylen::graphics3d
