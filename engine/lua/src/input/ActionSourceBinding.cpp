#include "input/ActionSourceBinding.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionSources.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::input {

int ActionSourceBinding::add(lua_State* L) {
    Source source{.action = std::string(lua::Stack::read<std::string_view>(L, 1))};
    luaL_checktype(L, 2, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer index = 1; index <= count; ++index) {
        if (lua_rawgeti(L, 2, index) != LUA_TSTRING) {
            throw std::invalid_argument(std::format("The layouts of a source of an action are names of layouts of devices, and entry {} is not one.", index));
        }

        source.layouts.emplace_back(lua::Stack::read<std::string_view>(L, -1));
        lua_pop(L, 1);
    }

    const lua::Owners::Listener owner = lua::Owners::readOwner(L, 3);
    haylen::input::ActionSources& sources = lua::Runtime::getEngine(L).getService<haylen::input::Input>().getActionSources();
    source.id = sources.add(source.action, source.layouts, owner.lifetime);
    lua::Userdata::emplace<Source>(L, std::move(source));
    lua::Owners::hold(L, owner.owner);
    return 1;
}

// Sets what the source reads from the next frame on with `source:update(value, [vector])`.
int ActionSourceBinding::update(lua_State* L) {
    const Source& source = lua::Userdata::check<Source>(L, 1);
    const auto value = lua::Stack::read<float>(L, 2);
    const haylen::math::Vec2 vector = lua_isnoneornil(L, 3) ? haylen::math::Vec2{} : lua::Stack::read<haylen::math::Vec2>(L, 3);
    lua::Runtime::getEngine(L).getService<haylen::input::Input>().getActionSources().update(source.id, value, vector);
    return 0;
}

int ActionSourceBinding::remove(lua_State* L) {
    const Source& source = lua::Userdata::check<Source>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::input::Input>().getActionSources().remove(source.id);
    return 0;
}

int ActionSourceBinding::action(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Source>(L, 1).action);
    return 1;
}

int ActionSourceBinding::layouts(lua_State* L) {
    const Source& source = lua::Userdata::check<Source>(L, 1);
    lua_createtable(L, static_cast<int>(source.layouts.size()), 0);
    for (std::size_t index = 0; index < source.layouts.size(); ++index) {
        lua::Stack::push(L, source.layouts[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int ActionSourceBinding::removed(lua_State* L) {
    const Source& source = lua::Userdata::check<Source>(L, 1);
    lua::Stack::push(L, !lua::Runtime::getEngine(L).getService<haylen::input::Input>().getActionSources().contains(source.id));
    return 1;
}

void ActionSourceBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Source>(L)
        .function("update", &lua::Binding::native<&update>)
        .function("remove", &lua::Binding::native<&remove>)
        .property("action", &lua::Binding::native<&action>)
        .property("layouts", &lua::Binding::native<&layouts>)
        .property("removed", &lua::Binding::native<&removed>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::input
