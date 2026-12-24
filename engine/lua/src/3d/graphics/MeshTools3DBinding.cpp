#include "3d/graphics/MeshTools3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/animation/Skin3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::MeshTools3D;

int MeshTools3DBinding::pushData(lua_State* L, MeshData3D data) {
    lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(std::move(data)));
    return 1;
}

std::vector<std::shared_ptr<MeshData3D>> MeshTools3DBinding::shareAll(std::vector<MeshData3D> meshes) {
    std::vector<std::shared_ptr<MeshData3D>> shared;
    shared.reserve(meshes.size());
    for (MeshData3D& mesh : meshes) {
        shared.push_back(std::make_shared<MeshData3D>(std::move(mesh)));
    }
    return shared;
}

void MeshTools3DBinding::pushList(lua_State* L, const std::vector<std::shared_ptr<MeshData3D>>& meshes) {
    lua_createtable(L, static_cast<int>(meshes.size()), 0);
    lua_Integer count = 0;
    for (const std::shared_ptr<MeshData3D>& mesh : meshes) {
        lua::Userdata::emplace<MeshData3D>(L, mesh);
        lua_rawseti(L, -2, ++count);
    }
}

MeshTools3DBinding::Unwrapped MeshTools3DBinding::shareUnwrapped(MeshTools3D::Unwrapped unwrapped) {
    return {.mesh = std::make_shared<MeshData3D>(std::move(unwrapped.mesh)), .width = unwrapped.width, .height = unwrapped.height};
}

template <typename T> void MeshTools3DBinding::setField(lua_State* L, const char* name, const T& value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

// Pushes `{mesh, width, height}`.
void MeshTools3DBinding::pushUnwrapped(lua_State* L, const Unwrapped& unwrapped) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<MeshData3D>(L, unwrapped.mesh);
    lua_setfield(L, -2, "mesh");
    setField(L, "width", unwrapped.width);
    setField(L, "height", unwrapped.height);
}

// A part is a mesh on its own, which stays where it is, or a table.
std::vector<MeshTools3DBinding::MergePart> MeshTools3DBinding::readParts(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    std::vector<MergePart> parts;
    parts.reserve(static_cast<std::size_t>(count));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, index, place);
        if (lua_istable(L, -1)) {
            parts.push_back(readPart(L, place));
        } else {
            parts.push_back({.mesh = &lua::Userdata::check<MeshData3D>(L, -1)});
        }

        lua_pop(L, 1);
    }
    return parts;
}

// Reads the table on top of the stack, whose slots count from 1.
MeshTools3DBinding::MergePart MeshTools3DBinding::readPart(lua_State* L, lua_Integer place) {
    const lua::Options fields(L, -1, {kPartFields});
    if (!fields.push("mesh")) {
        throw std::invalid_argument(std::format("The part {} of a merge needs its \"mesh\", a \"MeshData3D\".", place));
    }

    MergePart part{.mesh = &lua::Userdata::check<MeshData3D>(L, -1)};
    lua_pop(L, 1);
    fields.read("transform", part.transform);
    std::vector<lua_Integer> slots;
    fields.read("slots", slots);
    part.slots.reserve(slots.size());
    for (const lua_Integer slot : slots) {
        if (slot < 1 || slot > lua_Integer{UINT32_MAX}) {
            throw std::invalid_argument(std::format("The slots of the part {} of a merge count from 1.", place));
        }

        part.slots.push_back(static_cast<std::uint32_t>(slot - 1));
    }

    return part;
}

MeshData3D MeshTools3DBinding::mergeParts(std::span<const MergePart> parts) {
    std::vector<MeshTools3D::PlacedMesh> placed;
    placed.reserve(parts.size());
    for (const MergePart& part : parts) {
        placed.push_back({.mesh = part.mesh, .transform = part.transform, .slots = part.slots});
    }

    return MeshTools3D::merge(placed);
}

MeshTools3D::WeldOptions MeshTools3DBinding::readWeld(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::WeldOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kWeldFields, extra})) {
        fields->read("tolerance", options.tolerance);
        fields->read("attributeTolerance", options.attributeTolerance);
    }
    return options;
}

MeshTools3D::SimplifyOptions MeshTools3DBinding::readSimplify(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::SimplifyOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kSimplifyFields, extra})) {
        fields->read("ratio", options.ratio);
        fields->read("maxError", options.maxError);
        fields->read("absoluteError", options.absoluteError);
        fields->read("lockBorder", options.lockBorder);
    }
    return options;
}

MeshTools3D::LodOptions MeshTools3DBinding::readLods(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::LodOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kLodFields, extra})) {
        fields->read("levels", options.levels);
        fields->read("ratio", options.ratio);
        fields->read("maxError", options.maxError);
        fields->read("screenSize", options.screenSize);
        fields->read("lockBorder", options.lockBorder);
    }
    return options;
}

MeshTools3DBinding::Subdivide MeshTools3DBinding::readSubdivide(lua_State* L, int index, std::span<const std::string_view> extra) {
    Subdivide options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kSubdivideFields, extra})) {
        fields->read("scheme", options.scheme);
        fields->read("iterations", options.iterations);
    }
    return options;
}

MeshTools3D::BendOptions MeshTools3DBinding::readBend(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::BendOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kBendFields, extra})) {
        fields->read("offset", options.offset);
        fields->read("stretch", options.stretch);
    }
    return options;
}

MeshTools3D::UnwrapOptions MeshTools3DBinding::readUnwrap(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::UnwrapOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kUnwrapFields, extra})) {
        fields->read("resolution", options.resolution);
        fields->read("padding", options.padding);
        fields->read("density", options.density);
    }
    return options;
}

int MeshTools3DBinding::merge(lua_State* L) {
    return pushData(L, mergeParts(readParts(L, 1)));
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
    pushList(L, shareAll(MeshTools3D::splitSubmeshes(lua::Userdata::check<MeshData3D>(L, 1))));
    return 1;
}

int MeshTools3DBinding::separate(lua_State* L) {
    pushList(L, shareAll(MeshTools3D::separate(lua::Userdata::check<MeshData3D>(L, 1))));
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

// Takes a list of attributes, each its name or `{attribute = name, format = format}`, and returns `{data = bytes, stride = bytes, attributes = {position = offset, normal = {offset = offset, format = format}, ...}}`, the interleaved vertices that `newMesh` takes in `vertices`.
int MeshTools3DBinding::interleave(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<MeshTools3D::InterleavedAttribute> attributes;
    for (lua_Integer place = 1; place <= static_cast<lua_Integer>(lua_rawlen(L, 2)); ++place) {
        lua_rawgeti(L, 2, place);
        MeshTools3D::InterleavedAttribute& attribute = attributes.emplace_back();
        if (lua_istable(L, -1)) {
            const lua::Options fields(L, -1, {kInterleaveFields});
            if (!fields.push("attribute")) {
                throw std::invalid_argument("A table of the attributes to interleave needs the name of its attribute in \"attribute\".");
            }

            attribute.semantic = lua::Stack::read<MeshData3D::Semantic>(L, -1);
            lua_pop(L, 1);
            fields.read("format", attribute.format);
        } else {
            attribute.semantic = lua::Stack::read<MeshData3D::Semantic>(L, -1);
        }
        lua_pop(L, 1);
    }

    const MeshTools3D::Interleaved interleaved = MeshTools3D::interleave(data, attributes);
    lua_createtable(L, 0, 3);
    lua_pushlstring(L, reinterpret_cast<const char*>(interleaved.bytes.data()), interleaved.bytes.size());
    lua_setfield(L, -2, "data");
    lua_pushinteger(L, static_cast<lua_Integer>(interleaved.stride));
    lua_setfield(L, -2, "stride");
    lua_createtable(L, 0, static_cast<int>(interleaved.streams.size()));
    for (const MeshData3D::VertexStream& stream : interleaved.streams) {
        const auto offset = static_cast<lua_Integer>(stream.offset);
        if (stream.format == MeshData3D::Format::Full) {
            lua_pushinteger(L, offset);
        } else {
            lua_createtable(L, 0, 2);
            setField(L, "offset", offset);
            setField(L, "format", stream.format);
        }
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
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kMeshletFields})) {
        fields->read("maxVertices", maxVertices);
        fields->read("maxTriangles", maxTriangles);
        fields->read("coneWeight", coneWeight);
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

MeshTools3D::BarycentricOptions MeshTools3DBinding::readBarycentric(lua_State* L, int index, std::span<const std::string_view> extra) {
    MeshTools3D::BarycentricOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kBarycentricFields, extra})) {
        fields->read("edgeAngle", options.edgeAngle);
    }

    return options;
}

// Returns the data and the vertex that each of its vertices copies, as the 32-bit numbers of a string that count from 0.
int MeshTools3DBinding::addBarycentrics(lua_State* L) {
    const MeshTools3D::BarycentricOptions options = readBarycentric(L, 2, {});
    MeshTools3D::WithBarycentrics made = MeshTools3D::addBarycentrics(lua::Userdata::check<MeshData3D>(L, 1), options);
    pushData(L, std::move(made.mesh));
    lua_pushlstring(L, reinterpret_cast<const char*>(made.sources.data()), made.sources.size() * sizeof(std::uint32_t));
    return 2;
}

// Lua counts the slots of the materials from 1.
int MeshTools3DBinding::addImpostorLevel(lua_State* L) {
    MeshData3D data = lua::Userdata::check<MeshData3D>(L, 1);
    float screenSize = 0.05F;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kImpostorFields})) {
        fields->read("screenSize", screenSize);
    }

    const std::uint32_t slot = haylen::graphics3d::Impostor3D::addLevel(data, screenSize);
    pushData(L, std::move(data));
    lua_pushinteger(L, static_cast<lua_Integer>(slot) + 1);
    return 2;
}

// Returns a list of `{position, normal, uv, triangle}`, whose triangles count from 1.
int MeshTools3DBinding::samplePoints(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    MeshTools3D::SampleOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSampleFields})) {
        fields->read("count", options.count);
        fields->read("seed", options.seed);
        fields->read("weights", options.weights);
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
    const lua::Options fields(L, 2, {kStrokeFields});
    MeshTools3D::Stroke stroke;
    fields.read("brush", stroke.brush);
    fields.read("center", stroke.center);
    fields.read("radius", stroke.radius);
    fields.read("strength", stroke.strength);
    fields.read("direction", stroke.direction);
    lua::Userdata::emplace<MeshTools3D::SculptUndo>(L, MeshTools3D::sculpt(data, stroke));
    return 1;
}

int MeshTools3DBinding::undo(lua_State* L) {
    MeshTools3D::undo(lua::Userdata::check<MeshData3D>(L, 1), lua::Userdata::check<MeshTools3D::SculptUndo>(L, 2));
    return 0;
}

// Takes the weights of the morph targets, the palette of the skin and the `SkinWeights3D` of a mesh whose joints live beside it, each optional.
int MeshTools3DBinding::pose(lua_State* L) {
    const auto weights = lua_isnoneornil(L, 2) ? std::vector<float>{} : lua::Stack::read<std::vector<float>>(L, 2);
    const auto palette = lua_isnoneornil(L, 3) ? std::vector<haylen::math::Mat4>{} : lua::Stack::read<std::vector<haylen::math::Mat4>>(L, 3);
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    if (!lua_isnoneornil(L, 4)) {
        return pushData(L, MeshTools3D::pose(data, weights, lua::Userdata::check<haylen::animation3d::SkinWeights3D>(L, 4), palette));
    }

    return pushData(L, MeshTools3D::pose(data, weights, palette));
}

int MeshTools3DBinding::unwrap(lua_State* L) {
    pushUnwrapped(L, shareUnwrapped(MeshTools3D::unwrap(lua::Userdata::check<MeshData3D>(L, 1), readUnwrap(L, 2, {}))));
    return 1;
}

// Returns `{cpu = bytes, gpu = bytes}`.
int MeshTools3DBinding::byteSize(lua_State* L) {
    const MeshTools3D::ByteSize size = MeshTools3D::getByteSize(lua::Userdata::check<MeshData3D>(L, 1));
    lua_createtable(L, 0, 2);
    setField(L, "cpu", static_cast<lua_Integer>(size.cpu));
    setField(L, "gpu", static_cast<lua_Integer>(size.gpu));
    return 1;
}

// Reads `{width, height, light}`, the light that `graphics.readTargetLightAsync` reads or that a script bakes, whose floats the tools change in place.
MeshTools3D::Lightmap MeshTools3DBinding::readLightmap(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLightmapFields});
    MeshTools3D::Lightmap lightmap;
    fields.read("width", lightmap.width);
    fields.read("height", lightmap.height);
    lua_getfield(L, index, "light");
    lightmap.texels = lua::Userdata::check<haylen::core::FloatBuffer>(L, -1).getValues();
    lua_pop(L, 1);
    return lightmap;
}

int MeshTools3DBinding::dilateLightmap(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    MeshTools3D::dilateLightmap(data, readLightmap(L, 2), static_cast<int>(luaL_optinteger(L, 3, 4)));
    return 0;
}

int MeshTools3DBinding::stitchLightmap(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    MeshTools3D::StitchOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kStitchFields})) {
        fields->read("iterations", options.iterations);
        fields->read("smoothingAngle", options.smoothingAngle);
    }

    MeshTools3D::stitchLightmap(data, readLightmap(L, 2), options);
    return 0;
}

// Returns the `Image` that the option `lightMap` of a material takes once it is a texture of linear values.
int MeshTools3DBinding::encodeLightmap(lua_State* L) {
    const MeshTools3D::Lightmap lightmap = readLightmap(L, 1);
    const auto range = static_cast<float>(luaL_optnumber(L, 2, 8.0));
    lua::Userdata::emplace<haylen::graphics::Image>(L, std::make_shared<haylen::graphics::Image>(MeshTools3D::encodeLightmap(lightmap.width, lightmap.height, lightmap.texels, range)));
    return 1;
}

int MeshTools3DBinding::mergeAsync(lua_State* L) {
    const auto work = std::make_shared<MergeWork>(MergeWork{.meshes = {}, .parts = readParts(L, 1)});
    for (MergePart& part : work->parts) {
        part.mesh = &work->meshes.try_emplace(part.mesh, *part.mesh).first->second;
    }

    lua::Promise::checkOptions(L, 2);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.mergeAsync", [work] { return mergeParts(work->parts); });
}

int MeshTools3DBinding::weldAsync(lua_State* L) {
    const MeshTools3D::WeldOptions options = readWeld(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.weldAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::weld(data, options); });
}

int MeshTools3DBinding::separateAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return lua::AsyncJob::run(L, 2, "meshTools.separateAsync", [data = lua::Userdata::check<MeshData3D>(L, 1)] { return shareAll(MeshTools3D::separate(data)); }, &pushList);
}

// Resolves with the simplified data alone, while `simplify` also returns the error it reached.
int MeshTools3DBinding::simplifyAsync(lua_State* L) {
    const MeshTools3D::SimplifyOptions options = readSimplify(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.simplifyAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::simplify(data, options).mesh; });
}

int MeshTools3DBinding::generateLodsAsync(lua_State* L) {
    const MeshTools3D::LodOptions options = readLods(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.generateLodsAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::generateLods(data, options); });
}

int MeshTools3DBinding::optimizeAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.optimizeAsync", [data = lua::Userdata::check<MeshData3D>(L, 1)] { return MeshTools3D::optimize(data); });
}

int MeshTools3DBinding::subdivideAsync(lua_State* L) {
    const Subdivide options = readSubdivide(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.subdivideAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::subdivide(data, options.scheme, options.iterations); });
}

int MeshTools3DBinding::tessellateAsync(lua_State* L) {
    const auto maxEdgeLength = static_cast<float>(luaL_checknumber(L, 2));
    lua::Promise::checkOptions(L, 3);
    return lua::AsyncJob::share<MeshData3D>(L, 3, "meshTools.tessellateAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), maxEdgeLength] { return MeshTools3D::tessellate(data, maxEdgeLength); });
}

// Resolves with the data alone, while `addBarycentrics` also returns the vertices that it copied.
int MeshTools3DBinding::addBarycentricsAsync(lua_State* L) {
    const MeshTools3D::BarycentricOptions options = readBarycentric(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.addBarycentricsAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return MeshTools3D::addBarycentrics(data, options).mesh; });
}

int MeshTools3DBinding::convexHullAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return lua::AsyncJob::share<MeshData3D>(L, 2, "meshTools.convexHullAsync", [points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1)] { return MeshTools3D::convexHull(points); });
}

int MeshTools3DBinding::bendAsync(lua_State* L) {
    const MeshTools3D::BendOptions options = readBend(L, 3, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<MeshData3D>(L, 3, "meshTools.bendAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), curve = lua::Userdata::check<haylen::math::Spline3D>(L, 2), options] { return MeshTools3D::bend(data, curve, options); });
}

int MeshTools3DBinding::unwrapAsync(lua_State* L) {
    const MeshTools3D::UnwrapOptions options = readUnwrap(L, 2, lua::Promise::kTieOptions);
    return lua::AsyncJob::run(L, 2, "meshTools.unwrapAsync", [data = lua::Userdata::check<MeshData3D>(L, 1), options] { return shareUnwrapped(MeshTools3D::unwrap(data, options)); }, &pushUnwrapped);
}

int MeshTools3DBinding::undoVertexCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<MeshTools3D::SculptUndo>(L, 1).vertices.size()));
    return 1;
}

void MeshTools3DBinding::install(lua_State* L) {
    lua::ClassBuilder<MeshTools3D::SculptUndo>(L).property("vertexCount", &lua::Binding::native<&undoVertexCount>).install();
}

void MeshTools3DBinding::push(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"merge", &lua::Binding::native<&merge>}, {"weld", &lua::Binding::native<&weld>}, {"deindex", &lua::Binding::native<&deindex>}, {"reindex", &lua::Binding::native<&reindex>}, {"splitSubmeshes", &lua::Binding::native<&splitSubmeshes>}, {"separate", &lua::Binding::native<&separate>}, {"stripToList", &lua::Binding::native<&stripToList>}, {"interleave", &lua::Binding::native<&interleave>}, {"simplify", &lua::Binding::native<&simplify>}, {"generateLods", &lua::Binding::native<&generateLods>}, {"optimize", &lua::Binding::native<&optimize>}, {"buildMeshlets", &lua::Binding::native<&buildMeshlets>}, {"subdivide", &lua::Binding::native<&subdivide>}, {"tessellate", &lua::Binding::native<&tessellate>}, {"addBarycentrics", &lua::Binding::native<&addBarycentrics>}, {"addImpostorLevel", &lua::Binding::native<&addImpostorLevel>}, {"samplePoints", &lua::Binding::native<&samplePoints>}, {"convexHull", &lua::Binding::native<&convexHull>}, {"bend", &lua::Binding::native<&bend>}, {"sculpt", &lua::Binding::native<&sculpt>}, {"undo", &lua::Binding::native<&undo>}, {"pose", &lua::Binding::native<&pose>}, {"unwrap", &lua::Binding::native<&unwrap>}, {"byteSize", &lua::Binding::native<&byteSize>}, {"dilateLightmap", &lua::Binding::native<&dilateLightmap>}, {"stitchLightmap", &lua::Binding::native<&stitchLightmap>}, {"encodeLightmap", &lua::Binding::native<&encodeLightmap>}, {"mergeAsync", &lua::Binding::native<&mergeAsync>}, {"weldAsync", &lua::Binding::native<&weldAsync>}, {"separateAsync", &lua::Binding::native<&separateAsync>}, {"simplifyAsync", &lua::Binding::native<&simplifyAsync>}, {"generateLodsAsync", &lua::Binding::native<&generateLodsAsync>}, {"optimizeAsync", &lua::Binding::native<&optimizeAsync>}, {"subdivideAsync", &lua::Binding::native<&subdivideAsync>}, {"tessellateAsync", &lua::Binding::native<&tessellateAsync>}, {"addBarycentricsAsync", &lua::Binding::native<&addBarycentricsAsync>}, {"convexHullAsync", &lua::Binding::native<&convexHullAsync>}, {"bendAsync", &lua::Binding::native<&bendAsync>}, {"unwrapAsync", &lua::Binding::native<&unwrapAsync>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
}

} // namespace haylen::lua::graphics3d
