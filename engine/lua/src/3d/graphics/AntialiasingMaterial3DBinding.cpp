#include "3d/graphics/AntialiasingMaterial3DBinding.hpp"

#include <lua.hpp>

#include <memory>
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
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::AntialiasingMaterial3D;

// The options table holds the values of the uniforms of the shader next to `passes` and `jitter`, so the names of the uniforms are its other keys.
int AntialiasingMaterial3DBinding::create(lua_State* L) {
    AntialiasingMaterial3D::Options options{.shader = lua::Stack::read<haylen::graphics::Shader>(L, 1)};
    const bool hasOptions = !lua_isnoneornil(L, 2);
    if (hasOptions) {
        luaL_checktype(L, 2, LUA_TTABLE);
        options.passes = PostMaterial3DBinding::readPasses(L, 2);
        lua::Options::unchecked(L, 2).read("jitter", options.jitter);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto material = std::make_shared<AntialiasingMaterial3D>(engine.getGraphics(), std::move(options));
    if (hasOptions) {
        haylen::graphics::ShaderValues values;
        lua::graphics::ShaderValueBinding::readValues(L, 2, material->getOptions().shader, values, kOptionFields);
        material->setValues(std::move(values));
    }

    lua::Userdata::emplace<AntialiasingMaterial3D>(L, std::move(material));
    return 1;
}

int AntialiasingMaterial3DBinding::set(lua_State* L) {
    AntialiasingMaterial3D& material = lua::Userdata::check<AntialiasingMaterial3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, 3, material.getOptions().shader, name);
    if (value.texture) {
        material.setTexture(name, value.image);
    } else {
        material.set(name, value.numbers);
    }

    return 0;
}

int AntialiasingMaterial3DBinding::get(lua_State* L) {
    const AntialiasingMaterial3D& material = lua::Userdata::check<AntialiasingMaterial3D>(L, 1);
    lua::graphics::ShaderValueBinding::push(L, material.getOptions().shader, material.getValues(), lua::Stack::read<std::string_view>(L, 2));
    return 1;
}

int AntialiasingMaterial3DBinding::getShader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AntialiasingMaterial3D>(L, 1).getOptions().shader);
    return 1;
}

void AntialiasingMaterial3DBinding::install(lua_State* L) {
    lua::ClassBuilder<AntialiasingMaterial3D>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&getShader>).named(&lua::Binding::native<&get>, &lua::Binding::native<&set>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<AntialiasingMaterial3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<AntialiasingMaterial3D>>).install();
}

} // namespace haylen::lua::graphics3d
