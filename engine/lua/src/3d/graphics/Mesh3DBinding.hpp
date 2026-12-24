#pragma once

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Mesh3D> {
    static constexpr const char* kName = "haylen.Mesh3D";
    using Storage = haylen::graphics3d::Mesh3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Mesh3D` class of `haylen.graphics3d`. Its attributes come as lists of vectors and colors or as bytes of floats of 32 bits, such as data views, the joints of a skin as lists of four joints counted from 0 or as bytes of integers of 16 bits, and its indices as lists of integers that count the vertices from 1 or as bytes of integers that count them from 0.
class Mesh3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a mesh with `newMesh(options)`, or with `newMesh(meshData[, options])` from the data of a `MeshData3D`.
    static int create(lua_State* L);

    // Creates a mesh with `newMeshAsync(options)` or `newMeshAsync(meshData[, options])`, whose promise resolves with the mesh once the steps of the data ran on the task pool.
    static int createAsync(lua_State* L);

    // Reads the attributes, the indices, the submeshes and the levels of detail of the table at the index, and runs the steps it asks for.
    [[nodiscard]] static haylen::graphics3d::MeshData3D readData(lua_State* L, int index, const lua::Options& fields);
    [[nodiscard]] static haylen::graphics3d::MeshData3D readSource(lua_State* L, int index, const lua::Options& fields);

    // Reads one attribute from a list with a vector or a color for each vertex, or from bytes that hold the numbers of every vertex one after another, and the indices from a list that counts the vertices from 1 or bytes that count them from 0.
    static void readAttribute(lua_State* L, int value, haylen::graphics3d::MeshData3D::Semantic semantic, haylen::graphics3d::MeshData3D& data);
    [[nodiscard]] static std::vector<std::uint32_t> readIndices(lua_State* L, int value, gpu::Device::IndexType type);
    static void pushSubmeshes(lua_State* L, std::span<const haylen::graphics3d::MeshData3D::Submesh> submeshes);

    // The keys of the attributes, in the order of `kSemantics`, and of the rest of the data of a mesh.
    static constexpr std::array<std::string_view, 7> kAttributeFields{"positions", "normals", "tangents", "uv0", "uv1", "colors", "barycentrics"};
    static constexpr std::array<std::string_view, 8> kDataFields{"vertices", "indices", "indexType", "submeshes", "lods", "generateNormals", "generateTangents", "removeDegenerateTriangles"};

    // The keys of the joints and the weights of a skin, which a mesh takes when it is made and an update of its vertices does not.
    static constexpr std::array<std::string_view, 2> kSkinFields{"joints", "weights"};

  private:
    // The steps that the table of a mesh asks to run on its data before the data is checked.
    struct Steps {
        bool removeDegenerate = false;
        std::optional<float> smoothingAngle{};
        bool tangents = false;
    };

    // The skin weights and the morph targets of the options of a mesh, which follow the vertices that the steps split.
    struct Deformation {
        std::optional<haylen::animation3d::SkinWeights3D> skinWeights{};
        std::optional<haylen::animation3d::MorphTargets3D> morphTargets{};
    };

    // What `newMeshAsync` keeps while the task pool prepares the data, without a value of the Lua state.
    struct Request {
        haylen::graphics3d::MeshData3D data;
        std::optional<Steps> steps{};
        haylen::graphics3d::Mesh3D::Options settings{};
        std::string label;
        std::vector<haylen::math::Vec3> contourNormals{};
        Deformation deformation{};
        std::optional<haylen::graphics3d::MeshPool3D> pool{};
        std::optional<haylen::graphics3d::Mesh3D::DrawRange> drawRange{};
    };

    static constexpr std::array<haylen::graphics3d::MeshData3D::Semantic, 2> kSkinSemantics{haylen::graphics3d::MeshData3D::Semantic::Joints, haylen::graphics3d::MeshData3D::Semantic::Weights};
    static constexpr std::array<haylen::graphics3d::MeshData3D::Semantic, 7> kSemantics{haylen::graphics3d::MeshData3D::Semantic::Position, haylen::graphics3d::MeshData3D::Semantic::Normal, haylen::graphics3d::MeshData3D::Semantic::Tangent, haylen::graphics3d::MeshData3D::Semantic::Uv0, haylen::graphics3d::MeshData3D::Semantic::Uv1, haylen::graphics3d::MeshData3D::Semantic::Color, haylen::graphics3d::MeshData3D::Semantic::Barycentric};
    static constexpr std::array<std::string_view, 16> kOptionFields{"dynamic", "written", "motion", "bounds", "pickable", "keepData", "keepContent", "shadowVolume", "contour", "layout", "indexType", "label", "drawRange", "skinWeights", "morphTargets", "pool"};

    // Makes the mesh of the data with the options of the table at the index and pushes it.
    static int push(lua_State* L, const haylen::graphics3d::MeshData3D& data, const Deformation& deformation, int options, const lua::Options& fields);
    static void finish(haylen::core::Engine& engine, const lua::Promise& promise, Request& request);

    [[nodiscard]] static Steps readSteps(const lua::Options& fields);
    [[nodiscard]] static Deformation readDeformation(lua_State* L, int options);

    // Runs the steps on the data and checks it. The new vertices of the steps take the joints, the weights and the moves of the vertices they came from.
    static void prepare(haylen::graphics3d::MeshData3D& data, const Steps& steps, Deformation& deformation);
    static void setDeformation(haylen::graphics3d::Mesh3D::Options& settings, const Deformation& deformation) noexcept;

    // Reads the options of the mesh that hold no userdata, whose label the string keeps.
    [[nodiscard]] static haylen::graphics3d::Mesh3D::Options readSettings(const lua::Options& fields, std::string& label);
    [[nodiscard]] static std::optional<haylen::graphics3d::Mesh3D::DrawRange> readDrawRangeOption(lua_State* L, int options);

    // Reads the pool of the options, or nothing, and takes the type of the indices out of the settings of a mesh of a pool.
    [[nodiscard]] static const haylen::graphics3d::MeshPool3D* readPool(lua_State* L, int options, haylen::graphics3d::Mesh3D::Options& settings);

    // Reads an option that holds a userdata of `T` of `haylen.animation3d`, or nothing for an option the table leaves out, which raises a sentence that names the kind of value it takes for any other value.
    template <typename T> [[nodiscard]] static const T* readOption(lua_State* L, int options, const char* field, std::string_view kind);
    static constexpr std::array<std::string_view, 2> kUpdateFields{"vertices", "first"};
    static constexpr std::array<std::string_view, 3> kVerticesFields{"data", "stride", "attributes"};
    static constexpr std::array<std::string_view, 2> kStreamFields{"offset", "format"};
    static constexpr std::array<std::string_view, 3> kSubmeshFields{"firstIndex", "indexCount", "material"};
    static constexpr std::array<std::string_view, 2> kLodFields{"screenSize", "submeshes"};
    static constexpr std::array<std::string_view, 2> kDrawRangeFields{"firstIndex", "indexCount"};

    // Reads the attributes and the interleaved vertices of the table at the index into the data.
    static void readVertices(lua_State* L, int index, haylen::graphics3d::MeshData3D& data);
    static void readAttributes(lua_State* L, int index, std::span<const std::string_view> fields, std::span<const haylen::graphics3d::MeshData3D::Semantic> semantics, haylen::graphics3d::MeshData3D& data);
    static void readInterleaved(lua_State* L, int value, haylen::graphics3d::MeshData3D& data);
    [[nodiscard]] static haylen::graphics3d::MeshData3D::VertexStream readStream(lua_State* L, int value, haylen::graphics3d::MeshData3D::Semantic semantic);
    static void readJoints(lua_State* L, int value, haylen::graphics3d::MeshData3D& data);

    // Reads indices from a list that counts the vertices from 1 or from bytes of the type.
    [[nodiscard]] static std::vector<haylen::graphics3d::MeshData3D::Submesh> readSubmeshes(lua_State* L, int value);
    [[nodiscard]] static haylen::graphics3d::Mesh3D::DrawRange readDrawRange(lua_State* L, int value);

    static int getAttributes(lua_State* L);
    static int getPool(lua_State* L);
    static int getVertexBuffers(lua_State* L);
    static int getDrawArguments(lua_State* L);
    static int getShadowVolume(lua_State* L);
    static int getSubmeshes(lua_State* L);
    static int getLods(lua_State* L);
    static int beginMotion(lua_State* L);
    static int getDrawRange(lua_State* L);
    static int getJointCount(lua_State* L);
    static int getInfluenceCount(lua_State* L);
    static int getMorphTargetCount(lua_State* L);
    static int setDrawRange(lua_State* L);
    static int updateVertices(lua_State* L);
    static int updateIndices(lua_State* L);
    static int raycast(lua_State* L);
    static int raycastAll(lua_State* L);
    static void pushHit(lua_State* L, const haylen::graphics3d::Mesh3D::Hit& hit);
    static int repeatSize(lua_State* L);
    static int readKeptData(lua_State* L);
};

} // namespace haylen::lua::graphics3d
