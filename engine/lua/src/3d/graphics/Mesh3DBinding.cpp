#include "3d/graphics/Mesh3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::MeshData3D;

// Reads the data, cleans and completes it as the options ask and makes the mesh on the GPU device of the app.
int Mesh3DBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kAttributeFields, kMeshFields});

    MeshData3D data;
    readVertices(L, 1, data);

    Mesh3D::Options options;
    lua::Table::readField(L, 1, "dynamic", options.dynamic);
    lua::Table::readField(L, 1, "layout", options.layout);
    std::optional<gpu::Device::IndexType> indexType;
    lua::Table::readField(L, 1, "indexType", indexType);
    options.indexType = indexType;
    std::string label;
    lua::Table::readField(L, 1, "label", label);
    options.label = label;

    lua_getfield(L, 1, "indices");
    if (!lua_isnil(L, -1)) {
        data.indices = readIndices(L, lua_gettop(L), indexType.value_or(gpu::Device::IndexType::UInt32));
    }

    lua_getfield(L, 1, "submeshes");
    if (!lua_isnil(L, -1)) {
        data.submeshes = readSubmeshes(L, lua_gettop(L));
    }

    lua_getfield(L, 1, "lods");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        const int lods = lua_gettop(L);
        for (lua_Integer level = 1; level <= static_cast<lua_Integer>(lua_rawlen(L, lods)); ++level) {
            lua_rawgeti(L, lods, level);
            lua::Table::requireItemType(L, "lods", level, LUA_TTABLE);
            lua::Table::checkFields(L, -1, {kLodFields});
            MeshData3D::Lod lod;
            lua::Table::readField(L, -1, "screenSize", lod.screenSize);
            lua_getfield(L, -1, "submeshes");
            lod.submeshes = readSubmeshes(L, lua_gettop(L));
            data.lods.push_back(std::move(lod));
            lua_pop(L, 2);
        }
    }

    lua_pop(L, 3);

    bool removeDegenerate = false;
    lua::Table::readField(L, 1, "removeDegenerateTriangles", removeDegenerate);
    if (removeDegenerate) {
        data.removeDegenerateTriangles();
    }

    std::optional<float> smoothingAngle;
    lua::Table::readField(L, 1, "generateNormals", smoothingAngle);
    if (smoothingAngle) {
        data.generateNormals(*smoothingAngle);
    }

    bool tangents = false;
    lua::Table::readField(L, 1, "generateTangents", tangents);
    if (tangents) {
        data.generateTangents();
    }

    Mesh3D mesh = Mesh3D::create(lua::Runtime::getEngine(L).getGraphics(), data, options);
    lua_getfield(L, 1, "drawRange");
    if (!lua_isnil(L, -1)) {
        mesh.setDrawRange(readDrawRange(L, lua_gettop(L)));
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<Mesh3D>(L, std::move(mesh));
    return 1;
}

void Mesh3DBinding::readVertices(lua_State* L, int index, MeshData3D& data) {
    for (std::size_t attribute = 0; attribute < kAttributeFields.size(); ++attribute) {
        lua_getfield(L, index, kAttributeFields[attribute].data());
        if (!lua_isnil(L, -1)) {
            readAttribute(L, lua_gettop(L), kSemantics[attribute], data);
        }

        lua_pop(L, 1);
    }

    lua_getfield(L, index, "vertices");
    if (!lua_isnil(L, -1)) {
        readInterleaved(L, lua_gettop(L), data);
    }

    lua_pop(L, 1);
}

// A list holds one vector or color for each vertex, and bytes hold the floats of every vertex one after another.
void Mesh3DBinding::readAttribute(lua_State* L, int value, MeshData3D::Semantic semantic, MeshData3D& data) {
    if (!lua_istable(L, value)) {
        const std::string_view bytes = lua::TypeConverter::readBytes(L, value);
        const MeshData3D::VertexStream stream{.semantic = semantic, .offset = 0};
        data.readVertices(std::as_bytes(std::span(bytes.data(), bytes.size())), MeshData3D::getValueSize(semantic), std::span(&stream, 1));
        return;
    }

    switch (semantic) {
    case MeshData3D::Semantic::Position:
        lua::Stack::readInto(L, value, data.positions);
        return;
    case MeshData3D::Semantic::Normal:
        lua::Stack::readInto(L, value, data.normals);
        return;
    case MeshData3D::Semantic::Tangent:
        lua::Stack::readInto(L, value, data.tangents);
        return;
    case MeshData3D::Semantic::Uv0:
        lua::Stack::readInto(L, value, data.uv0);
        return;
    case MeshData3D::Semantic::Uv1:
        lua::Stack::readInto(L, value, data.uv1);
        return;
    case MeshData3D::Semantic::Color:
        lua::Stack::readInto(L, value, data.colors);
        return;
    case MeshData3D::Semantic::Joints:
    case MeshData3D::Semantic::Weights:
        return;
    }
}

// Reads `{data = bytes, stride = bytes, attributes = {position = offset, ...}}`, whose attributes name the offsets in bytes of the attributes in each vertex.
void Mesh3DBinding::readInterleaved(lua_State* L, int value, MeshData3D& data) {
    luaL_checktype(L, value, LUA_TTABLE);
    lua::Table::checkFields(L, value, {kVerticesFields});
    std::size_t stride = 0;
    lua::Table::readField(L, value, "stride", stride);

    std::vector<MeshData3D::VertexStream> streams;
    lua_getfield(L, value, "attributes");
    luaL_checktype(L, -1, LUA_TTABLE);
    for (std::size_t attribute = 0; attribute < kSemantics.size(); ++attribute) {
        const std::string_view name = core::EnumNames<MeshData3D::Semantic>::name(kSemantics[attribute]);
        std::optional<std::size_t> offset;
        lua::Table::readField(L, -1, name.data(), offset);
        if (offset) {
            streams.push_back({.semantic = kSemantics[attribute], .offset = *offset});
        }
    }

    lua_pop(L, 1);
    lua_getfield(L, value, "data");
    const std::string_view bytes = lua::TypeConverter::readBytes(L, -1);
    data.readVertices(std::as_bytes(std::span(bytes.data(), bytes.size())), stride, streams);
    lua_pop(L, 1);
}

std::vector<std::uint32_t> Mesh3DBinding::readIndices(lua_State* L, int value, gpu::Device::IndexType type) {
    MeshData3D read;
    if (!lua_istable(L, value)) {
        const std::string_view bytes = lua::TypeConverter::readBytes(L, value);
        read.readIndices(std::as_bytes(std::span(bytes.data(), bytes.size())), type);
        return read.indices;
    }

    std::vector<lua_Integer> listed;
    lua::Stack::readInto(L, value, listed);
    read.indices.reserve(listed.size());
    for (const lua_Integer index : listed) {
        if (index < 1 || index > static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max())) {
            throw std::invalid_argument("A list of the indices of a mesh counts its vertices from 1.");
        }

        read.indices.push_back(static_cast<std::uint32_t>(index - 1));
    }

    return read.indices;
}

// A submesh of Lua counts its first index and its material slot from 1.
std::vector<MeshData3D::Submesh> Mesh3DBinding::readSubmeshes(lua_State* L, int value) {
    luaL_checktype(L, value, LUA_TTABLE);
    std::vector<MeshData3D::Submesh> submeshes;
    for (lua_Integer place = 1; place <= static_cast<lua_Integer>(lua_rawlen(L, value)); ++place) {
        lua_rawgeti(L, value, place);
        lua::Table::requireItemType(L, "submeshes", place, LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kSubmeshFields});
        std::uint32_t first = 1;
        std::uint32_t count = 0;
        std::uint32_t material = 1;
        lua::Table::readField(L, -1, "firstIndex", first);
        lua::Table::readField(L, -1, "indexCount", count);
        lua::Table::readField(L, -1, "material", material);
        if (first < 1 || material < 1) {
            throw std::invalid_argument("A submesh of a mesh counts its first index and its material slot from 1.");
        }

        submeshes.push_back({.firstIndex = first - 1, .indexCount = count, .material = material - 1});
        lua_pop(L, 1);
    }

    return submeshes;
}

Mesh3D::DrawRange Mesh3DBinding::readDrawRange(lua_State* L, int value) {
    luaL_checktype(L, value, LUA_TTABLE);
    lua::Table::checkFields(L, value, {kDrawRangeFields});
    std::uint32_t first = 1;
    std::uint32_t count = 0;
    lua::Table::readField(L, value, "firstIndex", first);
    lua::Table::readField(L, value, "indexCount", count);
    if (first < 1) {
        throw std::invalid_argument("The draw range of a mesh counts its first index from 1.");
    }

    return {.firstIndex = first - 1, .indexCount = count};
}

void Mesh3DBinding::pushSubmeshes(lua_State* L, std::span<const MeshData3D::Submesh> submeshes) {
    lua_createtable(L, static_cast<int>(submeshes.size()), 0);
    for (std::size_t place = 0; place < submeshes.size(); ++place) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, submeshes[place].firstIndex + 1);
        lua_setfield(L, -2, "firstIndex");
        lua::Stack::push(L, submeshes[place].indexCount);
        lua_setfield(L, -2, "indexCount");
        lua::Stack::push(L, submeshes[place].material + 1);
        lua_setfield(L, -2, "material");
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }
}

int Mesh3DBinding::getAttributes(lua_State* L) {
    const std::span<const Mesh3D::Attribute> attributes = lua::Userdata::check<Mesh3D>(L, 1).getAttributes();
    lua_createtable(L, static_cast<int>(attributes.size()), 0);
    for (std::size_t place = 0; place < attributes.size(); ++place) {
        lua::Stack::push(L, attributes[place].semantic);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int Mesh3DBinding::getSubmeshes(lua_State* L) {
    pushSubmeshes(L, lua::Userdata::check<Mesh3D>(L, 1).getSubmeshes());
    return 1;
}

int Mesh3DBinding::getLods(lua_State* L) {
    const std::span<const MeshData3D::Lod> lods = lua::Userdata::check<Mesh3D>(L, 1).getLods();
    lua_createtable(L, static_cast<int>(lods.size()), 0);
    for (std::size_t level = 0; level < lods.size(); ++level) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, lods[level].screenSize);
        lua_setfield(L, -2, "screenSize");
        pushSubmeshes(L, lods[level].submeshes);
        lua_setfield(L, -2, "submeshes");
        lua_rawseti(L, -2, static_cast<lua_Integer>(level + 1));
    }

    return 1;
}

int Mesh3DBinding::getDrawRange(lua_State* L) {
    const std::optional<Mesh3D::DrawRange>& range = lua::Userdata::check<Mesh3D>(L, 1).getDrawRange();
    if (!range) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, range->firstIndex + 1);
    lua_setfield(L, -2, "firstIndex");
    lua::Stack::push(L, range->indexCount);
    lua_setfield(L, -2, "indexCount");
    return 1;
}

int Mesh3DBinding::setDrawRange(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    mesh.setDrawRange(lua_isnil(L, 3) ? std::nullopt : std::optional(readDrawRange(L, 3)));
    return 0;
}

// Takes `updateVertices({positions = ..., first = 1})` with the attributes of the mesh for the vertices from `first`, counted from 1.
int Mesh3DBinding::updateVertices(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kAttributeFields, kUpdateFields});
    MeshData3D data;
    readVertices(L, 2, data);
    std::uint32_t first = 1;
    lua::Table::readField(L, 2, "first", first);
    if (first < 1) {
        throw std::invalid_argument("An update of the vertices of a mesh counts its first vertex from 1.");
    }

    mesh.updateVertices(lua::Runtime::getEngine(L).getGraphics(), data, first - 1);
    return 0;
}

// Takes `updateIndices(indices, first)`, with the place of the first index counted from 1 and indices as `newMesh` takes them, in the size of the indices of the mesh.
int Mesh3DBinding::updateIndices(lua_State* L) {
    Mesh3D& mesh = lua::Userdata::check<Mesh3D>(L, 1);
    const std::vector<std::uint32_t> indices = readIndices(L, 2, mesh.getIndexType());
    const auto first = lua::Stack::read<std::optional<std::uint32_t>>(L, 3).value_or(1);
    if (first < 1) {
        throw std::invalid_argument("An update of the indices of a mesh counts its first index from 1.");
    }

    mesh.updateIndices(lua::Runtime::getEngine(L).getGraphics(), indices, first - 1);
    return 0;
}

void Mesh3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Mesh3D>(L).property("vertexCount", &lua::Binding::method<&Mesh3D::getVertexCount>).property("indexCount", &lua::Binding::method<&Mesh3D::getIndexCount>).property("indexType", &lua::Binding::method<&Mesh3D::getIndexType>).property("layout", &lua::Binding::method<&Mesh3D::getLayout>).property("dynamic", &lua::Binding::method<&Mesh3D::isDynamic>).property("attributes", &lua::Binding::native<&getAttributes>).property("submeshes", &lua::Binding::native<&getSubmeshes>).property("lods", &lua::Binding::native<&getLods>).property("box", &lua::Binding::method<&Mesh3D::getBox>).property("sphere", &lua::Binding::method<&Mesh3D::getSphere>).property("drawRange", &lua::Binding::native<&getDrawRange>, &lua::Binding::native<&setDrawRange>).method<&Mesh3D::setBounds>("setBounds").function("updateVertices", &lua::Binding::native<&updateVertices>).function("updateIndices", &lua::Binding::native<&updateIndices>).install();
}

} // namespace haylen::lua::graphics3d
