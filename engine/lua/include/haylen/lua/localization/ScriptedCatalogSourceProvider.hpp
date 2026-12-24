// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8e770e9e70f413020be325266941c9ecec3c915c3561c06c54e08c6e0dcd91b4`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/localization/CatalogSourceProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the interface `haylen.localization.CatalogSource` that a Lua table gives, calling the method of the table with the name of each function. A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
class ScriptedCatalogSourceProvider final : public haylen::localization::CatalogSourceProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCatalogSourceProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.CatalogSource";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"load"});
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
