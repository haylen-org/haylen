// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `737d8ed495f7471356593df5a5c8c6efe99d50963d07d970d227262bd2111d39`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/localization/CatalogSourceProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the interface `haylen.localization.CatalogSource` that a Lua table gives, calling the method of the table with the name of each function. A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
class ScriptedCatalogSource final : public haylen::localization::CatalogSourceProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCatalogSource() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.CatalogSource";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void load(std::string_view language) override {
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
