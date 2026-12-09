#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Box.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// Shared handle to a mesh on the GPU: the vertex buffers of the attributes that the programs of the renderer read, the index buffer, the submeshes and levels of detail and the bounds of its vertices. An immutable mesh keeps what it was made with, and a dynamic one takes new vertices and indices for ranges of them. The skin and the morph targets of the data stay on the CPU. The buffers go back to the GPU device after the last handle goes away.
class Mesh3D final {
  public:
    // How the vertex buffers hold the attributes: all of them interleaved in one buffer, or the positions in a buffer of their own and the other attributes interleaved in a second one, which a pass that reads only positions, such as a pass of depth or shadows, reads alone.
    enum class Layout : std::uint8_t {
        Interleaved,
        SeparatePositions,
    };

    // A pickable mesh keeps its positions, normals, first texture coordinates and indices on the CPU with a tree of the triangles of its first level, which picking casts rays against, and a dynamic one builds the tree again at the first pick after an update.
    struct Options {
        bool dynamic = false;
        bool pickable = false;
        Layout layout = Layout::Interleaved;

        // The size of the indices on the GPU, 16 bits when every vertex fits in them and 32 bits otherwise when the options name none.
        std::optional<gpu::Device::IndexType> indexType{};
        std::string_view label{};
    };

    // Where an attribute lies in the vertex buffers, in the format the programs read.
    struct Attribute {
        MeshData3D::Semantic semantic = MeshData3D::Semantic::Position;
        int buffer = 0;
        int offset = 0;
        gpu::Device::VertexFormat format = gpu::Device::VertexFormat::Float3;
    };

    // The indices that a draw of the mesh takes, of every submesh, in place of all of them.
    struct DrawRange {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
    };

    // Where a ray meets a pickable mesh: the submesh and the triangle of the indices, the point, the normal of the face that the ray hits, which faces the ray, the normal of the vertices there and the first texture coordinates there, both 0 for a mesh without them, whether the ray hits the front, and the distance along the ray.
    struct Hit {
        std::uint32_t submesh = 0;
        std::uint32_t triangle = 0;
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 smoothNormal{};
        math::Vec2 uv{};
        bool front = true;
        float distance = 0.0F;
    };

    // The attributes that reach the GPU, in the order of the buffers.
    static constexpr std::array<MeshData3D::Semantic, 6> kAttributes{MeshData3D::Semantic::Position, MeshData3D::Semantic::Normal, MeshData3D::Semantic::Tangent, MeshData3D::Semantic::Uv0, MeshData3D::Semantic::Uv1, MeshData3D::Semantic::Color};

    Mesh3D() = default;

    // Validates the data and makes its buffers on the device, with the bounds of the data. Throws `std::invalid_argument` as `MeshData3D::validate` does, and for indices of 16 bits with more vertices than they reach.
    [[nodiscard]] static Mesh3D create(graphics::Device& device, const MeshData3D& data, const Options& options);
    [[nodiscard]] static Mesh3D create(graphics::Device& device, const MeshData3D& data);

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }
    [[nodiscard]] bool isDynamic() const noexcept;
    [[nodiscard]] bool isPickable() const noexcept;

    // Casts the ray, in the space of the mesh, against the triangles of its first level, and returns the nearest hit. Throws `std::logic_error` for a mesh that is not pickable.
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray) const;

    // A number that no other mesh of the process takes, which sorts the draws of one mesh together.
    [[nodiscard]] std::uint32_t getId() const noexcept;

    // Grows with every change of the vertices, the indices or the draw range.
    [[nodiscard]] std::uint32_t getVersion() const noexcept;
    [[nodiscard]] Layout getLayout() const noexcept;
    [[nodiscard]] std::uint32_t getVertexCount() const noexcept;
    [[nodiscard]] std::uint32_t getIndexCount() const noexcept;
    [[nodiscard]] gpu::Device::IndexType getIndexType() const noexcept;
    [[nodiscard]] bool has(MeshData3D::Semantic semantic) const noexcept;
    [[nodiscard]] std::span<const Attribute> getAttributes() const noexcept;

    // The vertex buffers with the bytes from one vertex to the next in each, and the index buffer.
    [[nodiscard]] std::span<const graphics::Buffer> getVertexBuffers() const noexcept;
    [[nodiscard]] std::span<const int> getStrides() const noexcept;
    [[nodiscard]] const graphics::Buffer& getIndexBuffer() const noexcept;

    [[nodiscard]] std::span<const MeshData3D::Submesh> getSubmeshes() const noexcept;
    [[nodiscard]] std::span<const MeshData3D::Lod> getLods() const noexcept;

    // The submeshes of a level of detail, 0 for the first and the levels after it in the order of `getLods`, or the last level for a level past it.
    [[nodiscard]] std::span<const MeshData3D::Submesh> getSubmeshes(std::size_t level) const noexcept;
    [[nodiscard]] const math::Box& getBox() const noexcept;
    [[nodiscard]] const math::Sphere& getSphere() const noexcept;

    // Gives the bounds of the vertices, such as after an update moved them out of the bounds the mesh was made with.
    void setBounds(const math::Box& box);

    [[nodiscard]] const std::optional<DrawRange>& getDrawRange() const noexcept;

    // Throws `std::invalid_argument` for a range past the indices or of triangles that are not whole.
    void setDrawRange(const std::optional<DrawRange>& value);

    // Writes the attributes of the vertices of the data from the vertex at `firstVertex`, before the passes of the frame. The data holds the attributes of the mesh, for as many vertices as its positions. Throws `std::logic_error` for a mesh that is not dynamic and `std::invalid_argument` for data with other attributes, values that are not finite or vertices past the end of the mesh.
    void updateVertices(graphics::Device& device, const MeshData3D& data, std::uint32_t firstVertex);

    // Writes indices from the index at `firstIndex`, before the passes of the frame. Throws `std::logic_error` for a mesh that is not dynamic and `std::invalid_argument` for indices past the end of the mesh or that name a vertex past its last one.
    void updateIndices(graphics::Device& device, std::span<const std::uint32_t> values, std::uint32_t firstIndex);

    [[nodiscard]] bool operator==(const Mesh3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;
    struct Picking;

    explicit Mesh3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    [[nodiscard]] static std::size_t getGpuSize(MeshData3D::Semantic semantic) noexcept;
    [[nodiscard]] static gpu::Device::VertexFormat getFormat(MeshData3D::Semantic semantic) noexcept;

    // Writes the values of the attributes of every vertex of the data into the bytes of each vertex buffer, laid out as the mesh lays them.
    void packVertices(const MeshData3D& data, std::span<std::vector<std::byte>> buffers) const;
    [[nodiscard]] std::vector<std::byte> packIndices(std::span<const std::uint32_t> values) const;
    static void writeValue(const MeshData3D& data, MeshData3D::Semantic semantic, std::size_t vertex, std::byte* target);
    void checkUpdate(const char* what) const;
    void buildPicking() const;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Mesh3D::Layout> {
    using Value = haylen::graphics3d::Mesh3D::Layout;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"interleaved", Value::Interleaved}, {"separatePositions", Value::SeparatePositions}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
