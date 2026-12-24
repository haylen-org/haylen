#include "graphics/ShaderValueBinding.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::lua::graphics {

const haylen::graphics::Shader::Uniform& ShaderValueBinding::findUniform(const haylen::graphics::Shader& shader, std::string_view name) {
    const haylen::graphics::Shader::Uniform* uniform = shader.findUniform(name);
    if (uniform == nullptr) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no uniform named \"{}\".", shader.getName(), name));
    }

    return *uniform;
}

ShaderValueBinding::Value ShaderValueBinding::read(lua_State* L, int index, const haylen::graphics::Shader& shader, std::string_view name) {
    if (shader.findTexture(name) != nullptr) {
        return {.texture = true, .image = lua_isnil(L, index) ? haylen::graphics::Texture{} : lua::Stack::read<haylen::graphics::Texture>(L, index)};
    }

    const haylen::graphics::Shader::Uniform& uniform = findUniform(shader, name);
    Value value = readNumbers(L, index);
    if (value.color && uniform.type == haylen::graphics::Shader::UniformType::Vec3) {
        value.numbers = value.numbers.first(3);
    }

    return value;
}

ShaderValueBinding::Value ShaderValueBinding::readNumbers(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        fixed[0] = lua::Stack::read<float>(L, index);
        return {.numbers = std::span(fixed).first(1)};
    }

    if (const haylen::math::Mat4* matrix = lua::Userdata::test<haylen::math::Mat4>(L, index)) {
        std::ranges::copy(matrix->values, fixed.begin());
        return {.numbers = std::span(fixed)};
    }

    const int size = getVectorSize(L, index);
    if (size == 4) {
        const auto vector = lua::Stack::read<haylen::math::Vec4>(L, index);
        fixed = {vector.x, vector.y, vector.z, vector.w};
        return {.numbers = std::span(fixed).first(4)};
    }

    if (size == 3) {
        const auto vector = lua::Stack::read<haylen::math::Vec3>(L, index);
        fixed = {vector.x, vector.y, vector.z};
        return {.numbers = std::span(fixed).first(3)};
    }

    if (size == 2) {
        const auto vector = lua::Stack::read<haylen::math::Vec2>(L, index);
        fixed = {vector.x, vector.y};
        return {.numbers = std::span(fixed).first(2)};
    }

    if (lua_type(L, index) == LUA_TTABLE && lua_rawlen(L, index) > 0) {
        lua::Stack::readInto(L, index, scratch);
        return {.numbers = scratch};
    }

    const auto color = lua::Stack::read<haylen::math::Color>(L, index);
    fixed = {color.r, color.g, color.b, color.a};
    return {.numbers = std::span(fixed).first(4), .color = true};
}

int ShaderValueBinding::getVectorSize(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::math::Vec4>(L, index) != nullptr) {
        return 4;
    }

    if (lua::Userdata::test<haylen::math::Vec3>(L, index) != nullptr) {
        return 3;
    }

    if (lua::Userdata::test<haylen::math::Vec2>(L, index) != nullptr) {
        return 2;
    }

    const int table = lua_absindex(L, index);
    if (lua_type(L, table) != LUA_TTABLE || lua_rawlen(L, table) > 0) {
        return 0;
    }

    int size = 0;
    for (const char* const field : {"x", "y", "z", "w"}) {
        const bool holds = lua_getfield(L, table, field) != LUA_TNIL;
        lua_pop(L, 1);
        if (!holds) {
            break;
        }

        ++size;
    }

    return size >= 2 ? size : 0;
}

void ShaderValueBinding::push(lua_State* L, const haylen::graphics::Shader& shader, std::string_view name, const haylen::graphics::Texture& image, std::span<const float> numbers) {
    using Type = haylen::graphics::Shader::UniformType;
    if (shader.findTexture(name) != nullptr) {
        if (!image.isValid()) {
            lua_pushnil(L);
            return;
        }

        lua::Stack::push(L, image);
        return;
    }

    const haylen::graphics::Shader::Uniform& uniform = findUniform(shader, name);
    if (uniform.count == 1) {
        switch (uniform.type) {
        case Type::Float:
            lua::Stack::push(L, numbers[0]);
            return;
        case Type::Int:
            lua::Stack::push(L, static_cast<lua_Integer>(numbers[0]));
            return;
        case Type::Vec2:
        case Type::IVec2:
            lua::Stack::push(L, haylen::math::Vec2{numbers[0], numbers[1]});
            return;
        case Type::Vec3:
        case Type::IVec3:
            lua::Stack::push(L, haylen::math::Vec3{numbers[0], numbers[1], numbers[2]});
            return;
        case Type::Vec4:
            lua::Stack::push(L, haylen::math::Color{numbers[0], numbers[1], numbers[2], numbers[3]});
            return;
        case Type::IVec4:
        case Type::Mat4:
            break;
        }
    }

    lua_createtable(L, static_cast<int>(numbers.size()), 0);
    for (std::size_t index = 0; index < numbers.size(); ++index) {
        lua_pushnumber(L, numbers[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void ShaderValueBinding::readValues(lua_State* L, int index, const haylen::graphics::Shader& shader, haylen::graphics::ShaderValues& values, std::span<const std::string_view> skipped) {
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("Option tables only accept string keys.");
        }

        const std::string_view name = lua_tostring(L, -2);
        if (std::ranges::find(skipped, name) == skipped.end()) {
            const Value value = read(L, -1, shader, name);
            if (value.texture) {
                values.setTexture(shader, name, value.image);
            } else {
                values.set(shader, name, value.numbers);
            }
        }

        lua_pop(L, 1);
    }
}

void ShaderValueBinding::push(lua_State* L, const haylen::graphics::Shader& shader, const haylen::graphics::ShaderValues& values, std::string_view name) {
    const bool texture = shader.findTexture(name) != nullptr;
    const std::vector<float> numbers = texture ? std::vector<float>() : values.get(shader, name);
    push(L, shader, name, texture ? values.getTexture(shader, name) : haylen::graphics::Texture{}, numbers);
}

} // namespace haylen::lua::graphics
