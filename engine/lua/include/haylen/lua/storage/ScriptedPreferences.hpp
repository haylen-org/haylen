// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `924153b73ec4703ee6a86d146127e41d338a764ff6d7a05a4518a10127811064`.
#pragma once

#include <string>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/PreferencesProvider.hpp"

namespace haylen::lua::storage {

// The provider of `haylen.storage.Preferences` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
class ScriptedPreferences final : public haylen::storage::PreferencesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPreferences() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.storage.Preferences";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view get(std::string_view key) override {
        // clang-format off
        runMethod("get", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            callMethod(L, 1, 1);
            getResult = haylen::lua::Stack::read<std::string>(L, -1);
        });
        // clang-format on
        return getResult;
    }

    void set(std::string_view key, std::string_view value) override {
        // clang-format off
        runMethod("set", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool remove(std::string_view key) override {
        bool result{};
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    std::string getResult;
};

} // namespace haylen::lua::storage
