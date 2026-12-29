// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a4872f2ed13aa56ead0828b26798d667d804860242b1d794f19e7f3ebb496051`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/NavigationProvider.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Navigation` that a Lua table gives, calling the method of the table with the name of each function. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class ScriptedNavigationProvider final : public haylen::ui::NavigationProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigationProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Navigation";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"canGoBack", "goBack", "showMessage", "updateMessage", "dismissMessage", "listenMessage", "createStack", "push", "pop", "popToRoot", "replace", "setEdgeBack", "closeStack", "createTabs", "selectTab", "getTabStack", "closeTabs", "createSplit", "showDetail", "clearDetail", "setSplitLayout", "getSplitStack", "closeSplit", "present", "dismiss"});
    }

    [[nodiscard]] bool canGoBack() override {
        bool result{};
        // clang-format off
        runMethod("canGoBack", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool goBack() override {
        bool result{};
        // clang-format off
        runMethod("goBack", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle showMessage(const haylen::core::Variant& properties, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("showMessage", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, properties);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void updateMessage(HaylenHandle message, const haylen::core::Variant& properties) override {
        // clang-format off
        runMethod("updateMessage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, message);
            haylen::lua::VariantConverter::push(L, properties);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void dismissMessage(HaylenHandle message) override {
        // clang-format off
        runMethod("dismissMessage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, message);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void listenMessage(HaylenHandle message, haylen::ui::NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) override {
        // clang-format off
        runMethod("listenMessage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, message);
            haylen::lua::Stack::push(L, event);
            haylen::lua::ContractValues::pushCallback(L, heard, &callUiNavigationMessageReport);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle createStack(const haylen::ui::NavigationClient::Stack& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("createStack", [&](lua_State* L) {
            pushUiNavigationStack(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void push(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("push", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stack);
            haylen::lua::ContractValues::pushObject(L, screen.getObject(), "haylen.ui.Screen", &lent);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void pop(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition) override {
        // clang-format off
        runMethod("pop", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stack);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void popToRoot(HaylenHandle stack, const haylen::ui::NavigationClient::Transition& transition) override {
        // clang-format off
        runMethod("popToRoot", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stack);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void replace(HaylenHandle stack, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("replace", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stack);
            haylen::lua::ContractValues::pushObject(L, screen.getObject(), "haylen.ui.Screen", &lent);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void setEdgeBack(haylen::ui::NavigationClient::EdgeBack value) override {
        // clang-format off
        runMethod("setEdgeBack", [&](lua_State* L) {
            haylen::lua::Stack::push(L, value);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void closeStack(HaylenHandle stack) override {
        // clang-format off
        runMethod("closeStack", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stack);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle createTabs(const haylen::ui::NavigationClient::Tabs& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("createTabs", [&](lua_State* L) {
            pushUiNavigationTabs(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void selectTab(HaylenHandle tabs, std::string_view id) override {
        // clang-format off
        runMethod("selectTab", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tabs);
            haylen::lua::Stack::push(L, id);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle getTabStack(HaylenHandle tabs, std::string_view id) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("getTabStack", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tabs);
            haylen::lua::Stack::push(L, id);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void closeTabs(HaylenHandle tabs) override {
        // clang-format off
        runMethod("closeTabs", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tabs);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle createSplit(const haylen::ui::NavigationClient::Split& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("createSplit", [&](lua_State* L) {
            pushUiNavigationSplit(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void showDetail(HaylenHandle split, haylen::ui::ScreenClient screen, const haylen::ui::NavigationClient::Transition& transition) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("showDetail", [&](lua_State* L) {
            haylen::lua::Stack::push(L, split);
            haylen::lua::ContractValues::pushObject(L, screen.getObject(), "haylen.ui.Screen", &lent);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void clearDetail(HaylenHandle split, const haylen::ui::NavigationClient::Transition& transition) override {
        // clang-format off
        runMethod("clearDetail", [&](lua_State* L) {
            haylen::lua::Stack::push(L, split);
            pushUiNavigationTransition(L, transition);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setSplitLayout(HaylenHandle split, haylen::ui::NavigationClient::SplitLayout layout) override {
        // clang-format off
        runMethod("setSplitLayout", [&](lua_State* L) {
            haylen::lua::Stack::push(L, split);
            haylen::lua::Stack::push(L, layout);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle getSplitStack(HaylenHandle split) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("getSplitStack", [&](lua_State* L) {
            haylen::lua::Stack::push(L, split);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void closeSplit(HaylenHandle split) override {
        // clang-format off
        runMethod("closeSplit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, split);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle present(const haylen::ui::NavigationClient::Presentation& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("present", [&](lua_State* L) {
            pushUiNavigationPresentation(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void dismiss(HaylenHandle presentation) override {
        // clang-format off
        runMethod("dismiss", [&](lua_State* L) {
            haylen::lua::Stack::push(L, presentation);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void callUiNavigationMessageReport(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        const haylen::ui::NavigationClient::MessageReport value = readUiNavigationMessageReport(L, index);
        const HaylenUiNavigationMessageReport converted = haylen::ui::NavigationClient::MessageReport::toC(value);
        callback.invoke(converted.header);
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

    static void pushUiNavigationPresentation(lua_State* L, const haylen::ui::NavigationClient::Presentation& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::ContractValues::pushObject(L, value.screen.getObject(), "haylen.ui.Screen");
        lua_setfield(L, -2, "screen");
        pushUiNavigationPresentationOptions(L, value.options);
        lua_setfield(L, -2, "options");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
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

    static void pushUiNavigationSplit(lua_State* L, const haylen::ui::NavigationClient::Split& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.primaryGui);
        lua_setfield(L, -2, "primaryGui");
        haylen::lua::Stack::push(L, value.primaryNode);
        lua_setfield(L, -2, "primaryNode");
        haylen::lua::Stack::push(L, value.detailGui);
        lua_setfield(L, -2, "detailGui");
        haylen::lua::Stack::push(L, value.detailNode);
        lua_setfield(L, -2, "detailNode");
        haylen::lua::ContractValues::pushObject(L, value.root.getObject(), "haylen.ui.Screen");
        lua_setfield(L, -2, "root");
        haylen::lua::ContractValues::pushObject(L, value.placeholder.getObject(), "haylen.ui.Screen");
        lua_setfield(L, -2, "placeholder");
        haylen::lua::Stack::push(L, value.layout);
        lua_setfield(L, -2, "layout");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    static void pushUiNavigationStack(lua_State* L, const haylen::ui::NavigationClient::Stack& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.gui);
        lua_setfield(L, -2, "gui");
        haylen::lua::Stack::push(L, value.node);
        lua_setfield(L, -2, "node");
        haylen::lua::ContractValues::pushObject(L, value.root.getObject(), "haylen.ui.Screen");
        lua_setfield(L, -2, "root");
        haylen::lua::Stack::push(L, value.edgeBack);
        lua_setfield(L, -2, "edgeBack");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    static void pushUiNavigationTab(lua_State* L, const haylen::ui::NavigationClient::Tab& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::ContractValues::pushObject(L, value.root.getObject(), "haylen.ui.Screen");
        lua_setfield(L, -2, "root");
    }

    static void pushUiNavigationTabList(lua_State* L, std::span<const HaylenUiNavigationTab> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushUiNavigationTab(L, haylen::ui::NavigationClient::Tab::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiNavigationTabs(lua_State* L, const haylen::ui::NavigationClient::Tabs& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.gui);
        lua_setfield(L, -2, "gui");
        haylen::lua::Stack::push(L, value.node);
        lua_setfield(L, -2, "node");
        pushUiNavigationTabList(L, value.tabs);
        lua_setfield(L, -2, "tabs");
        haylen::lua::Stack::push(L, value.selected);
        lua_setfield(L, -2, "selected");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    static void pushUiNavigationTransition(lua_State* L, const haylen::ui::NavigationClient::Transition& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.effect);
        lua_setfield(L, -2, "effect");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
    }

    [[nodiscard]] static haylen::ui::NavigationClient::MessageReport readUiNavigationMessageReport(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationClient::MessageReport result;
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "event", [&] { result.event = haylen::lua::Stack::read<haylen::ui::NavigationClient::MessageEvent>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reason", [&] { result.reason = haylen::lua::Stack::read<haylen::ui::NavigationClient::MessageReason>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
