// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8009265026cd162884b9035d771cce1e412a492d62567c75e05da25421ff3c01`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ui/ScriptedComponentChildrenProvider.hpp"
#include "haylen/lua/ui/ScriptedPainterProvider.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.ComponentKind` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A kind of node that a plugin adds to the UI, such as a gauge, a waveform or a container that lays its children out in a way of its own, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made.
class ComponentKindClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.ComponentKind";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"create", &create},
            {"destroy", &destroy},
            {"measure", &measure},
            {"arrange", &arrange},
            {"paint", &paint},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readUiComponentKindNode(L, 2, storage);
            const auto result = client.create(options);
            haylen::lua::ContractValues::pushInstance(L, result);
            return 1;
        });
        // clang-format on
    }

    static int destroy(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            client.destroy(node);
            return 0;
        });
        // clang-format on
    }

    static int measure(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto available = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto children = readUiComponentChildrenObject(L, 4, storage);
            const auto result = client.measure(node, available, children);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int arrange(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            const auto children = readUiComponentChildrenObject(L, 4, storage);
            client.arrange(node, bounds, children);
            return 0;
        });
        // clang-format on
    }

    static int paint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto painter = readUiPainterObject(L, 3, storage);
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 4);
            client.paint(node, painter, bounds);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::ComponentChildrenClient readUiComponentChildrenObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.ComponentChildren", object)) {
            return haylen::ui::ComponentChildrenClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedComponentChildrenProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.ComponentChildren", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ComponentChildrenClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.ComponentChildren");
        return haylen::ui::ComponentChildrenClient();
    }

    [[nodiscard]] static haylen::ui::ComponentKindClient::Node readUiComponentKindNode(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::ComponentKindClient::Node result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::ui::PainterClient readUiPainterObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Painter", object)) {
            return haylen::ui::PainterClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedPainterProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.Painter", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::PainterClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.Painter");
        return haylen::ui::PainterClient();
    }
};

} // namespace haylen::lua::ui
