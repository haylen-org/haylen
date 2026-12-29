// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e9a57a0fc8ccd7e256aa5ffd2d0e9d5d7f415bebbeb7df6b272053469658aea4`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/CurveShapesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.CurveShapes` that a Lua table gives, calling the method of the table with the name of each function. The shapes of response curves that plugins add by name, which the considerations of utility selectors name as their shape.
class ScriptedCurveShapesProvider final : public haylen::ai::CurveShapesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCurveShapesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.CurveShapes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::ai::CurveShapeClient entry, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, entry.getObject(), "haylen.ai.CurveShape", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle entry) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, entry);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ai::CurveShapeClient find(std::string_view name) override {
        haylen::ai::CurveShapeClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readAiCurveShapeObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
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
