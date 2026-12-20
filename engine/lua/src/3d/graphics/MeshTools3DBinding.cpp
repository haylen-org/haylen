#include "3d/graphics/MeshTools3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::MeshTools3D;

bool MeshTools3DBinding::takeOptions(lua_State* L, int index, std::span<const std::string_view> fields, std::span<const std::string_view> extra) {
    if (lua_isnoneornil(L, index)) {
        return false;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {fields, extra});
    return true;
}

int MeshTools3DBinding::pushData(lua_State* L, MeshData3D data) {
    lua::Userdata::emplace<MeshData3D>(L, std::move(data));
    return 1;
}

template <typename T> void MeshTools3DBinding::setField(lua_State* L, const char* name, const T& value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

void MeshTools3DBinding::pushResult(lua_State* L, const MeshData3D& data) {
    lua::Userdata::emplace<MeshData3D>(L, data);
}

template <typename Work> int MeshTools3DBinding::pushAsync(lua_State* L, int options, std::string_view function, Work work) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);

    // clang-format off
    engine.getJobs().run(std::move(work), [promise](haylen::core::JobSystem::Result<MeshData3D> result) {
        promise.settle(std::move(result), &MeshTools3DBinding::pushResult);
    });
    // clang-format on
    promise.tie(L, options, function);
    promise.push(L);
    return 1;
}

std::vector<MeshData3D> MeshTools3DBinding::readMeshes(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    std::vector<MeshData3D> meshes;
    meshes.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        meshes.push_back(lua::Userdata::check<MeshData3D>(L, -1));
        lua_pop(L, 1);
    }
    return meshes;
}

MeshTools3D::WeldOptions MeshTools3DBinding::readWeld(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::WeldOptions options;
    if (takeOptions(L, index, kWeldFields, extra)) {
        lua::Table::readField(L, index, "tolerance", options.tolerance);
        lua::Table::readField(L, index, "attributeTolerance", options.attributeTolerance);
    }
    return options;
}

MeshTools3D::SimplifyOptions MeshTools3DBinding::readSimplify(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::SimplifyOptions options;
    if (takeOptions(L, index, kSimplifyFields, extra)) {
        lua::Table::readField(L, index, "ratio", options.ratio);
        lua::Table::readField(L, index, "maxError", options.maxError);
        lua::Table::readField(L, index, "absoluteError", options.absoluteError);
        lua::Table::readField(L, index, "lockBorder", options.lockBorder);
    }
    return options;
}

MeshTools3D::LodOptions MeshTools3DBinding::readLods(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::LodOptions options;
    if (takeOptions(L, index, kLodFields, extra)) {
        lua::Table::readField(L, index, "levels", options.levels);
        lua::Table::readField(L, index, "ratio", options.ratio);
        lua::Table::readField(L, index, "maxError", options.maxError);
        lua::Table::readField(L, index, "screenSize", options.screenSize);
        lua::Table::readField(L, index, "lockBorder", options.lockBorder);
    }
    return options;
}

MeshTools3DBinding::Subdivide MeshTools3DBinding::readSubdivide(lua_State* L, int index, std::span<const std::string_view> extra) {
    Subdivide options;
    if (takeOptions(L, index, kSubdivideFields, extra)) {
        lua::Table::readField(L, index, "scheme", options.scheme);
        lua::Table::readField(L, index, "iterations", options.iterations);
    }
    return options;
}

MeshTools3D::BendOptions MeshTools3DBinding::readBend(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::BendOptions options;
    if (takeOptions(L, index, kBendFields, extra)) {
        lua::Table::readField(L, index, "offset", options.offset);
        lua::Table::readField(L, index, "stretch", options.stretch);
    }
    return options;
}

MeshTools3D::UnwrapOptions MeshTools3DBinding::readUnwrap(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::UnwrapOptions options;
    if (takeOptions(L, index, kUnwrapFields, extra)) {
        lua::Table::readField(L, index, "resolution", options.resolution);
        lua::Table::readField(L, index, "padding", options.padding);
    }
    return options;
}

// Takes a list of data and an optional list of transforms, one for each data from the first.
int MeshTools3DBinding::merge(lua_State* L) {
    const std::vector<MeshData3D> meshes = readMeshes(L, 1);
    const auto transforms = lua_isnoneornil(L, 2) ? std::vector<haylen::math::Mat4>{} : lua::Stack::read<std::vector<haylen::math::Mat4>>(L, 2);
    return pushData(L, MeshTools3D::merge(meshes, transforms));
}

int MeshTools3DBinding::weld(lua_State* L) {
    return pushData(L, MeshTools3D::weld(lua::Userdata::check<MeshData3D>(L, 1), readWeld(L, 2, {})));
}

int MeshTools3DBinding::deindex(lua_State* L) {
    return pushData(L, MeshTools3D::deindex(lua::Userdata::check<MeshData3D>(L, 1)));
}

int MeshTools3DBinding::reindex(lua_State* L) {
    return pushData(L, MeshTools3D::reindex(lua::Userdata::check<MeshData3D>(L, 1)));
}

int MeshTools3DBinding::splitSubmeshes(lua_State* L) {
    const std::vector<MeshData3D> parts = MeshTools3D::splitSubmeshes(lua::Userdata::check<MeshData3D>(L, 1));
    lua_createtable(L, static_cast<int>(parts.size()), 0);
    for (std::size_t part = 0; part < parts.size(); ++part) {
        lua::Userdata::emplace<MeshData3D>(L, parts[part]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(part + 1));
    }
    return 1;
}

// Takes and returns indices that count the vertices from 1.
int MeshTools3DBinding::stripToList(lua_State* L) {
    const auto strip = lua::Stack::read<std::vector<lua_Integer>>(L, 1);
    std::vector<std::uint32_t> corners;
    corners.reserve(strip.size());
    for (const lua_Integer corner : strip) {
        if (corner < 1 || corner > lua_Integer{UINT32_MAX}) {
            throw std::invalid_argument("The indices of a strip count the vertices from 1.");
        }
        corners.push_back(static_cast<std::uint32_t>(corner - 1));
    }

    const std::vector<std::uint32_t> list = MeshTools3D::stripToList(corners);
    lua_createtable(L, static_cast<int>(list.size()), 0);
    for (std::size_t corner = 0; corner < list.size(); ++corner) {
        lua_pushinteger(L, static_cast<lua_Integer>(list[corner]) + 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(corner + 1));
    }
    return 1;
}

// Returns `{data = bytes, stride = bytes, attributes = {position = offset, ...}}`, the interleaved vertices that `newMesh` takes in `vertices`.
int MeshTools3DBinding::interleave(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto semantics = lua::Stack::read<std::vector<MeshData3D::Semantic>>(L, 2);
    const MeshTools3D::Interleaved interleaved = MeshTools3D::interleave(data, semantics);

    lua_createtable(L, 0, 3);
    lua_pushlstring(L, reinterpret_cast<const char*>(interleaved.bytes.data()), interleaved.bytes.size());
    lua_setfield(L, -2, "data");
    lua_pushinteger(L, static_cast<lua_Integer>(interleaved.stride));
    lua_setfield(L, -2, "stride");
    lua_createtable(L, 0, static_cast<int>(interleaved.streams.size()));
    for (const MeshData3D::VertexStream& stream : interleaved.streams) {
        lua_pushinteger(L, static_cast<lua_Integer>(stream.offset));
        lua_setfield(L, -2, haylen::core::EnumNames<MeshData3D::Semantic>::name(stream.semantic).data());
    }
    lua_setfield(L, -2, "attributes");
    return 1;
}

// Returns the simplified data and the error it reached.
int MeshTools3DBinding::simplify(lua_State* L) {
    MeshTools3D::Simplified simplified = MeshTools3D::simplify(lua::Userdata::check<MeshData3D>(L, 1), readSimplify(L, 2, {}));
    pushData(L, std::move(simplified.mesh));
    lua_pushnumber(L, simplified.error);
    return 2;
}

int MeshTools3DBinding::generateLods(lua_State* L) {
    return pushData(L, MeshTools3D::generateLods(lua::Userdata::check<MeshData3D>(L, 1), readLods(L, 2, {})));
}

int MeshTools3DBinding::optimize(lua_State* L) {
    return pushData(L, MeshTools3D::optimize(lua::Userdata::check<MeshData3D>(L, 1)));
}

// Returns `{meshlets = {...}, vertices = bytes, triangles = bytes}`, whose vertices are integers of 32 bits and whose triangles are three bytes each, so they reach buffers of the GPU as they are, and whose offsets count from 0.
int MeshTools3DBinding::buildMeshlets(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    std::size_t maxVertices = 64;
    std::size_t maxTriangles = 124;
    float coneWeight = 0.25F;
    if (takeOptions(L, 2, kMeshletFields, {})) {
        lua::Table::readField(L, 2, "maxVertices", maxVertices);
        lua::Table::readField(L, 2, "maxTriangles", maxTriangles);
        lua::Table::readField(L, 2, "coneWeight", coneWeight);
    }

    const MeshTools3D::Meshlets built = MeshTools3D::buildMeshlets(data, maxVertices, maxTriangles, coneWeight);
    lua_createtable(L, 0, 3);
    lua_createtable(L, static_cast<int>(built.meshlets.size()), 0);
    for (std::size_t item = 0; item < built.meshlets.size(); ++item) {
        const MeshTools3D::Meshlet& meshlet = built.meshlets[item];
        lua_createtable(L, 0, 7);
        setField(L, "vertexOffset", meshlet.vertexOffset);
        setField(L, "triangleOffset", meshlet.triangleOffset);
        setField(L, "vertexCount", meshlet.vertexCount);
        setField(L, "triangleCount", meshlet.triangleCount);
        setField(L, "bounds", meshlet.bounds);
        setField(L, "coneAxis", meshlet.coneAxis);
        setField(L, "coneCutoff", meshlet.coneCutoff);
        lua_rawseti(L, -2, static_cast<lua_Integer>(item + 1));
    }
    lua_setfield(L, -2, "meshlets");
    lua_pushlstring(L, reinterpret_cast<const char*>(built.vertices.data()), built.vertices.size() * sizeof(std::uint32_t));
    lua_setfield(L, -2, "vertices");
    lua_pushlstring(L, reinterpret_cast<const char*>(built.triangles.data()), built.triangles.size());
    lua_setfield(L, -2, "triangles");
    return 1;
}

int MeshTools3DBinding::subdivide(lua_State* L) {
    const Subdivide options = readSubdivide(L, 2, {});
    return pushData(L, MeshTools3D::subdivide(lua::Userdata::check<MeshData3D>(L, 1), options.scheme, options.iterations));
}

int MeshTools3DBinding::tessellate(lua_State* L) {
    const auto maxEdgeLength = static_cast<float>(luaL_checknumber(L, 2));
    return pushData(L, MeshTools3D::tessellate(lua::Userdata::check<MeshData3D>(L, 1), maxEdgeLength));
}

// Returns a list of `{position, normal, uv, triangle}`, whose triangles count from 1.
int MeshTools3DBinding::samplePoints(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    MeshTools3D::SampleOptions options;
    if (takeOptions(L, 2, kSampleFields, {})) {
        lua::Table::readField(L, 2, "count", options.count);
        lua::Table::readField(L, 2, "seed", options.seed);
        lua::Table::readField(L, 2, "weights", options.weights);
    }

    const std::vector<MeshTools3D::Sample> samples = MeshTools3D::samplePoints(data, options);
    lua_createtable(L, static_cast<int>(samples.size()), 0);
    for (std::size_t item = 0; item < samples.size(); ++item) {
        const MeshTools3D::Sample& sample = samples[item];
        lua_createtable(L, 0, 4);
        setField(L, "position", sample.position);
        setField(L, "normal", sample.normal);
        setField(L, "uv", sample.uv);
        setField(L, "triangle", static_cast<lua_Integer>(sample.triangle) + 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(item + 1));
    }
    return 1;
}

int MeshTools3DBinding::convexHull(lua_State* L) {
    return pushData(L, MeshTools3D::convexHull(lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1)));
}

int MeshTools3DBinding::bend(lua_State* L) {
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 2);
    return pushData(L, MeshTools3D::bend(lua::Userdata::check<MeshData3D>(L, 1), curve, readBend(L, 3, {})));
}

// Changes the data in place and returns the `SculptUndo3D` that `undo` takes to put it back.
int MeshTools3DBinding::sculpt(lua_State* L) {
    MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kStrokeFields});
    MeshTools3D::Stroke stroke;
    lua::Table::readField(L, 2, "brush", stroke.brush);
    lua::Table::readField(L, 2, "center", stroke.center);
    lua::Table::readField(L, 2, "radius", stroke.radius);
    lua::Table::readField(L, 2, "strength", stroke.strength);
    lua::Table::readField(L, 2, "direction", stroke.direction);
    lua::Userdata::emplace<MeshTools3D::SculptUndo>(L, MeshTools3D::sculpt(data, stroke));
    return 1;
}

int MeshTools3DBinding::undo(lua_State* L) {
    MeshTools3D::undo(lua::Userdata::check<MeshData3D>(L, 1), lua::Userdata::check<MeshTools3D::SculptUndo>(L, 2));
    return 0;
}

// Takes the weights of the morph targets and the palette of the skin, both optional.
int MeshTools3DBinding::pose(lua_State* L) {
    const auto weights = lua_isnoneornil(L, 2) ? std::vector<float>{} : lua::Stack::read<std::vector<float>>(L, 2);
    const auto palette = lua_isnoneornil(L, 3) ? std::vector<haylen::math::Mat4>{} : lua::Stack::read<std::vector<haylen::math::Mat4>>(L, 3);
    return pushData(L, MeshTools3D::pose(lua::Userdata::check<MeshData3D>(L, 1), weights, palette));
}

int MeshTools3DBinding::unwrap(lua_State* L) {
    return pushData(L, MeshTools3D::unwrap(lua::Userdata::check<MeshData3D>(L, 1), readUnwrap(L, 2, {})));
}

// Returns `{cpu = bytes, gpu = bytes}`.
int MeshTools3DBinding::byteSize(lua_State* L) {
    const MeshTools3D::ByteSize size = MeshTools3D::getByteSize(lua::Userdata::check<MeshData3D>(L, 1));
    lua_createtable(L, 0, 2);
    setField(L, "cpu", static_cast<lua_Integer>(size.cpu));
    setField(L, "gpu", static_cast<lua_Integer>(size.gpu));
    return 1;
}

int MeshTools3DBinding::mergeAsync(lua_State* L) {
    std::vector<MeshData3D> meshes = readMeshes(L, 1);
    auto transforms = lua_isnoneornil(L, 2) ? std::vector<haylen::math::Mat4>{} : lua::Stack::read<std::vector<haylen::math::Mat4>>(L, 2);
    lua::Promise::checkOptions(L, 3);
    return pushAsync(L, 3, "meshTools.mergeAsync", [meshes = std::move(meshes), transforms = std::move(transforms)] { return MeshTools3D::merge(meshes, transforms); });
}

int MeshTools3DBinding::weldAsync(lua_State* L) {
    const MeshTools3D::WeldOptions options = readWeld(L, 2, lua::Promise::kTieOptions);
    return pushAsync(L, 2, "meshTools.weldAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::weld(data, options); });
}

// Resolves with the simplified data alone, while `simplify` also returns the error it reached.
int MeshTools3DBinding::simplifyAsync(lua_State* L) {
    const MeshTools3D::SimplifyOptions options = readSimplify(L, 2, lua::Promise::kTieOptions);
    return pushAsync(L, 2, "meshTools.simplifyAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::simplify(data, options).mesh; });
}

int MeshTools3DBinding::generateLodsAsync(lua_State* L) {
    const MeshTools3D::LodOptions options = readLods(L, 2, lua::Promise::kTieOptions);
    return pushAsync(L, 2, "meshTools.generateLodsAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::generateLods(data, options); });
}

int MeshTools3DBinding::optimizeAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return pushAsync(L, 2, "meshTools.optimizeAsync", [data = lua::Userdata::check<MeshData3D>(L, 1)] { return MeshTools3D::optimize(data); });
}

int MeshTools3DBinding::subdivideAsync(lua_State* L) {
    const Subdivide options = readSubdivide(L, 2, lua::Promise::kTieOptions);
    return pushAsync(L, 2, "meshTools.subdivideAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::subdivide(data, options.scheme, options.iterations); });
}

int MeshTools3DBinding::tessellateAsync(lua_State* L) {
    const auto maxEdgeLength = static_cast<float>(luaL_checknumber(L, 2));
    lua::Promise::checkOptions(L, 3);
    return pushAsync(L, 3, "meshTools.tessellateAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), maxEdgeLength] { return MeshTools3D::tessellate(data, maxEdgeLength); });
}

int MeshTools3DBinding::convexHullAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return pushAsync(L, 2, "meshTools.convexHullAsync", [points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1)] { return MeshTools3D::convexHull(points); });
}

int MeshTools3DBinding::bendAsync(lua_State* L) {
    const MeshTools3D::BendOptions options = readBend(L, 3, lua::Promise::kTieOptions);
    return pushAsync(L, 3, "meshTools.bendAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), curve = lua::Userdata::check<haylen::math::Spline3D>(L, 2), options] { return MeshTools3D::bend(data, curve, options); });
}

int MeshTools3DBinding::unwrapAsync(lua_State* L) {
    const MeshTools3D::UnwrapOptions options = readUnwrap(L, 2, lua::Promise::kTieOptions);
    return pushAsync(L, 2, "meshTools.unwrapAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::unwrap(data, options); });
}

int MeshTools3DBinding::undoVertexCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<MeshTools3D::SculptUndo>(L, 1).vertices.size()));
    return 1;
}

void MeshTools3DBinding::install(lua_State* L) {
    lua::ClassBuilder<MeshTools3D::SculptUndo>(L).property("vertexCount", &lua::Binding::native<&undoVertexCount>).install();
}

void MeshTools3DBinding::push(lua_State* L) {
    const luaL_Reg functions[] = {
        {"merge", &lua::Binding::native<&merge>}, {"weld", &lua::Binding::native<&weld>}, {"deindex", &lua::Binding::native<&deindex>}, {"reindex", &lua::Binding::native<&reindex>}, {"splitSubmeshes", &lua::Binding::native<&splitSubmeshes>}, {"stripToList", &lua::Binding::native<&stripToList>}, {"interleave", &lua::Binding::native<&interleave>}, {"simplify", &lua::Binding::native<&simplify>}, {"generateLods", &lua::Binding::native<&generateLods>}, {"optimize", &lua::Binding::native<&optimize>}, {"buildMeshlets", &lua::Binding::native<&buildMeshlets>}, {"subdivide", &lua::Binding::native<&subdivide>}, {"tessellate", &lua::Binding::native<&tessellate>}, {"samplePoints", &lua::Binding::native<&samplePoints>}, {"convexHull", &lua::Binding::native<&convexHull>}, {"bend", &lua::Binding::native<&bend>}, {"sculpt", &lua::Binding::native<&sculpt>}, {"undo", &lua::Binding::native<&undo>}, {"pose", &lua::Binding::native<&pose>}, {"unwrap", &lua::Binding::native<&unwrap>}, {"byteSize", &lua::Binding::native<&byteSize>}, {"mergeAsync", &lua::Binding::native<&mergeAsync>}, {"weldAsync", &lua::Binding::native<&weldAsync>}, {"simplifyAsync", &lua::Binding::native<&simplifyAsync>}, {"generateLodsAsync", &lua::Binding::native<&generateLodsAsync>}, {"optimizeAsync", &lua::Binding::native<&optimizeAsync>}, {"subdivideAsync", &lua::Binding::native<&subdivideAsync>}, {"tessellateAsync", &lua::Binding::native<&tessellateAsync>}, {"convexHullAsync", &lua::Binding::native<&convexHullAsync>}, {"bendAsync", &lua::Binding::native<&bendAsync>}, {"unwrapAsync", &lua::Binding::native<&unwrapAsync>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
}

} // namespace haylen::lua::graphics3d
