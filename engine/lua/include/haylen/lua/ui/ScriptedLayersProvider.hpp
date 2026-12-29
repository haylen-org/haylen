// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f22dc1bfa880695ccadfcf1a376378e380e7159e0afb52261220cf2757fa2fcd`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/LayersProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Layers` that a Lua table gives, calling the method of the table with the name of each function. The layers that plugins add to the layer stack of the UI.
class ScriptedLayersProvider final : public haylen::ui::LayersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLayersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Layers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(haylen::ui::LayerClient layer, std::int32_t order, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, layer.getObject(), "haylen.ui.Layer", &lent);
            haylen::lua::Stack::push(L, order);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle layer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, layer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
