// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `234af48073bc05a3eb653730b2892f8f614102c4e0e6ed91d7e90437eed16241`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/debug/ScriptedDebugDrawProvider.hpp"
#include "haylen/lua/debug/ScriptedDrawerProvider.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Drawings` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds of 2D, `bounds2d` for the outlines of the sprites and `navigation3d` for the navigation meshes of 3D. A drawing is on or off by its name, and the drawers that plugins add draw it.
class DrawingsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Drawings";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"add", &add},
            {"remove", &remove},
            {"enable", &enable},
            {"disable", &disable},
            {"isEnabled", &isEnabled},
            {"toggle", &toggle},
            {"draw", &draw},
            {"drawLabel", &drawLabel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto drawer = readDebugDrawerObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, drawer, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto drawer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(drawer);
            return 0;
        });
        // clang-format on
    }

    static int enable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.enable(name);
            return 0;
        });
        // clang-format on
    }

    static int disable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.disable(name);
            return 0;
        });
        // clang-format on
    }

    static int isEnabled(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.isEnabled(name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int toggle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.toggle();
            return 0;
        });
        // clang-format on
    }

    static int draw(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = readDebugDebugDrawObject(L, 2, storage);
            client.draw(target);
            return 0;
        });
        // clang-format on
    }

    static int drawLabel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto position = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto size = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.drawLabel(position, text, size, color);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::debug::DebugDrawClient readDebugDebugDrawObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.DebugDraw", object)) {
            return haylen::debug::DebugDrawClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedDebugDrawProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.DebugDraw", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::DebugDrawClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.DebugDraw");
        return haylen::debug::DebugDrawClient();
    }

    [[nodiscard]] static haylen::debug::DrawerClient readDebugDrawerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.Drawer", object)) {
            return haylen::debug::DrawerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedDrawerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.Drawer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::DrawerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.Drawer");
        return haylen::debug::DrawerClient();
    }
};

} // namespace haylen::lua::debug
