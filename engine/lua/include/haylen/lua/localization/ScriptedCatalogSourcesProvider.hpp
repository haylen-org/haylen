// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2e8009c3f873c30d3dc1c9d4a2b3c2e4d1f2219b9b7cb739cb5b4d9984aaaa6f`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/localization/CatalogSourceClient.hpp"
#include "haylen/localization/CatalogSourcesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the service `haylen.localization.CatalogSources` that a Lua table gives, calling the method of the table with the name of each function. The sources of texts that plugins add to the catalog, whose texts lie over the texts of the package while their owners last.
class ScriptedCatalogSourcesProvider final : public haylen::localization::CatalogSourcesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCatalogSourcesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.CatalogSources";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "deliver"});
    }

    HaylenHandle add(std::string_view name, haylen::localization::CatalogSourceClient source, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, source.getObject(), "haylen.localization.CatalogSource", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle source) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, source);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void deliver(HaylenHandle source, std::string_view language, std::string_view texts) override {
        // clang-format off
        runMethod("deliver", [&](lua_State* L) {
            haylen::lua::Stack::push(L, source);
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, texts);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
