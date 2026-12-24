#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Meshes3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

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

    // Lets go of every mesh once the plugin stops, before its renderer stops.
    void stop() {
        meshes.clear();
    }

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

  private:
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
};

} // namespace haylen::graphics3d
