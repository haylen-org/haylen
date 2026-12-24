// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dab2fe477ba3c992a7118090b2b725dd8f81cc8737ea56270142508fc63fe335`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/conversation/StepTypesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/conversation/ScriptedStepTypeProvider.hpp"

namespace haylen::lua::conversation {

// The client of the service `haylen.conversation.StepTypes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The kinds of steps that plugins and scripts add to conversations, which a step names by their keys while their owners last.
class StepTypesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.conversation.StepTypes";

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
            const haylen::conversation::StepTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto type = readConversationStepTypeObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(key, type, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::StepTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto type = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(type);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::conversation::StepTypeClient readConversationStepTypeObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.conversation.StepType", object)) {
            return haylen::conversation::StepTypeClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::conversation::ScriptedStepTypeProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.conversation.StepType", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::conversation::StepTypeClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.conversation.StepType");
        return haylen::conversation::StepTypeClient();
    }
};

} // namespace haylen::lua::conversation
