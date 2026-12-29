// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a6af2c541fd7e577eeaba613d6b7388a41bfa250c9c6fb5e7f214ddc551e3602`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/UsersClient.hpp"
#include "haylen/input/UsersProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Users` that a Lua table gives, calling the method of the table with the name of each function. The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again. Users and gamepads count from 1.
class ScriptedUsersProvider final : public haylen::input::UsersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedUsersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Users";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "pair", "remove", "getGamepadUser", "isLost"});
    }

    std::uint32_t add(const haylen::input::UsersClient::Pairing& pairing, HaylenOwner owner) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushInputUsersPairing(L, pairing);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void pair(std::uint32_t user, const haylen::input::UsersClient::Pairing& pairing) override {
        // clang-format off
        runMethod("pair", [&](lua_State* L) {
            haylen::lua::Stack::push(L, user);
            pushInputUsersPairing(L, pairing);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void remove(std::uint32_t user) noexcept override {
        try {
            // clang-format off
            runMethod("remove", [&](lua_State* L) {
                haylen::lua::Stack::push(L, user);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] std::uint32_t getGamepadUser(std::uint32_t gamepad) noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getGamepadUser", [&](lua_State* L) {
                haylen::lua::Stack::push(L, gamepad);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isLost(std::uint32_t user) override {
        bool result{};
        // clang-format off
        runMethod("isLost", [&](lua_State* L) {
            haylen::lua::Stack::push(L, user);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushInputUsersPairing(lua_State* L, const haylen::input::UsersClient::Pairing& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.keyboard);
        lua_setfield(L, -2, "keyboard");
        haylen::lua::Stack::push(L, value.mouse);
        lua_setfield(L, -2, "mouse");
        haylen::lua::Stack::push(L, value.gamepad);
        lua_setfield(L, -2, "gamepad");
        haylen::lua::Stack::push(L, value.virtualControls);
        lua_setfield(L, -2, "virtualControls");
        haylen::lua::Stack::push(L, value.virtualPrefix);
        lua_setfield(L, -2, "virtualPrefix");
    }
};

} // namespace haylen::lua::input
