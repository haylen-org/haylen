#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Mat4.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::MeshTools3D::SculptUndo> {
    static constexpr const char* kName = "haylen.SculptUndo3D";
    using Storage = haylen::graphics3d::MeshTools3D::SculptUndo;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the table `meshTools` of `haylen.graphics3d`, whose functions take `MeshData3D` and return new data, and whose functions that end with `Async` run the same work on the job system on a copy of the data and resolve a promise with the result.
class MeshTools3DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the table of the functions.
    static void push(lua_State* L);

    // Reads the options of `generateLods` from the table at index, which may hold the names of `extra` too.
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::LodOptions readLods(lua_State* L, int index, std::span<const std::string_view> extra);

    // Reads the options of a bend, which `graphics3d.setBend` takes too.
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::BendOptions readBend(lua_State* L, int index, std::span<const std::string_view> extra);

    // Reads the options of `unwrap`, which a bake for a lightmap takes too.
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::UnwrapOptions readUnwrap(lua_State* L, int index, std::span<const std::string_view> extra);

  private:
    static constexpr std::array<std::string_view, 3> kPartFields{"mesh", "transform", "slots"};
    static constexpr std::array<std::string_view, 2> kWeldFields{"tolerance", "attributeTolerance"};
    static constexpr std::array<std::string_view, 4> kSimplifyFields{"ratio", "maxError", "absoluteError", "lockBorder"};
    static constexpr std::array<std::string_view, 5> kLodFields{"levels", "ratio", "maxError", "screenSize", "lockBorder"};
    static constexpr std::array<std::string_view, 3> kMeshletFields{"maxVertices", "maxTriangles", "coneWeight"};
    static constexpr std::array<std::string_view, 2> kSubdivideFields{"scheme", "iterations"};
    static constexpr std::array<std::string_view, 1> kBarycentricFields{"edgeAngle"};
    static constexpr std::array<std::string_view, 1> kImpostorFields{"screenSize"};
    static constexpr std::array<std::string_view, 3> kSampleFields{"count", "seed", "weights"};
    static constexpr std::array<std::string_view, 2> kBendFields{"offset", "stretch"};
    static constexpr std::array<std::string_view, 5> kStrokeFields{"brush", "center", "radius", "strength", "direction"};
    static constexpr std::array<std::string_view, 3> kUnwrapFields{"resolution", "padding", "density"};

    static constexpr std::array<std::string_view, 2> kInterleaveFields{"attribute", "format"};
    static constexpr std::array<std::string_view, 3> kLightmapFields{"width", "height", "light"};
    static constexpr std::array<std::string_view, 2> kStitchFields{"iterations", "smoothingAngle"};

    struct Subdivide {
        haylen::graphics3d::MeshTools3D::Subdivision scheme = haylen::graphics3d::MeshTools3D::Subdivision::Loop;
        int iterations = 1;
    };

    // A part of a merge, whose mesh the list of the parts or the work of `mergeAsync` keeps, with its slots counted from 0.
    struct MergePart {
        const haylen::graphics3d::MeshData3D* mesh = nullptr;
        haylen::math::Mat4 transform = haylen::math::Mat4::identity();
        std::vector<std::uint32_t> slots{};
    };

    // The parts of a merge that a worker runs, with one copy of each mesh that they place.
    struct MergeWork {
        std::map<const haylen::graphics3d::MeshData3D*, haylen::graphics3d::MeshData3D> meshes;
        std::vector<MergePart> parts;
    };

    [[nodiscard]] static std::vector<MergePart> readParts(lua_State* L, int index);
    [[nodiscard]] static MergePart readPart(lua_State* L, lua_Integer place);
    [[nodiscard]] static haylen::graphics3d::MeshData3D mergeParts(std::span<const MergePart> parts);
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::WeldOptions readWeld(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::SimplifyOptions readSimplify(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::BarycentricOptions readBarycentric(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static Subdivide readSubdivide(lua_State* L, int index, std::span<const std::string_view> extra);
    static int pushData(lua_State* L, haylen::graphics3d::MeshData3D data);

    // A job hands the meshes of a list as values that every awaiting coroutine shares, so nothing copies them on the frame thread.
    [[nodiscard]] static std::vector<std::shared_ptr<haylen::graphics3d::MeshData3D>> shareAll(std::vector<haylen::graphics3d::MeshData3D> meshes);
    static void pushList(lua_State* L, const std::vector<std::shared_ptr<haylen::graphics3d::MeshData3D>>& meshes);

    // An unwrapped mesh as Lua gets it, whose mesh every coroutine that awaits the unwrap shares.
    struct Unwrapped {
        std::shared_ptr<haylen::graphics3d::MeshData3D> mesh{};
        int width = 0;
        int height = 0;
    };

    [[nodiscard]] static Unwrapped shareUnwrapped(haylen::graphics3d::MeshTools3D::Unwrapped unwrapped);
    static void pushUnwrapped(lua_State* L, const Unwrapped& unwrapped);

    // Sets the field of the table at the top of the stack.
    template <typename T> static void setField(lua_State* L, const char* name, const T& value);

    static int merge(lua_State* L);
    static int weld(lua_State* L);
    static int deindex(lua_State* L);
    static int reindex(lua_State* L);
    static int splitSubmeshes(lua_State* L);
    static int separate(lua_State* L);
    static int stripToList(lua_State* L);
    static int interleave(lua_State* L);
    static int simplify(lua_State* L);
    static int generateLods(lua_State* L);
    static int optimize(lua_State* L);
    static int buildMeshlets(lua_State* L);
    static int subdivide(lua_State* L);
    static int tessellate(lua_State* L);
    static int addBarycentrics(lua_State* L);
    static int addImpostorLevel(lua_State* L);
    static int samplePoints(lua_State* L);
    static int convexHull(lua_State* L);
    static int bend(lua_State* L);
    static int sculpt(lua_State* L);
    static int undo(lua_State* L);
    static int pose(lua_State* L);
    static int unwrap(lua_State* L);
    static int byteSize(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::MeshTools3D::Lightmap readLightmap(lua_State* L, int index);
    static int dilateLightmap(lua_State* L);
    static int stitchLightmap(lua_State* L);
    static int encodeLightmap(lua_State* L);

    static int mergeAsync(lua_State* L);
    static int weldAsync(lua_State* L);
    static int separateAsync(lua_State* L);
    static int simplifyAsync(lua_State* L);
    static int generateLodsAsync(lua_State* L);
    static int optimizeAsync(lua_State* L);
    static int subdivideAsync(lua_State* L);
    static int tessellateAsync(lua_State* L);
    static int addBarycentricsAsync(lua_State* L);
    static int convexHullAsync(lua_State* L);
    static int bendAsync(lua_State* L);
    static int unwrapAsync(lua_State* L);

    static int undoVertexCount(lua_State* L);
};

} // namespace haylen::lua::graphics3d
