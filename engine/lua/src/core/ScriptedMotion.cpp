#include "core/ScriptedMotion.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>

#include "haylen/core/VariantMath.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::core {

// The value that the function returns is read inside the protected call, so a value of another kind fails the tween with its sentence.
haylen::core::Variant ScriptedMotion::evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) const {
    haylen::core::Variant value;
    // clang-format off
    lua::Runtime::protectedRun(main, [&](lua_State* L) {
        push(L, *functions->evaluate);
        lua::VariantConverter::push(L, from);
        lua::VariantConverter::push(L, to);
        lua_pushnumber(L, static_cast<lua_Number>(progress));
        lua::VariantConverter::push(L, parameters);
        lua_call(L, 4, 1);
        value = lua::VariantConverter::read(L, -1, from.getKind());
        lua_pop(L, 1);
    });
    // clang-format on
    return value;
}

// Without a function of its own, the value travels as far as a straight line from its start to its end.
float ScriptedMotion::getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) const {
    if (!functions->distance) {
        return haylen::core::VariantMath::distance(from, to, haylen::core::VariantMath::Interpolation::Linear);
    }

    float distance = 0.0F;
    // clang-format off
    lua::Runtime::protectedRun(main, [&](lua_State* L) {
        push(L, *functions->distance);
        lua::VariantConverter::push(L, from);
        lua::VariantConverter::push(L, to);
        lua::VariantConverter::push(L, parameters);
        lua_call(L, 3, 1);
        if (lua_type(L, -1) != LUA_TNUMBER) {
            throw std::runtime_error(std::format("The function \"distance\" of the {} must return a number.", functions->label));
        }

        distance = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
    });
    // clang-format on
    return distance;
}

void ScriptedMotion::push(lua_State* L, const lua::Owners::Function& function) const {
    if (!function.push(L)) {
        throw std::runtime_error(std::format("The {} was removed while a tween still followed it. Remove it once the tweens that follow it ended.", functions->label));
    }
}

} // namespace haylen::lua::core
