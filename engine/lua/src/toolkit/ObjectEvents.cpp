#include "haylen/lua/ObjectEvents.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Stack.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

void ObjectEvents::connect(lua_State* L, int index, int fallback) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, index);
    const auto entry = std::ranges::find(events, name, &Entry::name);
    if (entry == events.end()) {
        const std::string message = std::format("The {} has no event \"{}\". {}.", type, name, describeNames());
        throw std::runtime_error(message);
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, index + 1, index + 2, fallback);

    // clang-format off
    haylen::core::Connection connection = entry->signal->connect([function = listener.function](lua_State* state, int first, int count) {
        if (!function->push(state)) {
            return;
        }

        for (int offset = 0; offset < count; ++offset) {
            lua_pushvalue(state, first + offset);
        }

        lua_call(state, count, 0);
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
}

void ObjectEvents::dispatchValue(lua_State* L, std::size_t value, int count) {
    const int first = lua_gettop(L) - count + 1;
    events[value].signal->emit(L, first, count);
    lua_pop(L, count);
}

std::string ObjectEvents::describeNames() const {
    if (events.size() == 1) {
        return std::format("Its only event is \"{}\"", events.front().name);
    }

    std::string text = "Its events are ";
    for (std::size_t index = 0; index < events.size(); ++index) {
        const std::string_view separator = index == 0 ? "" : (index + 1 == events.size() ? " and " : ", ");
        text += std::format("{}\"{}\"", separator, events[index].name);
    }

    return text;
}

} // namespace haylen::lua
