#include "animation/AnimationEvents.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

AnimationEvents::Kind AnimationEvents::readKind(lua_State* L, std::string_view object, std::span<const Kind> kinds) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<Kind> kind = haylen::core::EnumNames<Kind>::fromName(name);
    if (kind && std::ranges::find(kinds, *kind) != kinds.end()) {
        return *kind;
    }

    std::string known;
    for (const Kind entry : kinds) {
        known += (known.empty() ? "\"" : (entry == kinds.back() ? " and \"" : ", \"")) + std::string(haylen::core::EnumNames<Kind>::name(entry)) + "\"";
    }

    throw std::invalid_argument("The " + std::string(object) + " has no event \"" + std::string(name) + "\". Its events are " + known + ".");
}

void AnimationEvents::notify(const lua::Owners::Function& function, lua_State* main, const Payload& payload) {
    if (updating != nullptr) {
        call(function, updating, payload, false);
        return;
    }

    lua::Runtime::runReporting(main, [&] { call(function, main, payload, true); });
}

void AnimationEvents::call(const lua::Owners::Function& function, lua_State* state, const Payload& payload, bool reported) {
    if (!function.push(state)) {
        return;
    }

    lua_createtable(state, 0, 4);
    lua::Stack::push(state, payload.name);
    lua_setfield(state, -2, "name");
    lua::Stack::push(state, payload.time);
    lua_setfield(state, -2, "time");
    if (payload.data != nullptr && !payload.data->is_null()) {
        lua::JsonConverter::push(state, *payload.data);
        lua_setfield(state, -2, "data");
    }

    if (payload.frame) {
        lua::Stack::push(state, *payload.frame + 1);
        lua_setfield(state, -2, "frame");
    }

    if (payload.fields != nullptr) {
        (*payload.fields)(state);
    }

    if (reported) {
        lua::Runtime::protectedCall(state, 1, 0);
        return;
    }

    lua_call(state, 1, 0);
}

} // namespace haylen::lua::animation
