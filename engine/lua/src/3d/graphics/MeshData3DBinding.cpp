#include "3d/graphics/MeshData3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <utility>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Math.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;

int MeshData3DBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {Mesh3DBinding::kAttributeFields, Mesh3DBinding::kSkinFields, Mesh3DBinding::kDataFields});
    lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(Mesh3DBinding::readData(L, 1, fields)));
    return 1;
}

int MeshData3DBinding::copy(lua_State* L) {
    lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(lua::Userdata::check<MeshData3D>(L, 1)));
    return 1;
}

// Pushes the values of one attribute as a list of vectors or colors, one for each vertex, or nil for an attribute the data does not have.
int MeshData3DBinding::attribute(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto semantic = lua::Stack::read<MeshData3D::Semantic>(L, 2);
    if (!data.has(semantic)) {
        lua_pushnil(L);
        return 1;
    }

    switch (semantic) {
    case MeshData3D::Semantic::Position:
        lua::Stack::push(L, data.positions);
        break;
    case MeshData3D::Semantic::Normal:
        lua::Stack::push(L, data.normals);
        break;
    case MeshData3D::Semantic::Tangent:
        lua::Stack::push(L, data.tangents);
        break;
    case MeshData3D::Semantic::Uv0:
        lua::Stack::push(L, data.uv0);
        break;
    case MeshData3D::Semantic::Uv1:
        lua::Stack::push(L, data.uv1);
        break;
    case MeshData3D::Semantic::Color:
        lua::Stack::push(L, data.colors);
        break;
    case MeshData3D::Semantic::Barycentric:
        lua::Stack::push(L, data.barycentrics);
        break;
    case MeshData3D::Semantic::Weights:
        lua::Stack::push(L, data.weights);
        break;
    case MeshData3D::Semantic::Joints:
        lua_createtable(L, static_cast<int>(data.joints.size()), 0);
        for (std::size_t vertex = 0; vertex < data.joints.size(); ++vertex) {
            lua_createtable(L, 4, 0);
            for (std::size_t joint = 0; joint < 4; ++joint) {
                lua_pushinteger(L, data.joints[vertex][joint]);
                lua_rawseti(L, -2, static_cast<lua_Integer>(joint + 1));
            }
            lua_rawseti(L, -2, static_cast<lua_Integer>(vertex + 1));
        }
        break;
    }
    return 1;
}

int MeshData3DBinding::values(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto semantic = lua::Stack::read<MeshData3D::Semantic>(L, 2);
    if (!data.has(semantic)) {
        lua_pushnil(L);
        return 1;
    }

    const std::size_t components = MeshData3D::getComponentCount(semantic);
    const std::size_t count = data.getCount(semantic);
    const auto buffer = std::make_shared<haylen::core::FloatBuffer>(count * components);
    const std::span<float> numbers = buffer->getValues();
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        const std::array<float, 4> value = data.getValue(semantic, vertex);
        std::copy_n(value.begin(), components, numbers.begin() + static_cast<std::ptrdiff_t>(vertex * components));
    }

    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, buffer);
    return 1;
}

int MeshData3DBinding::setAttribute(lua_State* L) {
    MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto semantic = lua::Stack::read<MeshData3D::Semantic>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        data.setValues(semantic, {});
    } else if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 3)) {
        data.setValues(semantic, buffer->getValues());
    } else {
        Mesh3DBinding::readAttribute(L, 3, semantic, data);
    }
    return 0;
}

int MeshData3DBinding::indexView(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const std::size_t count = data.getIndexCount();
    varn::dataview::DataView view = varn::dataview::DataView::allocate(count * sizeof(std::uint32_t));
    for (std::size_t corner = 0; corner < count; ++corner) {
        const std::uint32_t vertex = data.getCorner(corner);
        std::memcpy(view.data() + corner * sizeof(vertex), &vertex, sizeof(vertex));
    }

    varn::dataview::DataViewModule::push(L, std::move(view));
    return 1;
}

int MeshData3DBinding::setIndices(lua_State* L) {
    MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto type = lua_isnoneornil(L, 3) ? haylen::gpu::Device::IndexType::Uint32 : lua::Stack::read<haylen::gpu::Device::IndexType>(L, 3);
    data.indices = Mesh3DBinding::readIndices(L, 2, type);
    return 0;
}

// The corners of the triangles, counting the vertices from 1.
int MeshData3DBinding::indices(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const std::size_t count = data.getIndexCount();
    lua_createtable(L, static_cast<int>(count), 0);
    for (std::size_t corner = 0; corner < count; ++corner) {
        lua_pushinteger(L, static_cast<lua_Integer>(data.getCorner(corner)) + 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(corner + 1));
    }
    return 1;
}

int MeshData3DBinding::has(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    lua_pushboolean(L, data.has(lua::Stack::read<MeshData3D::Semantic>(L, 2)) ? 1 : 0);
    return 1;
}

int MeshData3DBinding::submeshes(lua_State* L) {
    Mesh3DBinding::pushSubmeshes(L, lua::Userdata::check<MeshData3D>(L, 1).getSubmeshes());
    return 1;
}

int MeshData3DBinding::lods(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    lua_createtable(L, static_cast<int>(data.lods.size()), 0);
    for (std::size_t level = 0; level < data.lods.size(); ++level) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, data.lods[level].screenSize);
        lua_setfield(L, -2, "screenSize");
        lua::Stack::push(L, data.lods[level].error);
        lua_setfield(L, -2, "error");
        Mesh3DBinding::pushSubmeshes(L, data.lods[level].submeshes);
        lua_setfield(L, -2, "submeshes");
        lua_rawseti(L, -2, static_cast<lua_Integer>(level + 1));
    }
    return 1;
}

int MeshData3DBinding::box(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<MeshData3D>(L, 1).box);
    return 1;
}

int MeshData3DBinding::sphere(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<MeshData3D>(L, 1).sphere);
    return 1;
}

int MeshData3DBinding::morphTargetCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<MeshData3D>(L, 1).morphTargets.size()));
    return 1;
}

int MeshData3DBinding::generateNormals(lua_State* L) {
    MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    data.generateNormals(static_cast<float>(luaL_optnumber(L, 2, haylen::math::Math::kPi)));
    return 0;
}

int MeshData3DBinding::generateTangents(lua_State* L) {
    lua::Userdata::check<MeshData3D>(L, 1).generateTangents();
    return 0;
}

int MeshData3DBinding::displace(lua_State* L) {
    MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const haylen::graphics::Image& heights = lua::Userdata::check<haylen::graphics::Image>(L, 2);
    MeshData3D::Displacement options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kDisplacementFields})) {
        fields->read("scale", options.scale);
        fields->read("midlevel", options.midlevel);
        fields->read("texCoord", options.texCoord);
    }

    data.displace(heights, options);
    return 0;
}

int MeshData3DBinding::removeDegenerateTriangles(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<MeshData3D>(L, 1).removeDegenerateTriangles()));
    return 1;
}

int MeshData3DBinding::recomputeBounds(lua_State* L) {
    lua::Userdata::check<MeshData3D>(L, 1).recomputeBounds();
    return 0;
}

void MeshData3DBinding::install(lua_State* L) {
    lua::ClassBuilder<MeshData3D>(L).property("vertexCount", &lua::Binding::method<&MeshData3D::getVertexCount>).property("indexCount", &lua::Binding::method<&MeshData3D::getIndexCount>).property("morphTargetCount", &lua::Binding::native<&morphTargetCount>).property("submeshes", &lua::Binding::native<&submeshes>).property("lods", &lua::Binding::native<&lods>).property("box", &lua::Binding::native<&box>).property("sphere", &lua::Binding::native<&sphere>).function("copy", &lua::Binding::native<&copy>).function("attribute", &lua::Binding::native<&attribute>).function("values", &lua::Binding::native<&values>).function("setAttribute", &lua::Binding::native<&setAttribute>).function("indices", &lua::Binding::native<&indices>).function("indexView", &lua::Binding::native<&indexView>).function("setIndices", &lua::Binding::native<&setIndices>).function("has", &lua::Binding::native<&has>).function("generateNormals", &lua::Binding::native<&generateNormals>).function("generateTangents", &lua::Binding::native<&generateTangents>).function("displace", &lua::Binding::native<&displace>).function("removeDegenerateTriangles", &lua::Binding::native<&removeDegenerateTriangles>).function("recomputeBounds", &lua::Binding::native<&recomputeBounds>).install();
}

} // namespace haylen::lua::graphics3d
