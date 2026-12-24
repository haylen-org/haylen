// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c1c649ba02cc40f533d98aabf1a23e77ecfeb8b60e850323478bafeab4600c52`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/storage/ScriptedSettingsSectionProvider.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.SettingsSections` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sections of the settings that subsystems and plugins keep in the preferences. Capturing the settings asks every section for its state, and applying them hands every section what the preferences hold under its key.
class SettingsSectionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SettingsSections";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"add", &add},
            {"remove", &remove},
            {"capture", &capture},
            {"apply", &apply},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto section = readStorageSettingsSectionObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(key, section, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto section = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(section);
            return 0;
        });
        // clang-format on
    }

    static int capture(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.capture();
            return 0;
        });
        // clang-format on
    }

    static int apply(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.apply();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::storage::SettingsSectionClient readStorageSettingsSectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.storage.SettingsSection", object)) {
            return haylen::storage::SettingsSectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::storage::ScriptedSettingsSectionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.storage.SettingsSection", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::storage::SettingsSectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.storage.SettingsSection");
        return haylen::storage::SettingsSectionClient();
    }
};

} // namespace haylen::lua::storage
