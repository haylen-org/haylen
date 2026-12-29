// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4436bc2544d873130b6564478f1d7e39514b99cac345c14bc18b553dc2908f43`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedRouteScreensProvider.hpp"
#include "haylen/lua/ui/ScriptedScreenProvider.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Routers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The routes of an app or of a plugin, which turn a link or a location into the state of the navigation: the selected tab, the screens of its stack with their parents under them, the detail of a split and the presentations. Each route has a path of segments, some of which are typed parameters, such as `artist/{id:integer}`, and names no screen itself: the plugin makes the screen of a route from its parameters as the router asks for it.
class RoutersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Routers";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 11> methods{{
            {"create", &create},
            {"open", &open},
            {"push", &push},
            {"match", &match},
            {"getLocation", &getLocation},
            {"save", &save},
            {"restore", &restore},
            {"getWaitingLink", &getWaitingLink},
            {"dropWaitingLink", &dropWaitingLink},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto screens = readUiRouteScreensObject(L, 3, storage);
            const auto options = readUiRoutersOptions(L, 4, storage);
            storage.keepUntilEnd(L, owner);
            const auto result = client.create(owner, screens, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto link = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto transition = readUiNavigationTransition(L, 4, storage);
            client.open(router, link, transition);
            return 0;
        });
        // clang-format on
    }

    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto location = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto transition = readUiNavigationTransition(L, 4, storage);
            client.push(router, location, transition);
            return 0;
        });
        // clang-format on
    }

    static int match(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto link = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.match(router, link);
            pushUiRoutersMatch(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getLocation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto screen = readUiScreenObject(L, 3, storage);
            const auto result = client.getLocation(router, screen);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.save(router);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int restore(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto state = haylen::lua::VariantConverter::read(L, 3);
            client.restore(router, state);
            return 0;
        });
        // clang-format on
    }

    static int getWaitingLink(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getWaitingLink(router);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int dropWaitingLink(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.dropWaitingLink(router);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RoutersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto router = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(router);
            return 0;
        });
        // clang-format on
    }

    static void pushUiRoutersMatch(lua_State* L, const haylen::ui::RoutersClient::Match& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.matched);
        lua_setfield(L, -2, "matched");
        haylen::lua::Stack::push(L, value.route);
        lua_setfield(L, -2, "route");
        haylen::lua::VariantConverter::push(L, value.parameters);
        lua_setfield(L, -2, "parameters");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Detent readUiNavigationDetent(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Detent result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::ui::NavigationClient::DetentKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiNavigationDetent> readUiNavigationDetentList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiNavigationDetent> items = storage.makeItems<HaylenUiNavigationDetent>(count);
        const std::span<haylen::ui::NavigationClient::Detent> values = storage.makeItems<haylen::ui::NavigationClient::Detent>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiNavigationDetent(L, -1); });
            items[position] = haylen::ui::NavigationClient::Detent::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::PresentationOptions readUiNavigationPresentationOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::PresentationOptions result;
        haylen::lua::ContractValues::readField(L, table, "style", [&] { result.style = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "transition", [&] { result.transition = readUiNavigationTransition(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "dismissible", [&] { result.dismissible = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modal", [&] { result.modal = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "contentDrags", [&] { result.contentDrags = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "color", [&] { result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "blur", [&] { result.blur = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "opacity", [&] { result.opacity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxWidth", [&] { result.maxWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxHeight", [&] { result.maxHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::ui::NavigationClient::SheetSize>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "detents", [&] { result.detents = readUiNavigationDetentList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "detent", [&] { result.detent = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "grabber", [&] { result.grabber = haylen::lua::Stack::read<haylen::ui::NavigationClient::Grabber>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "anchorGui", [&] { result.anchorGui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "anchorNode", [&] { result.anchorNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Transition readUiNavigationTransition(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Transition result;
        haylen::lua::ContractValues::readField(L, table, "effect", [&] { result.effect = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::RouteScreensClient readUiRouteScreensObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.RouteScreens", object)) {
            return haylen::ui::RouteScreensClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedRouteScreensProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.RouteScreens", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::RouteScreensClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.RouteScreens");
        return haylen::ui::RouteScreensClient();
    }

    [[nodiscard]] static haylen::ui::RoutersClient::Options readUiRoutersOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::RoutersClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "tabs", [&] { result.tabs = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stack", [&] { result.stack = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "routes", [&] { result.routes = readUiRoutersRouteList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "schemes", [&] { result.schemes = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "hosts", [&] { result.hosts = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "links", [&] { result.links = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "restores", [&] { result.restores = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::RoutersClient::Parameter readUiRoutersParameter(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::RoutersClient::Parameter result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<haylen::ui::RoutersClient::ParameterType>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiRoutersParameter> readUiRoutersParameterList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiRoutersParameter> items = storage.makeItems<HaylenUiRoutersParameter>(count);
        const std::span<haylen::ui::RoutersClient::Parameter> values = storage.makeItems<haylen::ui::RoutersClient::Parameter>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiRoutersParameter(L, -1, storage); });
            items[position] = haylen::ui::RoutersClient::Parameter::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::RoutersClient::Route readUiRoutersRoute(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::RoutersClient::Route result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "path", [&] { result.path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "query", [&] { result.query = readUiRoutersParameterList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "tab", [&] { result.tab = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "detail", [&] { result.detail = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectsTab", [&] { result.selectsTab = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "presented", [&] { result.presented = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "presentation", [&] { result.presentation = readUiNavigationPresentationOptions(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiRoutersRoute> readUiRoutersRouteList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiRoutersRoute> items = storage.makeItems<HaylenUiRoutersRoute>(count);
        const std::span<haylen::ui::RoutersClient::Route> values = storage.makeItems<haylen::ui::RoutersClient::Route>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiRoutersRoute(L, -1, storage); });
            items[position] = haylen::ui::RoutersClient::Route::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::ScreenClient readUiScreenObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Screen", object)) {
            return haylen::ui::ScreenClient(object);
        }
        if (lua_istable(L, index)) {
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
};

} // namespace haylen::lua::ui
