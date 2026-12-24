#include "2d/graphics/MaterialBinding.hpp"

#include <lua.hpp>

#include <string_view>
#include <vector>

#include "graphics/ShaderValueBinding.hpp"

#include "haylen/2d/graphics/Material.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

// A transform of 2D fills a matrix, and every other value reads as the materials of 3D read it.
void MaterialBinding::setValue(lua_State* L, haylen::graphics2d::Material& material, int nameIndex, int valueIndex) {
    const auto name = lua::Stack::read<std::string_view>(L, nameIndex);
    if (const haylen::math::Transform2D* transform = lua::Userdata::test<haylen::math::Transform2D>(L, valueIndex)) {
        material.set(name, *transform);
        return;
    }

    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, valueIndex, material.getShader(), name);
    if (value.texture) {
        material.setTexture(name, value.image);
    } else {
        material.set(name, value.numbers);
    }
}

int MaterialBinding::newMaterial(lua_State* L) {
    haylen::graphics2d::Material material(lua::Stack::read<haylen::graphics::Shader>(L, 1));
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_pushnil(L);
        while (lua_next(L, 2) != 0) {
            luaL_argcheck(L, lua_type(L, -2) == LUA_TSTRING, 2, "uniform names must be strings");
            setValue(L, material, lua_gettop(L) - 1, lua_gettop(L));
            lua_pop(L, 1);
        }
    }

    lua::Userdata::emplace<haylen::graphics2d::Material>(L, std::move(material));
    return 1;
}

// Sets a uniform or texture with `material:set(name, value)`.
int MaterialBinding::set(lua_State* L) {
    setValue(L, lua::Userdata::check<haylen::graphics2d::Material>(L, 1), 2, 3);
    return 0;
}

int MaterialBinding::get(lua_State* L) {
    const haylen::graphics2d::Material& material = lua::Userdata::check<haylen::graphics2d::Material>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::graphics::Shader& shader = material.getShader();
    const bool texture = shader.findTexture(name) != nullptr;
    const std::vector<float> numbers = texture ? std::vector<float>() : material.get(name);
    lua::graphics::ShaderValueBinding::push(L, shader, name, texture ? material.getTexture(name) : haylen::graphics::Texture{}, numbers);
    return 1;
}

int MaterialBinding::shader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Material>(L, 1).getShader());
    return 1;
}

void MaterialBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::Material>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&shader>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics2d::Material>>).install();
}

} // namespace haylen::lua::graphics2d
