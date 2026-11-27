#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Mesh3D> {
    static constexpr const char* name = "haylen.Mesh3D";
    using Storage = haylen::graphics3d::Mesh3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Mesh3D` class of `haylen.graphics3d`. Its attributes come as lists of vectors and colors or as bytes of floats of 32 bits, such as data views, and its indices as lists of integers that count the vertices from 1 or as bytes of integers that count them from 0.
class Mesh3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a mesh with `newMesh(options)`.
    static int create(lua_State* L);

  private:
    // The keys of the attributes, in the order of `kSemantics`.
    static constexpr std::array<std::string_view, 6> kAttributeFields{"positions", "normals", "tangents", "uv0", "uv1", "colors"};
    static constexpr std::array<haylen::graphics3d::MeshData3D::Semantic, 6> kSemantics{haylen::graphics3d::MeshData3D::Semantic::Position, haylen::graphics3d::MeshData3D::Semantic::Normal, haylen::graphics3d::MeshData3D::Semantic::Tangent, haylen::graphics3d::MeshData3D::Semantic::Uv0, haylen::graphics3d::MeshData3D::Semantic::Uv1, haylen::graphics3d::MeshData3D::Semantic::Color};
    static constexpr std::array<std::string_view, 12> kMeshFields{"vertices", "indices", "indexType", "submeshes", "lods", "generateNormals", "generateTangents", "removeDegenerateTriangles", "dynamic", "layout", "label", "drawRange"};
    static constexpr std::array<std::string_view, 2> kUpdateFields{"vertices", "first"};
    static constexpr std::array<std::string_view, 3> kVerticesFields{"data", "stride", "attributes"};
    static constexpr std::array<std::string_view, 3> kSubmeshFields{"firstIndex", "indexCount", "material"};
    static constexpr std::array<std::string_view, 2> kLodFields{"screenSize", "submeshes"};
    static constexpr std::array<std::string_view, 2> kDrawRangeFields{"firstIndex", "indexCount"};

    // Reads the attributes and the interleaved vertices of the table at the index into the data.
    static void readVertices(lua_State* L, int index, haylen::graphics3d::MeshData3D& data);
    static void readAttribute(lua_State* L, int value, haylen::graphics3d::MeshData3D::Semantic semantic, haylen::graphics3d::MeshData3D& data);
    static void readInterleaved(lua_State* L, int value, haylen::graphics3d::MeshData3D& data);

    // Reads indices from a list that counts the vertices from 1 or from bytes of the type.
    [[nodiscard]] static std::vector<std::uint32_t> readIndices(lua_State* L, int value, gpu::Device::IndexType type);
    [[nodiscard]] static std::vector<haylen::graphics3d::MeshData3D::Submesh> readSubmeshes(lua_State* L, int value);
    [[nodiscard]] static haylen::graphics3d::Mesh3D::DrawRange readDrawRange(lua_State* L, int value);
    static void pushSubmeshes(lua_State* L, std::span<const haylen::graphics3d::MeshData3D::Submesh> submeshes);

    static int getAttributes(lua_State* L);
    static int getSubmeshes(lua_State* L);
    static int getLods(lua_State* L);
    static int getDrawRange(lua_State* L);
    static int setDrawRange(lua_State* L);
    static int updateVertices(lua_State* L);
    static int updateIndices(lua_State* L);
};

} // namespace haylen::lua::graphics3d
