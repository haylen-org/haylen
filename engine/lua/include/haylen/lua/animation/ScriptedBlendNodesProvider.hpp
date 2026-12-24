// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ea6bf87ace985adf5a2499f4698ad093a43609777bda92e14dfe53185dc1eebf`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/animation/BlendNodesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

// The provider of the service `haylen.animation.BlendNodes` that a Lua table gives, calling the method of the table with the name of each function. The blend nodes that plugins add by name, which animators name with the layers that they blend.
class ScriptedBlendNodesProvider final : public haylen::animation::BlendNodesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBlendNodesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.animation.BlendNodes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::animation::BlendNodeClient node, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, node.getObject(), "haylen.animation.BlendNode", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle node) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::animation::BlendNodeClient find(std::string_view name) override {
        haylen::animation::BlendNodeClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readAnimationBlendNodeObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::animation::BlendNodeClient readAnimationBlendNodeObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.animation.BlendNode", object)) {
            return haylen::animation::BlendNodeClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.animation.BlendNode", "The interface \"haylen.animation.BlendNode\" stays out of Lua. Every animator that blends asks its blend node in every update, which a call across the Lua boundary would make a call for each animator of every frame, so scripts name the blend nodes of plugins on their animators. Implement it in the engine part of the plugin.");
        return haylen::animation::BlendNodeClient();
    }
};

} // namespace haylen::lua::animation
