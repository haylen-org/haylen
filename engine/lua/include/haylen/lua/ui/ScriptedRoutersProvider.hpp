// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bef17ddbddbcb0dc4ec8c5c87317c4a96d1b03942ee38f7704971cda778e070c`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/RoutersProvider.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Routers` that a Lua table gives, calling the method of the table with the name of each function. The routes of an app or of a plugin, which turn a link or a location into the state of the navigation: the selected tab, the screens of its stack with their parents under them, the detail of a split and the presentations. Each route has a path of segments, some of which are typed parameters, such as `artist/{id:integer}`, and names no screen itself: the plugin makes the screen of a route from its parameters as the router asks for it.
class ScriptedRoutersProvider final : public haylen::ui::RoutersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRoutersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Routers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "open", "push", "match", "getLocation", "save", "restore", "getWaitingLink", "dropWaitingLink", "release"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, haylen::ui::RouteScreensClient screens, const haylen::ui::RoutersClient::Options& options) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushObject(L, screens.getObject(), "haylen.ui.RouteScreens", &lent);
            pushUiRoutersOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void open(HaylenHandle router, std::string_view link, const haylen::ui::NavigationClient::Transition& transition) override {
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            haylen::lua::Stack::push(L, link);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void push(HaylenHandle router, std::string_view location, const haylen::ui::NavigationClient::Transition& transition) override {
        // clang-format off
        runMethod("push", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            haylen::lua::Stack::push(L, location);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ui::RoutersClient::Match match(HaylenHandle router, std::string_view link) override {
        results.clear();
        haylen::ui::RoutersClient::Match result{};
        // clang-format off
        runMethod("match", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            haylen::lua::Stack::push(L, link);
            callMethod(L, 2, 1);
            result = readUiRoutersMatch(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getLocation(HaylenHandle router, haylen::ui::ScreenClient screen) override {
        results.clear();
        haylen::lua::ContractValues::Lent lent;
        std::string_view result{};
        // clang-format off
        runMethod("getLocation", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            haylen::lua::ContractValues::pushObject(L, screen.getObject(), "haylen.ui.Screen", &lent);
            callMethod(L, 2, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] const haylen::core::Variant& save(HaylenHandle router) override {
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            callMethod(L, 1, 1);
            saveResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return saveResult;
    }

    void restore(HaylenHandle router, const haylen::core::Variant& state) override {
        // clang-format off
        runMethod("restore", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            haylen::lua::VariantConverter::push(L, state);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view getWaitingLink(HaylenHandle router) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getWaitingLink", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void dropWaitingLink(HaylenHandle router) override {
        // clang-format off
        runMethod("dropWaitingLink", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void release(HaylenHandle router) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, router);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiNavigationDetent(lua_State* L, const haylen::ui::NavigationClient::Detent& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
    }

    static void pushUiNavigationDetentList(lua_State* L, std::span<const HaylenUiNavigationDetent> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiNavigationDetent(L, haylen::ui::NavigationClient::Detent::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiNavigationPresentationOptions(lua_State* L, const haylen::ui::NavigationClient::PresentationOptions& value) {
        lua_createtable(L, 0, 17);
        haylen::lua::Stack::push(L, value.style);
        lua_setfield(L, -2, "style");
        pushUiNavigationTransition(L, value.transition);
        lua_setfield(L, -2, "transition");
        haylen::lua::Stack::push(L, value.dismissible);
        lua_setfield(L, -2, "dismissible");
        haylen::lua::Stack::push(L, value.modal);
        lua_setfield(L, -2, "modal");
        haylen::lua::Stack::push(L, value.contentDrags);
        lua_setfield(L, -2, "contentDrags");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
        haylen::lua::Stack::push(L, value.blur);
        lua_setfield(L, -2, "blur");
        haylen::lua::Stack::push(L, value.opacity);
        lua_setfield(L, -2, "opacity");
        haylen::lua::Stack::push(L, value.maxWidth);
        lua_setfield(L, -2, "maxWidth");
        haylen::lua::Stack::push(L, value.maxHeight);
        lua_setfield(L, -2, "maxHeight");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        pushUiNavigationDetentList(L, value.detents);
        lua_setfield(L, -2, "detents");
        haylen::lua::Stack::push(L, value.detent);
        lua_setfield(L, -2, "detent");
        haylen::lua::Stack::push(L, value.grabber);
        lua_setfield(L, -2, "grabber");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.anchorGui);
        lua_setfield(L, -2, "anchorGui");
        haylen::lua::Stack::push(L, value.anchorNode);
        lua_setfield(L, -2, "anchorNode");
    }

    static void pushUiNavigationTransition(lua_State* L, const haylen::ui::NavigationClient::Transition& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.effect);
        lua_setfield(L, -2, "effect");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
    }

    static void pushUiRoutersOptions(lua_State* L, const haylen::ui::RoutersClient::Options& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.tabs);
        lua_setfield(L, -2, "tabs");
        haylen::lua::Stack::push(L, value.stack);
        lua_setfield(L, -2, "stack");
        pushUiRoutersRouteList(L, value.routes);
        lua_setfield(L, -2, "routes");
        pushStringList(L, value.schemes);
        lua_setfield(L, -2, "schemes");
        pushStringList(L, value.hosts);
        lua_setfield(L, -2, "hosts");
        haylen::lua::Stack::push(L, value.links);
        lua_setfield(L, -2, "links");
        haylen::lua::Stack::push(L, value.restores);
        lua_setfield(L, -2, "restores");
    }

    static void pushUiRoutersParameter(lua_State* L, const haylen::ui::RoutersClient::Parameter& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
    }

    static void pushUiRoutersParameterList(lua_State* L, std::span<const HaylenUiRoutersParameter> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiRoutersParameter(L, haylen::ui::RoutersClient::Parameter::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiRoutersRoute(lua_State* L, const haylen::ui::RoutersClient::Route& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.path);
        lua_setfield(L, -2, "path");
        pushUiRoutersParameterList(L, value.query);
        lua_setfield(L, -2, "query");
        haylen::lua::Stack::push(L, value.tab);
        lua_setfield(L, -2, "tab");
        haylen::lua::Stack::push(L, value.parent);
        lua_setfield(L, -2, "parent");
        haylen::lua::Stack::push(L, value.detail);
        lua_setfield(L, -2, "detail");
        haylen::lua::Stack::push(L, value.selectsTab);
        lua_setfield(L, -2, "selectsTab");
        haylen::lua::Stack::push(L, value.presented);
        lua_setfield(L, -2, "presented");
        pushUiNavigationPresentationOptions(L, value.presentation);
        lua_setfield(L, -2, "presentation");
    }

    static void pushUiRoutersRouteList(lua_State* L, std::span<const HaylenUiRoutersRoute> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiRoutersRoute(L, haylen::ui::RoutersClient::Route::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::ui::RoutersClient::Match readUiRoutersMatch(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::RoutersClient::Match result;
        haylen::lua::ContractValues::readField(L, table, "matched", [&] { result.matched = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "route", [&] { result.route = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "parameters", [&] { result.parameters = haylen::lua::VariantConverter::read(L, -1); });
        return result;
    }

    haylen::core::Variant saveResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ui
