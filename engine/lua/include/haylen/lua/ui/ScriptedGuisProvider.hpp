// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `90c0871d895ad89836b95399e9b81acf47be40e8b87c25ce5ced705becefe1f6`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/GuisProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Guis` that a Lua table gives, calling the method of the table with the name of each function. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class ScriptedGuisProvider final : public haylen::ui::GuisProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGuisProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Guis";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"mount", "unmount", "set", "get", "replaceChildren", "command", "show", "hide", "isVisible", "setAnchor", "clearAnchor", "listen", "removeListener", "getBounds", "getCount"});
    }

    [[nodiscard]] HaylenHandle mount(const haylen::core::Variant& tree, const haylen::ui::GuisClient::Mount& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("mount", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, tree);
            pushUiGuisMount(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void unmount(HaylenHandle gui) override {
        // clang-format off
        runMethod("unmount", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void set(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties) override {
        // clang-format off
        runMethod("set", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::VariantConverter::push(L, properties);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& get(HaylenHandle gui, std::string_view node, std::string_view property) override {
        // clang-format off
        runMethod("get", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, property);
            callMethod(L, 3, 1);
            getResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getResult;
    }

    void replaceChildren(HaylenHandle gui, std::string_view node, const haylen::core::Variant& children) override {
        // clang-format off
        runMethod("replaceChildren", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::VariantConverter::push(L, children);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void command(HaylenHandle gui, std::string_view node, std::string_view name, const haylen::core::Variant& arguments) override {
        // clang-format off
        runMethod("command", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, name);
            haylen::lua::VariantConverter::push(L, arguments);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    void show(HaylenHandle gui) override {
        // clang-format off
        runMethod("show", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void hide(HaylenHandle gui) override {
        // clang-format off
        runMethod("hide", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isVisible(HaylenHandle gui) override {
        bool result{};
        // clang-format off
        runMethod("isVisible", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setAnchor(HaylenHandle gui, haylen::ui::GuiAnchorClient anchor) override {
        // clang-format off
        runMethod("setAnchor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::ContractValues::pushObject(L, anchor.getObject(), "haylen.ui.GuiAnchor");
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void clearAnchor(HaylenHandle gui) override {
        // clang-format off
        runMethod("clearAnchor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    HaylenHandle listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, event);
            haylen::lua::ContractValues::pushCallback(L, listener, &callUiGuisEvent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 5, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeListener(HaylenHandle listener) override {
        // clang-format off
        runMethod("removeListener", [&](lua_State* L) {
            haylen::lua::Stack::push(L, listener);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle gui, std::string_view node) override {
        haylen::math::Rect2D result{};
        // clang-format off
        runMethod("getBounds", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] HaylenHandle listenAll(HaylenCallback listener, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        const bool given = tryMethod("listenAll", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, listener, &callUiGuisEvent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::GuisProvider::listenAll(listener, owner);
        }
        return result;
    }

  private:
    static void callUiGuisEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::GuisClient::Event value = readUiGuisEvent(L, index, storage);
        const HaylenUiGuisEvent converted = haylen::ui::GuisClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushUiGuisMount(lua_State* L, const haylen::ui::GuisClient::Mount& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.placement);
        lua_setfield(L, -2, "placement");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::Stack::push(L, value.surface);
        lua_setfield(L, -2, "surface");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::ui::GuisClient::Event readUiGuisEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuisClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "gui", [&] { result.gui = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "node", [&] { result.node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "part", [&] { result.part = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "item", [&] { result.item = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "hasIndex", [&] { result.hasIndex = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "index", [&] { result.index = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "cellType", [&] { result.cellType = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::core::Variant getResult;
};

} // namespace haylen::lua::ui
