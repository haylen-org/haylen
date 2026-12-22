// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d5cad3eb53535ad9bee2aba70bdb33ded2641473a25e6c191d618006b900b853`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::core {

// The provider of the interface `haylen.core.TypeAccessors` that a Lua table gives, calling the method of the table with the name of each function. The accessors of the objects of a type that a plugin registers through `Types.add`, which the engine calls with the object in `target`, such as the inspector that lists a property or a tween that animates it. A property and a method are named by their place in the definition of the type.
class ScriptedTypeAccessorsProvider final : public haylen::core::TypeAccessorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTypeAccessorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.TypeAccessors";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, target);
            haylen::lua::Stack::push(L, property);
            callMethod(L, 2, 1);
            readResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return readResult;
    }

    void write(HaylenInstance target, std::uint32_t property, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, target);
            haylen::lua::Stack::push(L, property);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) override {
        // clang-format off
        runMethod("invoke", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, target);
            haylen::lua::Stack::push(L, method);
            pushVariantList(L, arguments);
            callMethod(L, 3, 1);
            invokeResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return invokeResult;
    }

    [[nodiscard]] bool isValid(HaylenInstance target) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isValid", [&](lua_State* L) {
                haylen::lua::ContractValues::pushInstance(L, target);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushVariantList(lua_State* L, std::span<const HaylenVariant> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::VariantConverter::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    haylen::core::Variant readResult;
    haylen::core::Variant invokeResult;
};

} // namespace haylen::lua::core
