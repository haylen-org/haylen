// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3c5506cf9a4d008ef261e3ab715755c7c0494058ee502b347c80f903b1db663a`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperations3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The provider of the service `haylen.graphics3d.BehaviorOperations3D` that a Lua table gives, calling the method of the table with the name of each function. The operations that the nodes of the behavior graphs of models run for the glTF extensions that plugins implement, beside those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability` that the engine runs itself.
class ScriptedBehaviorOperations3DProvider final : public haylen::graphics3d::BehaviorOperations3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBehaviorOperations3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorOperations3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view extension, std::string_view name, haylen::graphics3d::BehaviorOperation3DClient operation, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, extension);
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, operation.getObject(), "haylen.graphics3d.BehaviorOperation3D", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle operation) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, operation);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::graphics3d
