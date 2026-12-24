// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fd6f697e929ef5b738004ba265f0873dde6717f7ed42ca23700150b09a194e65`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/PickSource3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

// The provider of the interface `haylen.graphics3d.PickSource3D` that a Lua table gives, calling the method of the table with the name of each function. A source of picks of a plugin, which places the instances that the plugin moves by itself. Every function runs on the frame thread, and only in development, while the inspector picks or shows a selection.
class ScriptedPickSource3DProvider final : public haylen::graphics3d::PickSource3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPickSource3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.PickSource3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"place", "move"});
    }

    [[nodiscard]] haylen::graphics3d::PickSource3DClient::Placement place(HaylenHandle instance) override {
        haylen::graphics3d::PickSource3DClient::Placement result{};
        // clang-format off
        runMethod("place", [&](lua_State* L) {
            haylen::lua::Stack::push(L, instance);
            callMethod(L, 1, 1);
            result = readGraphics3dPickSource3DPlacement(L, -1);
        });
        // clang-format on
        return result;
    }

    void move(HaylenHandle instance, const haylen::math::Mat4& transform) override {
        // clang-format off
        runMethod("move", [&](lua_State* L) {
            haylen::lua::Stack::push(L, instance);
            haylen::lua::Stack::push(L, transform);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    [[nodiscard]] static haylen::graphics3d::PickSource3DClient::Placement readGraphics3dPickSource3DPlacement(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::PickSource3DClient::Placement result;
        haylen::lua::ContractValues::readField(L, table, "placed", [&] { result.placed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "movable", [&] { result.movable = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transform", [&] { result.transform = haylen::lua::Stack::read<haylen::math::Mat4>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = haylen::lua::Stack::read<haylen::math::Mat4>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::graphics3d
