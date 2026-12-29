#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Makes the pipelines that the meshes draw through: those of the surfaces in every pass of a view, and those of the casters in the maps of the shadows and in every image of depth.
class SurfacePipelines3D final {
  public:
    // The vertex inputs of the surface program, by the attributes of meshes they read, and its inputs of the records of the instances, one row of four floats each and then the one float of the directory of a deformed instance.
    static constexpr std::array<std::pair<MeshData3D::Semantic, std::string_view>, 6> kInputs{{{MeshData3D::Semantic::Position, "position"}, {MeshData3D::Semantic::Normal, "normal"}, {MeshData3D::Semantic::Tangent, "tangent"}, {MeshData3D::Semantic::Uv0, "uv0"}, {MeshData3D::Semantic::Uv1, "uv1"}, {MeshData3D::Semantic::Color, "color"}}};
    static constexpr std::array<std::string_view, 8> kInstanceInputs{"haylen_instance_row0", "haylen_instance_row1", "haylen_instance_row2", "haylen_instance_tint", "haylen_previous_row0", "haylen_previous_row1", "haylen_previous_row2", "haylen_instance_custom_data"};

    // The vertex buffers and attributes of a pipeline of a mesh: those of the mesh, and the stream of the records of the instances after them.
    struct VertexInputs {
        std::array<gpu::Device::VertexBufferLayout, gpu::Device::kMaxVertexBuffers> layouts{};
        std::array<gpu::Device::VertexAttribute, kInputs.size() + kInstanceInputs.size() + 3> attributes{};
        std::size_t bufferCount = 0;
        std::size_t attributeCount = 0;
    };

    SurfacePipelines3D(RendererState3D& state, const SurfaceVariants3D& programs, DrawBinder3D& draws) noexcept : shared(state), variants(programs), binder(draws) {}

    [[nodiscard]] VertexInputs getVertexInputs(const graphics::Shader& shader, std::string_view program, const Mesh3D& mesh, bool contourNormals = false) const;
    [[nodiscard]] gpu::Device::Pipeline getMeshPipeline(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view);

    // Starts a pipeline that a view will draw through once it is ready, in the background for a view that shows too, and tells whether it still compiles. The view goes on with what it has until then, such as the level of detail or the program of a surface before.
    [[nodiscard]] bool compilesAhead(core::FunctionRef<gpu::Device::Pipeline()> make);

    // Whether the pipeline that a mesh would draw through was made before and is ready.
    [[nodiscard]] bool isMeshPipelineReady(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view);
    // Tells the developer once which surface shader and which variant of it the driver refused, after the reason that the device logged. Nothing happens for a pipeline that still compiles.
    void reportRefusal(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, gpu::Device::Pipeline pipeline);
    [[nodiscard]] gpu::Device::Pipeline getSurfacePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view, bool prepass, bool adds, const RenderState3D& render);
    [[nodiscard]] std::uint64_t getStateKey(std::uint64_t key, const RenderState3D& render);
    [[nodiscard]] gpu::Device::DepthStencil getDepthState(const RenderState3D& render) const noexcept;
    [[nodiscard]] gpu::Device::Pipeline getCasterPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, gpu::Device::PixelFormat format, int samples, std::string_view label);

  private:
    // A pipeline of a render state that differs from the default: the key it would take with the default and the state, by which the renderer finds the key that it hands it in its place.
    struct StateKey {
        std::uint64_t key = 0;
        RenderState3D state{};

        friend bool operator==(const StateKey&, const StateKey&) = default;
    };

    struct StateKeyHash {
        [[nodiscard]] std::size_t operator()(const StateKey& entry) const noexcept;
    };

    // The pipelines of the G-buffer, of the depth prepass and of the shadow maps live with the surface shader under keys past those of the pipelines of the views.
    static constexpr std::uint64_t kSurfaceKey = 1ULL << 40U;
    static constexpr std::uint64_t kPrepassKey = 1ULL << 41U;
    static constexpr std::uint64_t kCasterKey = 1ULL << 50U;

    // The pipelines of the views and of the depth prepass that draw in the pass of the blended surfaces of a view that keeps the light they add, into its light and that light, take a bit of their own past those keys.
    static constexpr std::uint64_t kAddsKey = 1ULL << 53U;

    // The pipelines of a render state that differs from the default take keys of their own, which `getStateKey` hands out, with this bit and a count below it.
    static constexpr std::uint64_t kStateKey = 1ULL << 63U;

    // The places of the count of samples and of the depth format in the key of a caster pipeline, past its caster bits, so a caster draws into the atlas and into the depth of a render target through pipelines of their own.
    static constexpr std::uint32_t kCasterSamplesShift = 24U;
    static constexpr std::uint32_t kCasterFormatShift = 32U;

    // The input of the links of a record to the deformation, the attributes and the identity of its instance.
    static constexpr std::string_view kLinksInput = "haylen_instance_links";

    // The input of the shell of a record on the portable tier.
    static constexpr std::string_view kShellInput = "haylen_instance_shell";

    // On the modern tier the records of the instances lie in a storage buffer, and the vertex stream of the instances holds the index of the record of each, in 32 bits.
    static constexpr std::string_view kInstanceIndexInput = "haylen_instance_index";

    [[nodiscard]] std::uint64_t getMeshKey(const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view, const RenderState3D& render);
    [[nodiscard]] static RenderState3D getMeshRender(const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view);
    [[nodiscard]] static std::uint64_t foldStencilFace(const gpu::Device::StencilFace& face) noexcept;
    [[nodiscard]] static gpu::Device::Blend getBlend(const RenderState3D& render) noexcept;
    [[nodiscard]] static gpu::Device::ColorMask getWriteMask(Material3D::ColorWrite write) noexcept;

    RendererState3D& shared;
    const SurfaceVariants3D& variants;
    DrawBinder3D& binder;

    // The keys handed to the pipelines of render states that differ from the default.
    std::unordered_map<StateKey, std::uint64_t, StateKeyHash> stateKeys;

    // The pipelines whose refusal the developer heard of.
    std::unordered_set<std::uint64_t> refusals;
};

} // namespace haylen::graphics3d
