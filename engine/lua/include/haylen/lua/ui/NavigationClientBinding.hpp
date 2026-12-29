// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3e09569fa612af8be335d1da03091a0cc2a129d53b53ceb4fcb7e2e064581161`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractStruct.hpp"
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
        static constexpr std::array<luaL_Reg, 26> methods{{
            {"canGoBack", &canGoBack}, {"goBack", &goBack}, {"showMessage", &showMessage}, {"updateMessage", &updateMessage}, {"dismissMessage", &dismissMessage}, {"listenMessage", &listenMessage}, {"createStack", &createStack}, {"push", &push}, {"pop", &pop}, {"popToRoot", &popToRoot}, {"replace", &replace}, {"setEdgeBack", &setEdgeBack}, {"closeStack", &closeStack}, {"createTabs", &createTabs}, {"selectTab", &selectTab}, {"getTabStack", &getTabStack}, {"closeTabs", &closeTabs}, {"createSplit", &createSplit}, {"showDetail", &showDetail}, {"clearDetail", &clearDetail}, {"setSplitLayout", &setSplitLayout}, {"getSplitStack", &getSplitStack}, {"closeSplit", &closeSplit}, {"present", &present}, {"dismiss", &dismiss}, {nullptr, nullptr},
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
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.showMessage(properties, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int updateMessage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto message = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto properties = haylen::lua::VariantConverter::read(L, 3);
            client.updateMessage(message, properties);
            return 0;
        });
        // clang-format on
    }

    static int dismissMessage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto message = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.dismissMessage(message);
            return 0;
        });
        // clang-format on
    }

    static int listenMessage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto message = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto event = haylen::lua::Stack::read<haylen::ui::NavigationClient::MessageEvent>(L, 3);
            const auto heard = haylen::lua::ContractValues::readCallback(L, 4, &pushCUiNavigationMessageReport, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.handCallbacks();
            client.listenMessage(message, event, heard, owner);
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

    static int setEdgeBack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<haylen::ui::NavigationClient::EdgeBack>(L, 2);
            client.setEdgeBack(value);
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

    static void pushCUiNavigationMessageReport(lua_State* L, const void* value) {
        pushUiNavigationMessageReport(L, haylen::core::ContractStruct::read<haylen::ui::NavigationClient::MessageReport>(value));
    }

    static void pushUiNavigationMessageReport(lua_State* L, const haylen::ui::NavigationClient::MessageReport& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.event);
        lua_setfield(L, -2, "event");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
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

    [[nodiscard]] static haylen::ui::NavigationClient::Presentation readUiNavigationPresentation(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Presentation result;
        haylen::lua::ContractValues::requireField(L, table, "screen", [&] { result.screen = readUiScreenObject(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "options", [&] { result.options = readUiNavigationPresentationOptions(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::ui::NavigationClient::Split readUiNavigationSplit(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Split result;
        haylen::lua::ContractValues::readField(L, table, "primaryGui", [&] { result.primaryGui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "primaryNode", [&] { result.primaryNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "detailGui", [&] { result.detailGui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "detailNode", [&] { result.detailNode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::requireField(L, table, "root", [&] { result.root = readUiScreenObject(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "placeholder", [&] { result.placeholder = readUiScreenObject(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "layout", [&] { result.layout = haylen::lua::Stack::read<haylen::ui::NavigationClient::SplitLayout>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Stack readUiNavigationStack(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Stack result;
        haylen::lua::ContractValues::readField(L, table, "gui", [&] { result.gui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "node", [&] { result.node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "root", [&] { result.root = readUiScreenObject(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "edgeBack", [&] { result.edgeBack = haylen::lua::Stack::read<haylen::ui::NavigationClient::EdgeBack>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Tab readUiNavigationTab(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Tab result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::requireField(L, table, "root", [&] { result.root = readUiScreenObject(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenUiNavigationTab> readUiNavigationTabList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenUiNavigationTab> items = storage.makeItems<HaylenUiNavigationTab>(count);
        const std::span<haylen::ui::NavigationClient::Tab> values = storage.makeItems<haylen::ui::NavigationClient::Tab>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readUiNavigationTab(L, -1, storage); });
            items[position] = haylen::ui::NavigationClient::Tab::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::NavigationClient::Tabs readUiNavigationTabs(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::Tabs result;
        haylen::lua::ContractValues::readField(L, table, "gui", [&] { result.gui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "node", [&] { result.node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "tabs", [&] { result.tabs = readUiNavigationTabList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "selected", [&] { result.selected = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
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
