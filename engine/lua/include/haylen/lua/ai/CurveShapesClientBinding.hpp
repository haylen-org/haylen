// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9f3167cb314f516a69a0ea0eebc3bc9ba021838eaf94734baf5876b1b3fa89c7`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/CurveShapesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.CurveShapes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The shapes of response curves that plugins add by name, which the considerations of utility selectors name as their shape.
class CurveShapesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.CurveShapes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::CurveShapesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto entry = readAiCurveShapeObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, entry, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::CurveShapesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto entry = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(entry);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::CurveShapesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.ai.CurveShape");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ai::CurveShapeClient readAiCurveShapeObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ai.CurveShape", object)) {
            return haylen::ai::CurveShapeClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ai.CurveShape", "Scripts call the objects of the interface \"haylen.ai.CurveShape\" and implement none. A selector evaluates the curve of every consideration of every option in every choice, which a call across the Lua boundary would make many calls of every frame, so scripts name the shapes of plugins in their considerations. Implement it in the engine part of the plugin.");
        return haylen::ai::CurveShapeClient();
    }
};

} // namespace haylen::lua::ai
