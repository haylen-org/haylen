// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5478f8b6a7b8f2689037d0a8bc17ba476056026769f1e5c0f892b023edec7af9`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/PreferencesProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.Preferences` that a Lua table gives, calling the method of the table with the name of each function. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
class ScriptedPreferencesProvider final : public haylen::storage::PreferencesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPreferencesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.Preferences";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"get", "set", "remove", "has", "getValues", "clear", "isDirty", "save", "load"});
    }

    [[nodiscard]] std::string_view get(std::string_view key) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("get", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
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

    [[nodiscard]] bool has(std::string_view key) override {
        bool result{};
        // clang-format off
        runMethod("has", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getValues() override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getValues", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void clear() override {
        // clang-format off
        runMethod("clear", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isDirty() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isDirty", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void save() override {
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void load() override {
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::storage
