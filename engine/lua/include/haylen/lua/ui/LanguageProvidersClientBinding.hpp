// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1f1c0e79ab8b9f30ff648644926c2fd641fcac5e7ae9a53359e06fa901063e54`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedLanguageProviderProvider.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProvidersClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.LanguageProviders` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The providers of the language services of the code editors, each for the name of a language that the editors take from their `language` or the extension of their document. The provider added last for a language answers, and the one before it answers again once it leaves.
class LanguageProvidersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.LanguageProviders";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto provider = readUiLanguageProviderObject(L, 3, storage);
            const auto capabilities = readUiLanguageProviderCapabilities(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(language, provider, capabilities, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LanguageProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto provider = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(provider);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient::Capabilities readUiLanguageProviderCapabilities(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LanguageProviderClient::Capabilities result;
        lua_getfield(L, table, "services");
        if (!lua_isnil(L, -1)) {
            result.services = readUiLanguageProviderServiceList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "suggestionTriggers");
        if (!lua_isnil(L, -1)) {
            result.suggestionTriggers = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "signatureTriggers");
        if (!lua_isnil(L, -1)) {
            result.signatureTriggers = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "cancels");
        if (!lua_isnil(L, -1)) {
            result.cancels = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::LanguageProviderClient readUiLanguageProviderObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.LanguageProvider", object)) {
            return haylen::ui::LanguageProviderClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedLanguageProviderProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::LanguageProviderClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.LanguageProvider", true);
        return haylen::ui::LanguageProviderClient();
    }

    [[nodiscard]] static std::span<const uint32_t> readUiLanguageProviderServiceList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = static_cast<std::uint32_t>(haylen::lua::Stack::read<haylen::ui::LanguageProviderClient::Service>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::ui
