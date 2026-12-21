// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2fac5426bd4132e0c438bdcda4e29f97ede19ac44ae1541f6dc1523b324f70fe`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/localization/CatalogSourceClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The client of the interface `haylen.localization.CatalogSource` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
class CatalogSourceClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.CatalogSource";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"load", &load},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int load(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogSourceClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.load(language);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
