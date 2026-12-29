// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `443bc75e4cb367c8449642aad7f129ab05bc6949f6edbd6ad82134adf8b7cf41`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/GamepadMappingsClient.hpp"
#include "haylen/input/GamepadMappingsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.GamepadMappings` that a Lua table gives, calling the method of the table with the name of each function. The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one, such as a controller of a small maker. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports. A system that reports no USB ids of its gamepads, such as the GameController framework of Apple platforms, keeps its own labels.
class ScriptedGamepadMappingsProvider final : public haylen::input::GamepadMappingsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGamepadMappingsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.GamepadMappings";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    std::uint32_t add(const haylen::input::GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushInputGamepadMappingsMapping(L, mapping);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(std::uint32_t mapping) noexcept override {
        try {
            // clang-format off
            runMethod("remove", [&](lua_State* L) {
                haylen::lua::Stack::push(L, mapping);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushInputGamepadMappingsMapping(lua_State* L, const haylen::input::GamepadMappingsClient::Mapping& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.vendor);
        lua_setfield(L, -2, "vendor");
        haylen::lua::Stack::push(L, value.product);
        lua_setfield(L, -2, "product");
        haylen::lua::Stack::push(L, value.labels);
        lua_setfield(L, -2, "labels");
    }
};

} // namespace haylen::lua::input
