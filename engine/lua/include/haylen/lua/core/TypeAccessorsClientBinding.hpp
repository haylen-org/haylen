// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9698f423f9ec1e7c3e56b6313fd51c718707b9179b548c8a62886c016fa9c39f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.TypeAccessors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The accessors of the objects of a type that a plugin registers through `Types.add`, which the engine calls with the object in `target`, such as the inspector that lists a property or a tween that animates it. A property and a method are named by their place in the definition of the type.
class TypeAccessorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.TypeAccessors";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"read", &read},
            {"write", &write},
            {"invoke", &invoke},
            {"isValid", &isValid},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypeAccessorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto property = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.read(target, property);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypeAccessorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto property = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto value = haylen::lua::VariantConverter::read(L, 4);
            client.write(target, property, value);
            return 0;
        });
        // clang-format on
    }

    static int invoke(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypeAccessorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto method = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto arguments = readVariantList(L, 4, storage);
            const auto result = client.invoke(target, method, arguments);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isValid(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypeAccessorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto result = client.isValid(target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const HaylenVariant> readVariantList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVariant> items = storage.makeItems<HaylenVariant>(count);
        const std::span<haylen::core::Variant> values = storage.makeItems<haylen::core::Variant>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = haylen::lua::VariantConverter::read(L, -1);
            items[position] = haylen::core::ContractValues::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::core
