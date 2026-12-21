// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0447187d9f04c73f24a90baf45b8065bd7737dd8fbbcf94c7bb7b611a561a299`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.ScreenOpeners` that a Lua table gives, calling the method of the table with the name of each function. The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time.
class ScriptedScreenOpeners final : public haylen::platform::ScreenOpenersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScreenOpeners() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.ScreenOpeners";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view screen, haylen::platform::ScreenOpenerClient opener, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, plugin);
            haylen::lua::Stack::push(L, screen);
            haylen::lua::ContractValues::pushObject(L, opener.getObject(), "haylen.platform.ScreenOpener", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle opener) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, opener);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
