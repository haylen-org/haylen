#include "3d/particles/VectorField3DBinding.hpp"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/spatial/MeshBvh3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::VectorField3D;

int VectorField3DBinding::newVectorField(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    VectorField3D::Options options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("depth", options.depth);
    fields.read("area", options.area);
    const bool hasValues = fields.push("values");
    const int values = lua_gettop(L);
    const bool hasSample = fields.push("sample");
    const int sample = lua_gettop(L);
    if (hasValues == hasSample) {
        throw std::invalid_argument("A vector field takes its vectors from \"values\" or from the function \"sample\", one of the two.");
    }

    if (hasSample) {
        luaL_checktype(L, sample, LUA_TFUNCTION);
        // clang-format off
        const auto read = [L, sample](haylen::math::Vec3 point) {
            lua_pushvalue(L, sample);
            lua::Stack::push(L, point.x);
            lua::Stack::push(L, point.y);
            lua::Stack::push(L, point.z);
            lua::Runtime::protectedCall(L, 3, 3);
            const haylen::math::Vec3 vector{
                lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -3)),
                lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -2)),
                lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -1)),
            };
            lua_pop(L, 3);
            return vector;
        };
        // clang-format on
        lua::Userdata::emplace<VectorField3D>(L, std::make_shared<VectorField3D>(options, read));
        return 1;
    }

    const std::vector<float> numbers = lua::spatial3d::MeshBvh3DBinding::readPositions(L, values);
    if (numbers.size() % 3 != 0) {
        throw std::invalid_argument("The values of a vector field hold three numbers for each sample.");
    }

    std::vector<haylen::math::Vec3> vectors;
    vectors.reserve(numbers.size() / 3);
    for (std::size_t first = 0; first < numbers.size(); first += 3) {
        vectors.push_back({numbers[first], numbers[first + 1], numbers[first + 2]});
    }

    lua::Userdata::emplace<VectorField3D>(L, std::make_shared<VectorField3D>(options, std::move(vectors)));
    return 1;
}

int VectorField3DBinding::valueAt(lua_State* L) {
    const std::optional<haylen::math::Vec3> value = lua::Userdata::check<VectorField3D>(L, 1).getValue(lua::Stack::read<haylen::math::Vec3>(L, 2));
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int VectorField3DBinding::width(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<VectorField3D>(L, 1).getOptions().width);
    return 1;
}

int VectorField3DBinding::height(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<VectorField3D>(L, 1).getOptions().height);
    return 1;
}

int VectorField3DBinding::depth(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<VectorField3D>(L, 1).getOptions().depth);
    return 1;
}

int VectorField3DBinding::area(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VectorField3D>(L, 1).getOptions().area);
    return 1;
}

void VectorField3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VectorField3D>(L).function("valueAt", &lua::Binding::native<&valueAt>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("depth", &lua::Binding::native<&depth>).property("area", &lua::Binding::native<&area>).install();
}

} // namespace haylen::lua::particles3d
