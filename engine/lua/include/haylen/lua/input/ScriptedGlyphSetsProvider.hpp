// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d7f184745158560b2afc6d97e59c51069ae0b6b0b4baeafc1cecef8d38d9ab4b`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.GlyphSets` that a Lua table gives, calling the method of the table with the name of each function. The sets of glyphs that plugins and the app add. A prompt asks the sets for the glyph of a control from the set added last to the first, and the first set that has one answers.
class ScriptedGlyphSetsProvider final : public haylen::input::GlyphSetsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGlyphSetsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.GlyphSets";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "findGlyph"});
    }

    HaylenHandle add(haylen::input::GlyphSetClient set, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, set.getObject(), "haylen.input.GlyphSet", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle set) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, set);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view findGlyph(std::string_view binding, std::uint32_t gamepad) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("findGlyph", [&](lua_State* L) {
            haylen::lua::Stack::push(L, binding);
            haylen::lua::Stack::push(L, gamepad);
            callMethod(L, 2, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::input
