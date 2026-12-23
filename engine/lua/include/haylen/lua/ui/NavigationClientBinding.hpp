// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fb15421ed92ade060e6a848f5161fed72fa29ab1f9c4caac65d2d818b4bd0c9a`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedScreenProvider.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Navigation` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class NavigationClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Navigation";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 22> methods{{
            {"canGoBack", &canGoBack}, {"goBack", &goBack}, {"showMessage", &showMessage}, {"createStack", &createStack}, {"push", &push}, {"pop", &pop}, {"popToRoot", &popToRoot}, {"replace", &replace}, {"closeStack", &closeStack}, {"createTabs", &createTabs}, {"selectTab", &selectTab}, {"getTabStack", &getTabStack}, {"closeTabs", &closeTabs}, {"createSplit", &createSplit}, {"showDetail", &showDetail}, {"clearDetail", &clearDetail}, {"setSplitLayout", &setSplitLayout}, {"getSplitStack", &getSplitStack}, {"closeSplit", &closeSplit}, {"present", &present}, {"dismiss", &dismiss}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int canGoBack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.canGoBack();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int goBack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.goBack();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int showMessage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto properties = haylen::lua::VariantConverter::read(L, 2);
            client.showMessage(properties);
            return 0;
        });
        // clang-format on
    }

    static int createStack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readUiNavigationStack(L, 2, storage);
            const auto result = client.createStack(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stack = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto screen = readUiScreenObject(L, 3, storage);
            const auto transition = readUiNavigationTransition(L, 4, storage);
            client.push(stack, screen, transition);
            return 0;
        });
        // clang-format on
    }

    static int pop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stack = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto transition = readUiNavigationTransition(L, 3, storage);
            client.pop(stack, transition);
            return 0;
        });
        // clang-format on
    }

    static int popToRoot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stack = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto transition = readUiNavigationTransition(L, 3, storage);
            client.popToRoot(stack, transition);
            return 0;
        });
        // clang-format on
    }

    static int replace(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stack = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto screen = readUiScreenObject(L, 3, storage);
            const auto transition = readUiNavigationTransition(L, 4, storage);
            client.replace(stack, screen, transition);
            return 0;
        });
        // clang-format on
    }

    static int closeStack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto stack = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.closeStack(stack);
            return 0;
        });
        // clang-format on
    }

    static int createTabs(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readUiNavigationTabs(L, 2, storage);
            const auto result = client.createTabs(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int selectTab(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tabs = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.selectTab(tabs, id);
            return 0;
        });
        // clang-format on
    }

    static int getTabStack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tabs = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getTabStack(tabs, id);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int closeTabs(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tabs = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.closeTabs(tabs);
            return 0;
        });
        // clang-format on
    }

    static int createSplit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readUiNavigationSplit(L, 2, storage);
            const auto result = client.createSplit(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int showDetail(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto split = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto screen = readUiScreenObject(L, 3, storage);
            const auto transition = readUiNavigationTransition(L, 4, storage);
            client.showDetail(split, screen, transition);
            return 0;
        });
        // clang-format on
    }

    static int clearDetail(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto split = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto transition = readUiNavigationTransition(L, 3, storage);
            client.clearDetail(split, transition);
            return 0;
        });
        // clang-format on
    }

    static int setSplitLayout(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto split = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto layout = haylen::lua::Stack::read<haylen::ui::NavigationClient::SplitLayout>(L, 3);
            client.setSplitLayout(split, layout);
            return 0;
        });
        // clang-format on
    }

    static int getSplitStack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto split = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getSplitStack(split);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int closeSplit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto split = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.closeSplit(split);
            return 0;
        });
        // clang-format on
    }

    static int present(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readUiNavigationPresentation(L, 2, storage);
            const auto result = client.present(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int dismiss(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto presentation = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.dismiss(presentation);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Detent readUiNavigationDetent(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Detent result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::ui::NavigationClient::DetentKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiNavigationDetent> readUiNavigationDetentList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiNavigationDetent> items = storage.makeItems<HaylenUiNavigationDetent>(count);
        const std::span<haylen::ui::NavigationClient::Detent> values = storage.makeItems<haylen::ui::NavigationClient::Detent>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readUiNavigationDetent(L, -1);
            items[position] = haylen::ui::NavigationClient::Detent::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Presentation readUiNavigationPresentation(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Presentation result;
        lua_getfield(L, table, "screen");
        if (!lua_isnil(L, -1)) {
            result.screen = readUiScreenObject(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "style");
        if (!lua_isnil(L, -1)) {
            result.style = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "transition");
        if (!lua_isnil(L, -1)) {
            result.transition = readUiNavigationTransition(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "dismissible");
        if (!lua_isnil(L, -1)) {
            result.dismissible = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modal");
        if (!lua_isnil(L, -1)) {
            result.modal = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "color");
        if (!lua_isnil(L, -1)) {
            result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "blur");
        if (!lua_isnil(L, -1)) {
            result.blur = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "opacity");
        if (!lua_isnil(L, -1)) {
            result.opacity = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxWidth");
        if (!lua_isnil(L, -1)) {
            result.maxWidth = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxHeight");
        if (!lua_isnil(L, -1)) {
            result.maxHeight = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "size");
        if (!lua_isnil(L, -1)) {
            result.size = haylen::lua::Stack::read<haylen::ui::NavigationClient::SheetSize>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "detents");
        if (!lua_isnil(L, -1)) {
            result.detents = readUiNavigationDetentList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "detent");
        if (!lua_isnil(L, -1)) {
            result.detent = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "grabber");
        if (!lua_isnil(L, -1)) {
            result.grabber = haylen::lua::Stack::read<haylen::ui::NavigationClient::Grabber>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "anchorGui");
        if (!lua_isnil(L, -1)) {
            result.anchorGui = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "anchorNode");
        if (!lua_isnil(L, -1)) {
            result.anchorNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Split readUiNavigationSplit(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Split result;
        lua_getfield(L, table, "primaryGui");
        if (!lua_isnil(L, -1)) {
            result.primaryGui = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "primaryNode");
        if (!lua_isnil(L, -1)) {
            result.primaryNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "detailGui");
        if (!lua_isnil(L, -1)) {
            result.detailGui = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "detailNode");
        if (!lua_isnil(L, -1)) {
            result.detailNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "root");
        if (!lua_isnil(L, -1)) {
            result.root = readUiScreenObject(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "placeholder");
        if (!lua_isnil(L, -1)) {
            result.placeholder = readUiScreenObject(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layout");
        if (!lua_isnil(L, -1)) {
            result.layout = haylen::lua::Stack::read<haylen::ui::NavigationClient::SplitLayout>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Stack readUiNavigationStack(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Stack result;
        lua_getfield(L, table, "gui");
        if (!lua_isnil(L, -1)) {
            result.gui = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "node");
        if (!lua_isnil(L, -1)) {
            result.node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "root");
        if (!lua_isnil(L, -1)) {
            result.root = readUiScreenObject(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Tab readUiNavigationTab(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Tab result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "root");
        if (!lua_isnil(L, -1)) {
            result.root = readUiScreenObject(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiNavigationTab> readUiNavigationTabList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiNavigationTab> items = storage.makeItems<HaylenUiNavigationTab>(count);
        const std::span<haylen::ui::NavigationClient::Tab> values = storage.makeItems<haylen::ui::NavigationClient::Tab>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readUiNavigationTab(L, -1, storage);
            items[position] = haylen::ui::NavigationClient::Tab::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Tabs readUiNavigationTabs(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Tabs result;
        lua_getfield(L, table, "gui");
        if (!lua_isnil(L, -1)) {
            result.gui = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "node");
        if (!lua_isnil(L, -1)) {
            result.node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "tabs");
        if (!lua_isnil(L, -1)) {
            result.tabs = readUiNavigationTabList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selected");
        if (!lua_isnil(L, -1)) {
            result.selected = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Transition readUiNavigationTransition(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Transition result;
        lua_getfield(L, table, "effect");
        if (!lua_isnil(L, -1)) {
            result.effect = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "duration");
        if (!lua_isnil(L, -1)) {
            result.duration = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::ScreenClient readUiScreenObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Screen", object)) {
            return haylen::ui::ScreenClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedScreenProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ScreenClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.Screen", true);
        return haylen::ui::ScreenClient();
    }
};

} // namespace haylen::lua::ui
