#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/GltfMeshReader3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/StreamedResource.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::gltf {
class MeshSource3D;
}

namespace haylen::graphics3d {

// Where a streamed mesh takes its levels of detail from: the meshes of a glTF file that hold them, how their vertices are read, and what every level shares, the box around all of them, how far their morph targets reach, the size of their indices and the memory that each level takes with those below it. It never changes once it is made, so workers read through it while the frame thread plans.
class MeshStream3D final {
  public:
    // The source of the bytes, the mesh of each level from the finest on, the levels as `GltfMeshReader3D::planLevels` lays them out, whether the mesh takes the normals of its contours, the options of its barycentric coordinates, and whether the device keeps the positions of a deformed mesh in its deformation image, as `MeshDeformation3D::preskins` tells.
    struct Options {
        std::shared_ptr<const gltf::MeshSource3D> source{};
        std::vector<std::size_t> meshes{};
        GltfMeshReader3D::Levels levels{};
        bool contours = false;
        std::optional<MeshTools3D::BarycentricOptions> barycentrics{};
        bool preskins = false;
    };

    // Takes the bounds and the sizes from the accessors of the document.
    MeshStream3D(const gltf::GltfDocument3D& document, Options value);

    [[nodiscard]] const std::string& getFile() const noexcept {
        return file;
    }

    // The levels that the mesh may start at from the finest on, the last of which it always holds, so the bytes of every other start count those of the last one too. The bytes are the most that a level takes, since only its triangles tell the vertices that it draws.
    [[nodiscard]] std::span<const graphics::StreamedResource::Start> getStarts() const noexcept {
        return starts;
    }
    [[nodiscard]] const math::Box3D& getBox() const noexcept {
        return box;
    }
    [[nodiscard]] std::span<const float> getMorphReaches() const noexcept {
        return morphReaches;
    }
    [[nodiscard]] gpu::Device::IndexType getIndexType() const noexcept {
        return indexType;
    }

    // Reads the bytes of the level and of those below it, on a worker of the I/O pool, and makes the mesh of them, on one of the task pool, whose finer levels draw what the level draws.
    [[nodiscard]] gltf::GltfDocument3D read(std::size_t level) const;
    [[nodiscard]] ModelData3D::Mesh decode(gltf::GltfDocument3D& document, std::size_t level) const;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept;

  private:
    // The most vertices and indices that the parts of a level take.
    struct Counts {
        std::size_t vertices = 0;
        std::size_t indices = 0;
    };

    [[nodiscard]] Counts count(const gltf::GltfDocument3D& document, std::size_t level) const;
    [[nodiscard]] static std::size_t countCorners(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive);

    // The bytes that each vertex takes in the vertex buffers and in the deformation image.
    [[nodiscard]] std::size_t getVertexBytes(const gltf::GltfDocument3D& document) const;
    [[nodiscard]] std::size_t getDeformationBytes(const gltf::GltfDocument3D& document) const;
    void measureBounds(const gltf::GltfDocument3D& document);

    // The box of positions, or of the offsets of a morph target, that an accessor names.
    [[nodiscard]] static math::Box3D readBox(const gltf::GltfAccessor3D& accessor);

    std::string file;
    Options options;
    math::Box3D box{};
    std::vector<float> morphReaches;
    gpu::Device::IndexType indexType = gpu::Device::IndexType::Uint16;
    std::vector<graphics::StreamedResource::Start> starts;
};

} // namespace haylen::graphics3d
