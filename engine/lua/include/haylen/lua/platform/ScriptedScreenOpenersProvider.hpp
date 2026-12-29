// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e23b0cad127eab326216190296fc3051267031361a560005b5c915d0acfc381f`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedScreenOpenerProvider.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.ScreenOpeners` that a Lua table gives, calling the method of the table with the name of each function. The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time.
class ScriptedScreenOpenersProvider final : public haylen::platform::ScreenOpenersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScreenOpenersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.ScreenOpeners";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view plugin, std::string_view screen, haylen::platform::ScreenOpenerClient opener, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::platform::ScreenOpenerClient find(std::string_view plugin, std::string_view screen) noexcept override {
        haylen::platform::ScreenOpenerClient result{};
        try {
            // clang-format off
            runMethod("find", [&](lua_State* L) {
                haylen::lua::Stack::push(L, plugin);
                haylen::lua::Stack::push(L, screen);
                callMethod(L, 2, 1);
                result = lua_isnoneornil(L, -1) ? haylen::platform::ScreenOpenerClient() : readPlatformScreenOpenerObject(L, -1, objects);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::platform::ScreenOpenerClient readPlatformScreenOpenerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.ScreenOpener", object)) {
            return haylen::platform::ScreenOpenerClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.platform.ScreenOpener")) {
                return haylen::platform::ScreenOpenerClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::platform::ScriptedScreenOpenerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.platform.ScreenOpener", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::ScreenOpenerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.ScreenOpener");
        return haylen::platform::ScreenOpenerClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
