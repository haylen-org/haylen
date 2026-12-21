// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d43c2142f2b3a0a04d35cc9f746397d85dfafe7f22471286040a90e4f42058c6`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::localization {

// The client of the service `haylen.localization.Catalogs` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen.
class CatalogsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.Catalogs";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"getLanguage", &getLanguage},
            {"getFallback", &getFallback},
            {"setLanguage", &setLanguage},
            {"followSystem", &followSystem},
            {"has", &has},
            {"getText", &getText},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getLanguage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getLanguage();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFallback(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFallback();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setLanguage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setLanguage(language);
            return 0;
        });
        // clang-format on
    }

    static int followSystem(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.followSystem();
            return 0;
        });
        // clang-format on
    }

    static int has(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.has(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto arguments = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.getText(key, arguments);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
