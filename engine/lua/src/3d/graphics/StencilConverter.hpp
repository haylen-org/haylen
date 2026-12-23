#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua {

// The stencil of a material crosses into Lua as `{compare, fail, depthFail, pass, reference, readMask, writeMask, backFaces}`, whose first four fields are those of the front faces and whose back faces are a table of the same four, and a field that a table leaves out keeps its default.
template <> struct Converter<haylen::graphics3d::Material3D::Stencil> {
    using Stencil = haylen::graphics3d::Material3D::Stencil;
    using Face = haylen::gpu::Device::StencilFace;

    static constexpr std::array<std::string_view, 4> kFaceFields{"compare", "fail", "depthFail", "pass"};
    static constexpr std::array<std::string_view, 4> kFields{"reference", "readMask", "writeMask", "backFaces"};

    static void push(lua_State* L, const Stencil& stencil) {
        lua_createtable(L, 0, static_cast<int>(kFaceFields.size() + kFields.size()));
        setFace(L, stencil.front);
        Stack::push(L, stencil.reference);
        lua_setfield(L, -2, "reference");
        Stack::push(L, stencil.readMask);
        lua_setfield(L, -2, "readMask");
        Stack::push(L, stencil.writeMask);
        lua_setfield(L, -2, "writeMask");
        if (stencil.back) {
            lua_createtable(L, 0, static_cast<int>(kFaceFields.size()));
            setFace(L, *stencil.back);
            lua_setfield(L, -2, "backFaces");
        }
    }

    static Stencil read(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const Options fields(L, index, {kFaceFields, kFields});
        Stencil stencil{.front = readFace(fields)};
        fields.read("reference", stencil.reference);
        fields.read("readMask", stencil.readMask);
        fields.read("writeMask", stencil.writeMask);
        if (fields.push("backFaces")) {
            Table::requireType(L, "backFaces", LUA_TTABLE);
            stencil.back = readFace(Options(L, -1, {kFaceFields}));
            lua_pop(L, 1);
        }

        return stencil;
    }

  private:
    // Sets the fields of a face in the table on the top of the stack.
    static void setFace(lua_State* L, const Face& face) {
        Stack::push(L, face.compare);
        lua_setfield(L, -2, "compare");
        Stack::push(L, face.fail);
        lua_setfield(L, -2, "fail");
        Stack::push(L, face.depthFail);
        lua_setfield(L, -2, "depthFail");
        Stack::push(L, face.pass);
        lua_setfield(L, -2, "pass");
    }

    static Face readFace(const Options& fields) {
        Face face;
        fields.read("compare", face.compare);
        fields.read("fail", face.fail);
        fields.read("depthFail", face.depthFail);
        fields.read("pass", face.pass);
        return face;
    }
};

} // namespace haylen::lua
