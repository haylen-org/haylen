// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `514a04b4ba513109a14151e9ad88161ba04e4b00c12dec1cd60e85ecb357dc1e`.
#pragma once

#include <lua.hpp>

#include <deque>
#include <string>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"

namespace haylen::lua::storage {

// The provider of `haylen.storage.ResumeStore` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform.
class ScriptedResumeStore final : public haylen::storage::ResumeStoreProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedResumeStore() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.storage.ResumeStore";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void keep(std::string_view section, std::string_view value) override {
        // clang-format off
        runMethod("keep", [&](lua_State* L) {
            haylen::lua::Stack::push(L, section);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
        texts.clear();
        haylen::storage::ResumeStoreClient::Restored result{};
        // clang-format off
        runMethod("getRestored", [&](lua_State* L) {
            haylen::lua::Stack::push(L, section);
            callMethod(L, 1, 1);
            result = readResumeStoreRestored(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] haylen::storage::ResumeStoreClient::Restored readResumeStoreRestored(lua_State* L, int index) {
        haylen::storage::ResumeStoreClient::Restored result;
        lua_getfield(L, index, "value");
        if (!lua_isnil(L, -1)) {
            result.value = texts.emplace_back(haylen::lua::Stack::read<std::string>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "age");
        if (!lua_isnil(L, -1)) {
            result.age = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    std::deque<std::string> texts;
};

} // namespace haylen::lua::storage
