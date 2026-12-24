// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `65a6eab09cf53123b44cbd6e3633c22e630298e9dcc44687fe4fa58d75f869cc`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStyleProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.MessageStyle` that a Lua table gives, calling the method of the table with the name of each function. How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown.
class ScriptedMessageStyleProvider final : public haylen::ui::MessageStyleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMessageStyleProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.MessageStyle";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"describe"});
    }

    [[nodiscard]] haylen::ui::MessageStyleClient::Traits describe() override {
        haylen::ui::MessageStyleClient::Traits result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readUiMessageStyleTraits(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::ui::MessageStyleClient::Traits readUiMessageStyleTraits(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::MessageStyleClient::Traits result;
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Position>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "actionDuration", [&] { result.actionDuration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "limit", [&] { result.limit = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "replaces", [&] { result.replaces = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fill", [&] { result.fill = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "corners", [&] { result.corners = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Corners>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "travel", [&] { result.travel = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Travel>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
