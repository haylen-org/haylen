#include "storage/PreferencesBinding.hpp"

#include <lua.hpp>

#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"

namespace haylen::lua::storage {

haylen::storage::StoragePlugin& PreferencesBinding::getPlugin(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::storage::StoragePlugin>();
}

// Reads a preference with `get(key[, default])`.
int PreferencesBinding::get(lua_State* L) {
    const haylen::core::Json defaultValue = lua_isnoneornil(L, 2) ? haylen::core::Json() : lua::JsonConverter::read(L, 2);
    lua::JsonConverter::push(L, getPlugin(L).getPreferences().get(lua::Stack::read<std::string_view>(L, 1), defaultValue));
    return 1;
}

int PreferencesBinding::set(lua_State* L) {
    getPlugin(L).getPreferences().set(lua::Stack::read<std::string_view>(L, 1), lua::JsonConverter::read(L, 2));
    return 0;
}

int PreferencesBinding::has(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getPreferences().has(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int PreferencesBinding::remove(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getPreferences().remove(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int PreferencesBinding::clear(lua_State* L) {
    getPlugin(L).getPreferences().clear();
    return 0;
}

int PreferencesBinding::save(lua_State* L) {
    getPlugin(L).getPreferences().save();
    return 0;
}

int PreferencesBinding::load(lua_State* L) {
    getPlugin(L).getPreferences().load();
    return 0;
}

int PreferencesBinding::dirty(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getPreferences().isDirty());
    return 1;
}

int PreferencesBinding::values(lua_State* L) {
    lua::JsonConverter::push(L, getPlugin(L).getPreferences().getValues());
    return 1;
}

int PreferencesBinding::capture(lua_State* L) {
    lua::Runtime::getEngine(L).getClient<haylen::storage::SettingsSectionsClient>().capture();
    return 0;
}

int PreferencesBinding::apply(lua_State* L) {
    lua::Runtime::getEngine(L).getClient<haylen::storage::SettingsSectionsClient>().apply();
    return 0;
}

int PreferencesBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"get", &lua::Binding::native<&get>}, {"set", &lua::Binding::native<&set>}, {"has", &lua::Binding::native<&has>}, {"remove", &lua::Binding::native<&remove>}, {"clear", &lua::Binding::native<&clear>}, {"save", &lua::Binding::native<&save>}, {"load", &lua::Binding::native<&load>}, {"dirty", &lua::Binding::native<&dirty>}, {"values", &lua::Binding::native<&values>}, {"capture", &lua::Binding::native<&capture>}, {"apply", &lua::Binding::native<&apply>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void PreferencesBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.preferences", &open);
}

} // namespace haylen::lua::storage
