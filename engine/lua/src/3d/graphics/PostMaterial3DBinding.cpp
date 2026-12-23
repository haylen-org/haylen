#include "3d/graphics/PostMaterial3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "graphics/ShaderValueBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::PostMaterial3D;

void PostMaterial3DBinding::readValues(lua_State* L, int index, const haylen::graphics::Shader& shader, haylen::graphics::ShaderValues& values, std::span<const std::string_view> skipped) {
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("Option tables only accept string keys.");
        }

        const std::string_view name = lua_tostring(L, -2);
        if (std::ranges::find(skipped, name) == skipped.end()) {
            const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, -1, shader, name);
            if (value.texture) {
                values.setTexture(shader, name, value.image);
            } else {
                values.set(shader, name, value.numbers);
            }
        }

        lua_pop(L, 1);
    }
}

std::vector<PostMaterial3D::Pass> PostMaterial3DBinding::readPasses(lua_State* L, int index) {
    std::vector<PostMaterial3D::Pass> passes;
    lua_getfield(L, index, "passes");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return passes;
    }

    lua::Table::requireType(L, "passes", LUA_TTABLE);
    const lua_Integer count = luaL_len(L, -1);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_geti(L, -1, item);
        lua::Table::requireItemType(L, "passes", item, LUA_TTABLE);
        const int entry = lua_absindex(L, -1);
        const lua::Options fields(L, entry, {kPassFields});
        PostMaterial3D::Pass& pass = passes.emplace_back();
        fields.read("features", pass.features);
        fields.read("scale", pass.scale);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return passes;
}

// The options table holds the values of the uniforms of the shader next to `stage` and `passes`, so the names of the uniforms are its other keys.
int PostMaterial3DBinding::create(lua_State* L) {
    PostMaterial3D::Options options{.shader = lua::Stack::read<haylen::graphics::Shader>(L, 1)};
    const bool hasOptions = !lua_isnoneornil(L, 2);
    if (hasOptions) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Options::unchecked(L, 2).read("stage", options.stage);
        options.passes = readPasses(L, 2);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto material = std::make_shared<PostMaterial3D>(engine.getGraphics(), std::move(options));
    if (hasOptions) {
        haylen::graphics::ShaderValues values;
        readValues(L, 2, material->getOptions().shader, values, kOptionFields);
        material->setValues(std::move(values));
    }

    lua::Userdata::emplace<PostMaterial3D>(L, std::move(material));
    return 1;
}

PostMaterial3D::Settings PostMaterial3DBinding::readSettings(lua_State* L, int index, const PostMaterial3D& material) {
    PostMaterial3D::Settings settings{.shader = material.getOptions().shader, .values = material.getValues()};
    if (lua_isnoneornil(L, index)) {
        return settings;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    readValues(L, index, settings.shader, settings.values, std::span<const std::string_view>());
    return settings;
}

void PostMaterial3DBinding::pushValue(lua_State* L, const haylen::graphics::Shader& shader, const haylen::graphics::ShaderValues& values, std::string_view name) {
    const bool texture = shader.findTexture(name) != nullptr;
    const std::vector<float> numbers = texture ? std::vector<float>() : values.get(shader, name);
    lua::graphics::ShaderValueBinding::push(L, shader, name, texture ? values.getTexture(shader, name) : haylen::graphics::Texture{}, numbers);
}

void PostMaterial3DBinding::pushSettings(lua_State* L, const PostMaterial3D::Settings& settings) {
    const haylen::graphics::Shader& shader = settings.shader;
    lua_createtable(L, 0, static_cast<int>(shader.getUniforms().size() + shader.getTextures().size()));
    for (const haylen::graphics::Shader::Uniform& uniform : shader.getUniforms()) {
        pushValue(L, shader, settings.values, uniform.name);
        lua_setfield(L, -2, uniform.name.c_str());
    }

    for (const haylen::graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        pushValue(L, shader, settings.values, texture.name);
        lua_setfield(L, -2, texture.name.c_str());
    }
}

int PostMaterial3DBinding::set(lua_State* L) {
    PostMaterial3D& material = lua::Userdata::check<PostMaterial3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, 3, material.getOptions().shader, name);
    if (value.texture) {
        material.setTexture(name, value.image);
    } else {
        material.set(name, value.numbers);
    }

    return 0;
}

int PostMaterial3DBinding::get(lua_State* L) {
    const PostMaterial3D& material = lua::Userdata::check<PostMaterial3D>(L, 1);
    pushValue(L, material.getOptions().shader, material.getValues(), lua::Stack::read<std::string_view>(L, 2));
    return 1;
}

int PostMaterial3DBinding::getShader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<PostMaterial3D>(L, 1).getOptions().shader);
    return 1;
}

int PostMaterial3DBinding::getStage(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<PostMaterial3D>(L, 1).getStage());
    return 1;
}

void PostMaterial3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<PostMaterial3D, PostMaterial3D::Settings, &readSettings, &pushSettings>(L);
    lua::ClassBuilder<PostMaterial3D>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&getShader>).property("stage", &lua::Binding::native<&getStage>).named(&lua::Binding::native<&get>, &lua::Binding::native<&set>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<PostMaterial3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<PostMaterial3D>>).install();
}

} // namespace haylen::lua::graphics3d
