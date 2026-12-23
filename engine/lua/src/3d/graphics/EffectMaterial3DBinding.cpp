#include "3d/graphics/EffectMaterial3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "3d/graphics/PostMaterial3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "graphics/ShaderValueBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::EffectMaterial3D;

std::optional<haylen::graphics3d::Denoiser3D::Options> EffectMaterial3DBinding::readDenoise(lua_State* L, int index) {
    lua_getfield(L, index, "denoise");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return std::nullopt;
    }

    lua::Table::requireType(L, "denoise", LUA_TTABLE);
    const lua::Options fields(L, lua_absindex(L, -1), {kDenoiseFields});
    haylen::graphics3d::Denoiser3D::Options denoise;
    fields.read("followsRoughness", denoise.followsRoughness);
    fields.read("history", denoise.history);
    fields.read("spatialPasses", denoise.spatialPasses);
    lua_pop(L, 1);
    return denoise;
}

// The options table holds the values of the uniforms of the shader next to `output`, `passes` and `denoise`, so the names of the uniforms are its other keys.
int EffectMaterial3DBinding::create(lua_State* L) {
    EffectMaterial3D::Options options{.shader = lua::Stack::read<haylen::graphics::Shader>(L, 1)};
    const bool hasOptions = !lua_isnoneornil(L, 2);
    if (hasOptions) {
        luaL_checktype(L, 2, LUA_TTABLE);
        options.passes = PostMaterial3DBinding::readPasses(L, 2);
        options.denoise = readDenoise(L, 2);
        lua::Options::unchecked(L, 2).read("output", options.output);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto material = std::make_shared<EffectMaterial3D>(engine.getGraphics(), std::move(options));
    if (hasOptions) {
        haylen::graphics::ShaderValues values;
        lua::graphics::ShaderValueBinding::readValues(L, 2, material->getOptions().shader, values, kOptionFields);
        material->setValues(std::move(values));
    }

    lua::Userdata::emplace<EffectMaterial3D>(L, std::move(material));
    return 1;
}

int EffectMaterial3DBinding::set(lua_State* L) {
    EffectMaterial3D& material = lua::Userdata::check<EffectMaterial3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, 3, material.getOptions().shader, name);
    if (value.texture) {
        material.setTexture(name, value.image);
    } else {
        material.set(name, value.numbers);
    }

    return 0;
}

int EffectMaterial3DBinding::get(lua_State* L) {
    const EffectMaterial3D& material = lua::Userdata::check<EffectMaterial3D>(L, 1);
    lua::graphics::ShaderValueBinding::push(L, material.getOptions().shader, material.getValues(), lua::Stack::read<std::string_view>(L, 2));
    return 1;
}

int EffectMaterial3DBinding::getShader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EffectMaterial3D>(L, 1).getOptions().shader);
    return 1;
}

void EffectMaterial3DBinding::install(lua_State* L) {
    lua::ClassBuilder<EffectMaterial3D>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&getShader>).named(&lua::Binding::native<&get>, &lua::Binding::native<&set>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<EffectMaterial3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<EffectMaterial3D>>).install();
}

} // namespace haylen::lua::graphics3d
