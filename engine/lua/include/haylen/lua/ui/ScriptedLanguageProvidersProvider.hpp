// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `de30c71a66fa96b206277db95adb5ca9cf96262d5736ddc18d81bfd6851127b2`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProvidersProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.LanguageProviders` that a Lua table gives, calling the method of the table with the name of each function. The providers of the language services of the code editors, each for the name of a language that the editors take from their `language` or the extension of their document. The provider added last for a language answers, and the one before it answers again once it leaves.
class ScriptedLanguageProvidersProvider final : public haylen::ui::LanguageProvidersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLanguageProvidersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.LanguageProviders";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view language, haylen::ui::LanguageProviderClient provider, const haylen::ui::LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::ContractValues::pushObject(L, provider.getObject(), "haylen.ui.LanguageProvider", &lent);
            pushUiLanguageProviderCapabilities(L, capabilities);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle provider) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, provider);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushUiLanguageProviderCapabilities(lua_State* L, const haylen::ui::LanguageProviderClient::Capabilities& value) {
        lua_createtable(L, 0, 4);
        pushUiLanguageProviderServiceList(L, value.services);
        lua_setfield(L, -2, "services");
        haylen::lua::Stack::push(L, value.suggestionTriggers);
        lua_setfield(L, -2, "suggestionTriggers");
        haylen::lua::Stack::push(L, value.signatureTriggers);
        lua_setfield(L, -2, "signatureTriggers");
        haylen::lua::Stack::push(L, value.cancels);
        lua_setfield(L, -2, "cancels");
    }

    static void pushUiLanguageProviderServiceList(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, static_cast<haylen::ui::LanguageProviderClient::Service>(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::ui
