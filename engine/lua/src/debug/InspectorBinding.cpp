#include "debug/InspectorBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "debug/PickRegistry.hpp"
#include "debug/ScriptInspector.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::debug {

// Exposes a value under `watched` with `watch(name, value)`, held weakly.
int InspectorBinding::watch(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checkany(L, 2);
    ScriptInspector::watch(L, name, 2);
    return 0;
}

int InspectorBinding::unwatch(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    lua_pushnil(L);
    ScriptInspector::watch(L, name, -1);
    return 0;
}

// Returns `{key, type, value, editable, expandable}` for every value at a path such as `'watched.player'`, or the roots without one, through the inspector of the debug plugin, which also lists the native objects of the root `objects`.
int InspectorBinding::inspect(lua_State* L) {
    const std::string_view text = lua_isnoneornil(L, 1) ? std::string_view() : lua::Stack::read<std::string_view>(L, 1);
    const std::vector<std::string> path = haylen::debug::Inspector::splitPath(text);
    haylen::debug::Inspector::Listing listing;
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().getInspector().list(path, listing);
    const std::vector<haylen::debug::Inspector::Entry>& entries = listing.entries;
    lua_createtable(L, static_cast<int>(entries.size()), 0);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const haylen::debug::Inspector::Entry& entry = entries[index];
        lua_createtable(L, 0, 12);
        lua::Stack::push(L, entry.key);
        lua_setfield(L, -2, "key");
        lua::Stack::push(L, entry.type);
        lua_setfield(L, -2, "type");
        lua::Stack::push(L, entry.value);
        lua_setfield(L, -2, "value");
        lua::Stack::push(L, entry.editable);
        lua_setfield(L, -2, "editable");
        lua::Stack::push(L, entry.expandable);
        lua_setfield(L, -2, "expandable");
        pushMetadata(L, entry.metadata);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Sets the fields of what the type registry tells of a property on the table at the top of the stack, leaving out the ones it does not tell.
void InspectorBinding::pushMetadata(lua_State* L, const haylen::debug::Inspector::Metadata& metadata) {
    if (!metadata.group.empty()) {
        lua::Stack::push(L, metadata.group);
        lua_setfield(L, -2, "group");
    }

    if (!metadata.hint.empty()) {
        lua::Stack::push(L, metadata.hint);
        lua_setfield(L, -2, "hint");
    }

    if (metadata.range) {
        lua::Stack::push(L, metadata.range->min);
        lua_setfield(L, -2, "min");
        lua::Stack::push(L, metadata.range->max);
        lua_setfield(L, -2, "max");
        lua::Stack::push(L, metadata.range->step);
        lua_setfield(L, -2, "step");
    }

    if (!metadata.unit.empty()) {
        lua::Stack::push(L, metadata.unit);
        lua_setfield(L, -2, "unit");
    }

    if (!metadata.options.empty()) {
        lua_createtable(L, static_cast<int>(metadata.options.size()), 0);
        for (std::size_t index = 0; index < metadata.options.size(); ++index) {
            lua::Stack::push(L, metadata.options[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "options");
    }
}

int InspectorBinding::setInspectorVisible(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().setInspectorVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InspectorBinding::inspectorVisible(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().isInspectorVisible());
    return 1;
}

// Picks the key that shows and hides the inspector with `setInspectorKey(name)`, or turns the shortcut off with `nil`.
int InspectorBinding::setInspectorKey(lua_State* L) {
    const std::optional<haylen::input::Key> key = lua_isnoneornil(L, 1) ? std::nullopt : std::optional<haylen::input::Key>(lua::Stack::read<haylen::input::Key>(L, 1));
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().setInspectorKey(key);
    return 0;
}

int InspectorBinding::inspectorKey(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().getInspectorKey());
    return 1;
}

int InspectorBinding::setPicking(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().setPicking(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InspectorBinding::picking(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().isPicking());
    return 1;
}

// Returns what the pick on the screen selected with `selected()`, the value of the root `selected` of the inspector, or nil.
int InspectorBinding::selected(lua_State* L) {
    PickRegistry::pushSelected(L);
    return 1;
}

void InspectorBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"watch", &lua::Binding::native<&watch>},
        {"unwatch", &lua::Binding::native<&unwatch>},
        {"inspect", &lua::Binding::native<&inspect>},
        {"setInspectorVisible", &lua::Binding::native<&setInspectorVisible>},
        {"inspectorVisible", &lua::Binding::native<&inspectorVisible>},
        {"setInspectorKey", &lua::Binding::native<&setInspectorKey>},
        {"inspectorKey", &lua::Binding::native<&inspectorKey>},
        {"setPicking", &lua::Binding::native<&setPicking>},
        {"picking", &lua::Binding::native<&picking>},
        {"selected", &lua::Binding::native<&selected>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::debug
