#include "storage/PreferencesBinding.hpp"

#include <lua.hpp>

#include <array>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/StorageFailures.hpp"

namespace haylen::lua::storage {

haylen::storage::PreferencesClient PreferencesBinding::getPreferences(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::storage::PreferencesClient>();
}

// Reads a preference with `get(key[, default])`, which answers the default for a key that the preferences do not hold.
int PreferencesBinding::get(lua_State* L) {
    const auto key = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::Json value = haylen::storage::StoredJson::parse(getPreferences(L).get(key), "The value of the preference \"" + std::string(key) + "\"");
    if (value.is_null() && !lua_isnoneornil(L, 2)) {
        lua_pushvalue(L, 2);
        return 1;
    }

    lua::JsonConverter::push(L, value);
    return 1;
}

int PreferencesBinding::set(lua_State* L) {
    const auto key = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::Json value = lua::JsonConverter::read(L, 2);
    haylen::core::JsonValidator::requireWritable(value);
    getPreferences(L).set(key, value.dump());
    return 0;
}

int PreferencesBinding::has(lua_State* L) {
    lua::Stack::push(L, getPreferences(L).has(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int PreferencesBinding::remove(lua_State* L) {
    lua::Stack::push(L, getPreferences(L).remove(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int PreferencesBinding::clear(lua_State* L) {
    getPreferences(L).clear();
    return 0;
}

int PreferencesBinding::save(lua_State* L) {
    StorageFailures::run([L] { getPreferences(L).save(); });
    return 0;
}

int PreferencesBinding::load(lua_State* L) {
    getPreferences(L).load();
    return 0;
}

int PreferencesBinding::dirty(lua_State* L) {
    lua::Stack::push(L, getPreferences(L).isDirty());
    return 1;
}

int PreferencesBinding::values(lua_State* L) {
    lua::JsonConverter::push(L, haylen::storage::StoredJson::parse(getPreferences(L).getValues(), "The preferences"));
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
    const auto functions = std::to_array<luaL_Reg>({
        {"get", &lua::Binding::native<&get>},
        {"set", &lua::Binding::native<&set>},
        {"has", &lua::Binding::native<&has>},
        {"remove", &lua::Binding::native<&remove>},
        {"clear", &lua::Binding::native<&clear>},
        {"save", &lua::Binding::native<&save>},
        {"load", &lua::Binding::native<&load>},
        {"dirty", &lua::Binding::native<&dirty>},
        {"values", &lua::Binding::native<&values>},
        {"capture", &lua::Binding::native<&capture>},
        {"apply", &lua::Binding::native<&apply>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void PreferencesBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.preferences", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::storage
