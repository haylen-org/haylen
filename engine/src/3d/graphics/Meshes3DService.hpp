#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "core/PendingCallbacks.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Meshes3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// The provider of `haylen.graphics3d.Meshes3D`, which keeps the meshes of plugins by their handles until they are released or their owners end.
class Meshes3DService final : public Meshes3DProvider {
  public:
    // Takes the engine, whose device makes the meshes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every mesh and of every merge that runs, whose callback nothing invokes any more, once the plugin stops, before its renderer stops.
    void stop();

    // Returns the mesh of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const Mesh3D& get(HaylenHandle mesh) const;

    // Hands a mesh out under a handle of its own.
    [[nodiscard]] HaylenHandle add(const Mesh3D& mesh, HaylenOwner owner);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Meshes3DClient::Options& options) override;
    void updateVertices(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) override;
    void updateIndices(HaylenHandle mesh, std::uint32_t firstIndex, gpu::IndexType indexType, std::span<const std::byte> indices) override;
    void setDrawRange(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount) override;
    void clearDrawRange(HaylenHandle mesh) override;
    void setBounds(HaylenHandle mesh, math::Box3D bounds) override;
    [[nodiscard]] Meshes3DClient::Description describe(HaylenHandle mesh) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle mesh) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle mesh) override;
    void merge(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged) override;

  private:
    // The data of a mesh that a merge places, which stays as it is while the worker reads it.
    struct MergePart {
        std::shared_ptr<const Mesh3D::KeptData> kept;
        math::Mat4 transform{};
        std::vector<std::uint32_t> slots;
    };

    // A merge on its way from the frame thread to a worker and back: its parts, its steps, where those without a value stay out, and how it makes the mesh, then the merged data, the normals of its contours and how far its simplification moved the surface.
    struct Merge {
        std::vector<MergePart> parts;
        std::optional<MeshTools3D::WeldOptions> weld;
        std::optional<MeshTools3D::SimplifyOptions> simplify;
        std::optional<MeshTools3D::LodOptions> levels;
        Mesh3D::Options made;
        std::string label;
        bool contours = false;
        MeshData3D data;
        std::vector<math::Vec3> contourNormals;
        float error = 0.0F;
    };

    [[nodiscard]] MergePart readPart(const Meshes3DClient::MergePart& part, std::size_t place) const;
    [[nodiscard]] static std::shared_ptr<Merge> readMerge(const Meshes3DClient::MergeOptions& options);

    void beginMerge(HaylenHandle waiting, std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner);

    // Runs the steps of a merge on a worker.
    static void run(Merge& merge);
    void finish(HaylenHandle callback, HaylenOwner owner, const core::Result<std::shared_ptr<Merge>>& result);

    // The mesh of a handle for a change, which every handle of the mesh shows.
    [[nodiscard]] Mesh3D& change(HaylenHandle mesh) const;

    static void readAttributes(MeshData3D& data, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes);
    static void readAttribute(MeshData3D& data, std::uint32_t vertexCount, const Meshes3DClient::Attribute& attribute);
    static void readIndices(MeshData3D& data, gpu::IndexType indexType, std::span<const std::byte> indices);
    static void readSubmeshes(MeshData3D& data, const Meshes3DClient::Options& options);
    static void readMorphTargets(MeshData3D& data, const Meshes3DClient::Options& options);

    core::Engine* engine = nullptr;

    // Each mesh stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<Mesh3D>> meshes{[](const std::shared_ptr<Mesh3D>&) {}};
    core::PendingCallbacks merges;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
