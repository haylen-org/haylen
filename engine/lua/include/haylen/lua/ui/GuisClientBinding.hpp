// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cd3bf7fc67e70240c0085da43a42935f196a28f924ab633d1df0a211efcae5b2`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedGuiAnchorProvider.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/Placement.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Guis` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class GuisClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Guis";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 17> methods{{
            {"mount", &mount},
            {"unmount", &unmount},
            {"set", &set},
            {"get", &get},
            {"replaceChildren", &replaceChildren},
            {"command", &command},
            {"show", &show},
            {"hide", &hide},
            {"isVisible", &isVisible},
            {"setAnchor", &setAnchor},
            {"clearAnchor", &clearAnchor},
            {"listen", &listen},
            {"removeListener", &removeListener},
            {"getBounds", &getBounds},
            {"getCount", &getCount},
            {"listenAll", &listenAll},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int mount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::VariantConverter::read(L, 2);
            const auto options = readUiGuisMount(L, 3);
            const auto result = client.mount(tree, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int unmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.unmount(gui);
            return 0;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto properties = haylen::lua::VariantConverter::read(L, 4);
            client.set(gui, node, properties);
            return 0;
        });
        // clang-format on
    }

    static int get(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto result = client.get(gui, node, property);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int replaceChildren(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto children = haylen::lua::VariantConverter::read(L, 4);
            client.replaceChildren(gui, node, children);
            return 0;
        });
        // clang-format on
    }

    static int command(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto arguments = haylen::lua::VariantConverter::read(L, 5);
            client.command(gui, node, name, arguments);
            return 0;
        });
        // clang-format on
    }

    static int show(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.show(gui);
            return 0;
        });
        // clang-format on
    }

    static int hide(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.hide(gui);
            return 0;
        });
        // clang-format on
    }

    static int isVisible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isVisible(gui);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto anchor = readUiGuiAnchorObject(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 3, {}, "\"haylen.ui.Guis\", which took it in \"setAnchor\"");
            client.setAnchor(gui, anchor);
            return 0;
        });
        // clang-format on
    }

    static int clearAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.clearAnchor(gui);
            return 0;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto listener = haylen::lua::ContractValues::readCallback(L, 5, &pushCUiGuisEvent, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 6);
            storage.handCallbacks();
            const auto result = client.listen(gui, node, event, listener, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto listener = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeListener(listener);
            return 0;
        });
        // clang-format on
    }

    static int getBounds(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getBounds(gui, node);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int listenAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto listener = haylen::lua::ContractValues::readCallback(L, 2, &pushCUiGuisEvent, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.handCallbacks();
            const auto result = client.listenAll(listener, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCUiGuisEvent(lua_State* L, const void* value) {
        pushUiGuisEvent(L, haylen::core::ContractStruct::read<haylen::ui::GuisClient::Event>(value));
    }

    static void pushUiGuisEvent(lua_State* L, const haylen::ui::GuisClient::Event& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.gui);
        lua_setfield(L, -2, "gui");
        haylen::lua::Stack::push(L, value.node);
        lua_setfield(L, -2, "node");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::VariantConverter::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.part);
        lua_setfield(L, -2, "part");
        haylen::lua::Stack::push(L, value.item);
        lua_setfield(L, -2, "item");
        haylen::lua::Stack::push(L, value.hasIndex);
        lua_setfield(L, -2, "hasIndex");
        haylen::lua::Stack::push(L, value.index);
        lua_setfield(L, -2, "index");
        haylen::lua::Stack::push(L, value.cellType);
        lua_setfield(L, -2, "cellType");
    }

    [[nodiscard]] static haylen::ui::GuiAnchorClient readUiGuiAnchorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.GuiAnchor", object)) {
            return haylen::ui::GuiAnchorClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedGuiAnchorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.GuiAnchor", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::GuiAnchorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.GuiAnchor");
        return haylen::ui::GuiAnchorClient();
    }

    [[nodiscard]] static haylen::ui::GuisClient::Mount readUiGuisMount(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuisClient::Mount result;
        haylen::lua::ContractValues::readField(L, table, "placement", [&] { result.placement = haylen::lua::Stack::read<haylen::ui::Placement>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layer", [&] { result.layer = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "surface", [&] { result.surface = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
