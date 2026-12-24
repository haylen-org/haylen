// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9dc184622ae6b3b808cc38ea6a9bdfad65aea94a36745b5dee8def9362962d89`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedScreenProvider.hpp"
#include "haylen/ui/RouteScreensProvider.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.RouteScreens` that a Lua table gives, calling the method of the table with the name of each function. What makes the screens of the routes of a router of `haylen.ui.Routers`.
class ScriptedRouteScreensProvider final : public haylen::ui::RouteScreensProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRouteScreensProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.RouteScreens";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"makeScreen", "unmatched"});
    }

    [[nodiscard]] haylen::ui::ScreenClient makeScreen(std::string_view route, const haylen::core::Variant& parameters) override {
        haylen::ui::ScreenClient result{};
        // clang-format off
        runMethod("makeScreen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, route);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 1);
            result = readUiScreenObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

    void unmatched(std::string_view link) noexcept override {
        try {
            // clang-format off
            runMethod("unmatched", [&](lua_State* L) {
                haylen::lua::Stack::push(L, link);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::ui::ScreenClient readUiScreenObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Screen", object)) {
            return haylen::ui::ScreenClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.ui.Screen")) {
                return haylen::ui::ScreenClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::ui::ScriptedScreenProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.Screen", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ScreenClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.Screen");
        return haylen::ui::ScreenClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::ui
