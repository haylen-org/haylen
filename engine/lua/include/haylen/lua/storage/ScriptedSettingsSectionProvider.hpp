// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `70cd8ed4d689ed3facfc0f06000622c24186bce91615eba55f73861eaad1eb76`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SettingsSectionProvider.hpp"

namespace haylen::lua::storage {

// The provider of the interface `haylen.storage.SettingsSection` that a Lua table gives, calling the method of the table with the name of each function. A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it.
class ScriptedSettingsSectionProvider final : public haylen::storage::SettingsSectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSettingsSectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.SettingsSection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"capture", "apply"});
    }

    [[nodiscard]] std::string_view capture(std::string_view stored) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("capture", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stored);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void apply(std::string_view stored) override {
        // clang-format off
        runMethod("apply", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stored);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::storage
