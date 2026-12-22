// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `095d5845c802b3134c9037247e583d34e4e41e40326ab44c56518ce323995f6d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.BehaviorTrees` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The behavior trees that plugins make from descriptions and tick by their handles, and the functions that a node of a plugin calls while it ticks to tick its children and to share the values of the blackboard of its tree.
class BehaviorTreesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.BehaviorTrees";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 11> methods{{
            {"create", &create},
            {"release", &release},
            {"tick", &tick},
            {"reset", &reset},
            {"getValue", &getValue},
            {"setValue", &setValue},
            {"tickChild", &tickChild},
            {"resetChild", &resetChild},
            {"getNodeValue", &getNodeValue},
            {"setNodeValue", &setNodeValue},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readAiBehaviorTreesOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(tree);
            return 0;
        });
        // clang-format on
    }

    static int tick(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto deltaSeconds = haylen::lua::Stack::read<float>(L, 3);
            const auto result = client.tick(tree, deltaSeconds);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int reset(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.reset(tree);
            return 0;
        });
        // clang-format on
    }

    static int getValue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tree = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getValue(tree, key);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setValue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tree = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto value = haylen::lua::VariantConverter::read(L, 4);
            client.setValue(tree, key, value);
            return 0;
        });
        // clang-format on
    }

    static int tickChild(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto deltaSeconds = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.tickChild(node, index, deltaSeconds);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int resetChild(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            client.resetChild(node, index);
            return 0;
        });
        // clang-format on
    }

    static int getNodeValue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getNodeValue(node, key);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setNodeValue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::BehaviorTreesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto value = haylen::lua::VariantConverter::read(L, 4);
            client.setNodeValue(node, key, value);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ai::BehaviorTreesClient::Options readAiBehaviorTreesOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::BehaviorTreesClient::Options result;
        lua_getfield(L, table, "description");
        if (!lua_isnil(L, -1)) {
            result.description = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "blackboard");
        if (!lua_isnil(L, -1)) {
            result.blackboard = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ai
