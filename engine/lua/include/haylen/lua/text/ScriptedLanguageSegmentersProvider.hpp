// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6f34957b764e7e46039fae47ac5031d08abb81ea10f967aa35248b078e4af61c`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersProvider.hpp"

namespace haylen::lua::text {

// The provider of the service `haylen.text.LanguageSegmenters` that a Lua table gives, calling the method of the table with the name of each function. The language segmenters, which change what the Unicode rules of the engine find in every text that the engine lays out, in the order they were added, after the one of the engine for Thai. Text that is laid out already is laid out again once a segmenter is added or leaves.
class ScriptedLanguageSegmentersProvider final : public haylen::text::LanguageSegmentersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLanguageSegmentersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.text.LanguageSegmenters";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(haylen::text::LanguageSegmenterClient segmenter, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, segmenter.getObject(), "haylen.text.LanguageSegmenter", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle segmenter) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, segmenter);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::text
