// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a65042a7b94fa3b6acf167ffc9f6329927132cef714f3b0e37b0bcca300d4d25`.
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

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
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
