// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `44ceb65bca0256ee77c686bd83098dd249abb8d29f48ce73d7079e07c9b5d8f0`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/localization/CatalogSourceClient.hpp"
#include "haylen/localization/CatalogSourcesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/localization/ScriptedCatalogSourceProvider.hpp"

namespace haylen::lua::localization {

// The client of the service `haylen.localization.CatalogSources` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sources of texts that plugins add to the catalog, whose texts lie over the texts of the package while their owners last.
class CatalogSourcesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.CatalogSources";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"deliver", &deliver},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogSourcesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto source = readLocalizationCatalogSourceObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, source, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogSourcesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto source = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(source);
            return 0;
        });
        // clang-format on
    }

    static int deliver(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogSourcesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto source = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto texts = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            client.deliver(source, language, texts);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::localization::CatalogSourceClient readLocalizationCatalogSourceObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.localization.CatalogSource", object)) {
            return haylen::localization::CatalogSourceClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::localization::ScriptedCatalogSourceProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.localization.CatalogSource", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::localization::CatalogSourceClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.localization.CatalogSource");
        return haylen::localization::CatalogSourceClient();
    }
};

} // namespace haylen::lua::localization
