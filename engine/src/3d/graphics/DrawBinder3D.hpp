#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// Binds the mesh, the material with its parameters and the light of a draw to a pass, and issues it.
class DrawBinder3D final {
  public:
    DrawBinder3D(RendererState3D& state, const WorldRecords3D& records) noexcept : shared(state), worldRecords(records) {}

    // Binds the vertex and index buffers of the mesh, the records that the draw draws, those of its run of instances in the stream of the view, of its instance in the stream of its world or of the copies of its batch, and the deformation images of a skinned or morphed mesh, and returns how many copies the draw draws.
    [[nodiscard]] int bindMesh(gpu::Device::Bindings& bindings, const Mesh3D& mesh, const Material3D& material, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, bool joins = false) const;
    std::size_t drawRange(const RecordStream3D& stream, const DrawItem3D& draw, const DrawItem3D::IndexRange& range, int copies, bool joins);
    void drawIndices(const DrawItem3D::IndexRange& range, int copies, bool oneView) const;
    void countDraw(std::size_t triangles) noexcept;

    // Whether a view of cells draws an instance now, which has a cell that changed and is no cloud of splats, whose layer covers the whole view, and the scissor of the cell of a draw. A view without cells calls neither.
    [[nodiscard]] static bool drawsInCell(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    void scissorCell(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw);

    // Applies the draw block and the material blocks that the program of the pipeline declares: the block of the standard surface, or the blocks that a material of a surface shader holds. A pass whose matrix has no inverse names its eye in `ray`.
    void applyMaterial(gpu::Device::Pipeline pipeline, const Material3D& material, MeshState3D::AlphaDraw alpha, float noise, const ViewState3D& view, const std::array<float, 16>& viewProjection, const ClipPlanes3D& clip, const std::array<float, 4>& outline = {}, const AppliedState3D::Receiver& receiver = {AppliedState3D::kEveryLayer, true}, const std::optional<std::array<float, 4>>& ray = std::nullopt, std::int8_t fade = 0);
    void forgetParameters() noexcept;

    // Binds the textures that the surface shader of a material declares, each with its sampler at its slot, and the white texture for a flat texture that the material lacks.
    void bindMaterialTextures(gpu::Device::Bindings& bindings, const Material3D& material) const;
    gpu::Device::Pipeline keepPipeline(const graphics::Shader& shader, std::uint64_t key, const graphics::Shader::Program& program, graphics::GpuObject<gpu::Device::Pipeline> made);
    static void checkCoordinates(const Mesh3D& mesh, const Material3D& material);
    void bindTexture(gpu::Device::Bindings& bindings, std::size_t slot, const graphics::Texture& texture) const;
    void bindMaps(gpu::Device::Bindings& bindings, const Material3D& material) const;
    void bindLights(gpu::Device::Bindings& bindings, const ViewState3D& view, const graphics::Buffer& lights) const;
    [[nodiscard]] gpu::Device::Buffer getFogCells(const ViewState3D& view) const noexcept;
    void applyTransmissionBlock(const ViewState3D& view);

  private:
    // A block of a surface shader that reads parameters, packed once in a frame: the shader with its version, the place of the block in it, the view whose camera gives the parameters, or none for those of the scene, whether those of the scene leave out its wind, and where its bytes start.
    struct PackedParameters {
        graphics::Shader shader;
        std::uint32_t version = 0;
        std::size_t block = 0;
        const ViewState3D* view = nullptr;
        bool still = false;
        std::size_t offset = 0;
    };

    // The slots of the uniform blocks that a program declares, one bit for each, and the bytes of its block of the draw.
    struct ProgramBlocks {
        std::uint8_t slots = 0;
        std::uint32_t drawSize = 0;
    };

    // The block of the transmission of the mesh program: the turn of the world into the clip space of the view, the row that gives the depth of a point along its camera, and the size of the view in pixels with the count of the mip levels of the copy of its light in its fourth number.
    struct TransmissionBlock {
        std::array<float, 16> viewProjection{};
        std::array<float, 4> depthRow{};
        std::array<float, 4> pixels{};
    };

    // The block of the transmission in a pass of two views, with the turn and the row of each eye.
    struct StereoTransmissionBlock {
        std::array<std::array<float, 16>, 2> viewProjection{};
        std::array<std::array<float, 4>, 2> depthRow{};
        std::array<float, 4> pixels{};
    };

    // The block of a draw of the surface program, laid out under the std140 rules: the alpha cutoff of the material, its soft distance, how the surface draws its alpha and the turn of the noise of hashed alpha, the position of the camera and the time of the world, the numbers that turn a depth of the view into a distance along its camera, in the mask of outlines the style of the outline with the share of its distance by which a surface may lie in front of it without hiding it, for a surface shader that writes its depth the rows of the matrix from the world to clip space of the pass that give the depth of the framebuffer and the w of a point, the eye of the pass with 1, or with 0 the direction that a pass of parallel rays looks along, the positions and sides of the eyes, whether the light of the material is already premultiplied, whether it shades flat, whether it dithers and whether its blend adds, and the lower and the upper 16 of the layers by which the instance takes decals, the share of the points that a changing level of detail draws, whether the instance takes the shadows of the lights, where the patterns along the world start, and the direction that the camera of the view looks along with 1 for parallel rays.
    struct DrawBlock {
        std::array<float, 4> settings{};
        std::array<float, 3> eye{};
        float time = 0.0F;
        std::array<float, 4> depth{};
        std::array<float, 4> outline{};
        std::array<float, 4> clipDepth{};
        std::array<float, 4> clipW{};
        std::array<float, 4> ray{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> eyes{};
        std::array<float, 4> eyeSides{};
        std::array<float, 4> material{};
        std::array<float, 4> receiver{};
        std::array<float, 4> origin{};
        std::array<float, 4> facing{};

        // Only the programs that cut read the clip planes with the numbers of their sets, so the block of every other program ends before them.
        std::array<std::array<float, 4>, ClipPlanes3D::kMaxPlanes> clipPlanes{};
        std::array<float, 4> clipSets{};
    };

    // The cutoff of a masked surface that shows nowhere, past what the smoothed edges of any texture reach.
    static constexpr float kHidingCutoff = 4.0F;

    [[nodiscard]] int bindInstanceIndices(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances) const;
    [[nodiscard]] std::span<const std::byte> packParameters(const graphics::Shader& shader, std::size_t block, const ViewState3D* view, bool still);
    void bindShells(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer3D& buffer, const RecordStream3D& stream, const DrawItem3D& draw, const RenderWorld3D::Instances& instances) const;

    RendererState3D& shared;
    const WorldRecords3D& worldRecords;
    std::vector<PackedParameters> packedParameters;
    std::vector<std::byte> parameterBytes;

    // The uniform blocks that the program of each pipeline of a surface shader declares, by the pipeline, since a compiler leaves out a block that a variant never reads.
    std::unordered_map<std::uint64_t, ProgramBlocks> programBlocks;
};

} // namespace haylen::graphics3d
