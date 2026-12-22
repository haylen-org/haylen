// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `18ddd0917c85f5f9fc922529d6ca5ced11c44c7ee78915ae63e1b8611321e99d`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/conversation/FunctionsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::conversation {

// The provider of the service `haylen.conversation.Functions` that a Lua table gives, calling the method of the table with the name of each function. The functions that plugins and scripts add to the expressions of conversations, which every walk calls by their names while their owners last.
class ScriptedFunctionsProvider final : public haylen::conversation::FunctionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFunctionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.conversation.Functions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::conversation::FunctionClient function, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, function.getObject(), "haylen.conversation.Function", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle function) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, function);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::conversation
