// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4fe86edc5a18ee793f4956e4e737dbe9a1f9c837ad16b5a3e2a7dd819a93f685`.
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
        static constexpr std::array<luaL_Reg, 21> methods{{
            {"getLanguage", &getLanguage}, {"getFallback", &getFallback}, {"setLanguage", &setLanguage}, {"followSystem", &followSystem}, {"isFollowingSystem", &isFollowingSystem}, {"setFallback", &setFallback}, {"addTexts", &addTexts}, {"removeTexts", &removeTexts}, {"getLanguageCount", &getLanguageCount}, {"getLanguageAt", &getLanguageAt}, {"findBestMatch", &findBestMatch}, {"isRightToLeft", &isRightToLeft}, {"selectPlural", &selectPlural}, {"selectOrdinal", &selectOrdinal}, {"setPseudo", &setPseudo}, {"isPseudo", &isPseudo}, {"getRevision", &getRevision}, {"has", &has}, {"getText", &getText}, {"getAssetPath", &getAssetPath}, {nullptr, nullptr},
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

    static int isFollowingSystem(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isFollowingSystem();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setFallback(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setFallback(language);
            return 0;
        });
        // clang-format on
    }

    static int addTexts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto texts = haylen::lua::VariantConverter::read(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.addTexts(language, texts, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeTexts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto texts = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeTexts(texts);
            return 0;
        });
        // clang-format on
    }

    static int getLanguageCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getLanguageCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getLanguageAt(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getLanguageAt(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int findBestMatch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.findBestMatch(tag);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isRightToLeft(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.isRightToLeft(language);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int selectPlural(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto count = haylen::lua::Stack::read<double>(L, 3);
            const auto result = client.selectPlural(language, count);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int selectOrdinal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto count = haylen::lua::Stack::read<double>(L, 3);
            const auto result = client.selectOrdinal(language, count);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setPseudo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setPseudo(value);
            return 0;
        });
        // clang-format on
    }

    static int isPseudo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isPseudo();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getRevision(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRevision();
            haylen::lua::Stack::push(L, result);
            return 1;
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

    static int getAssetPath(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::CatalogsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getAssetPath(path);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
