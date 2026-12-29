// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b8aae4da0fbd8e9d38602704c28a272338e3d7136c23eab12a08b07fda66ffab`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"
#include "haylen/storage/SettingsSectionsProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.SettingsSections` that a Lua table gives, calling the method of the table with the name of each function. The sections of the settings that subsystems and plugins keep in the preferences. Capturing the settings asks every section for its state, and applying them hands every section what the preferences hold under its key.
class ScriptedSettingsSectionsProvider final : public haylen::storage::SettingsSectionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSettingsSectionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.SettingsSections";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "capture", "apply"});
    }

    HaylenHandle add(std::string_view key, haylen::storage::SettingsSectionClient section, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            haylen::lua::ContractValues::pushObject(L, section.getObject(), "haylen.storage.SettingsSection", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle section) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, section);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void capture() override {
        // clang-format off
        runMethod("capture", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void apply() override {
        // clang-format off
        runMethod("apply", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::storage
