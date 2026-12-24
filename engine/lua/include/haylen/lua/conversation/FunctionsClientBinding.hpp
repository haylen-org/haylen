// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7bc9df824f0c102315ec8450a6041986172f4458eac26e3b0f289d2ad0d25f13`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/conversation/FunctionsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/conversation/ScriptedFunctionProvider.hpp"

namespace haylen::lua::conversation {

// The client of the service `haylen.conversation.Functions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The functions that plugins and scripts add to the expressions of conversations, which every walk calls by their names while their owners last.
class FunctionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.conversation.Functions";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::FunctionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto function = readConversationFunctionObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, function, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::FunctionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto function = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(function);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::conversation::FunctionClient readConversationFunctionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.conversation.Function", object)) {
            return haylen::conversation::FunctionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::conversation::ScriptedFunctionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.conversation.Function", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::conversation::FunctionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.conversation.Function");
        return haylen::conversation::FunctionClient();
    }
};

} // namespace haylen::lua::conversation
