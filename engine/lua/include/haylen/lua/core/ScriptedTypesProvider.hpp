// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `835c7d8aa728e2c37f83e3b32a313511053c8df1e26c4931ee20702120811c97`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/TypesProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.Types` that a Lua table gives, calling the method of the table with the name of each function. The type registry of the engine, which the inspector, tweens by property, serializers and the bindings of every language read: a plugin registers its types with their properties, methods and events, and reads and writes the properties of any registered type by their names, found once.
class ScriptedTypesProvider final : public haylen::core::TypesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTypesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.Types";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::uint32_t add(const haylen::core::TypesClient::Definition& definition, haylen::core::TypeAccessorsClient accessors) override {
        haylen::lua::ContractValues::Lent lent;
        std::uint32_t result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushCoreTypesDefinition(L, definition);
            haylen::lua::ContractValues::pushObject(L, accessors.getObject(), "haylen.core.TypeAccessors", &lent);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t find(std::string_view name) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t findProperty(std::uint32_t type, std::string_view name) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("findProperty", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t findMethod(std::uint32_t type, std::string_view name) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("findMethod", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
        results.clear();
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, target);
            haylen::lua::Stack::push(L, property);
            callMethod(L, 2, 1);
            readResult = haylen::lua::ContractValues::readCallVariant(L, -1, results);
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
        results.clear();
        // clang-format off
        runMethod("invoke", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, target);
            haylen::lua::Stack::push(L, method);
            pushCallVariantList(L, arguments);
            callMethod(L, 3, 1);
            invokeResult = haylen::lua::ContractValues::readCallVariant(L, -1, results);
        });
        // clang-format on
        return invokeResult;
    }

  private:
    static void pushCallVariantList(lua_State* L, std::span<const HaylenVariant> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::VariantConverter::push(L, haylen::core::ContractValues::fromCallVariant(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushCoreTypesDefinition(lua_State* L, const haylen::core::TypesClient::Definition& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.category);
        lua_setfield(L, -2, "category");
        pushCoreTypesPropertyList(L, value.properties);
        lua_setfield(L, -2, "properties");
        pushCoreTypesMethodList(L, value.methods);
        lua_setfield(L, -2, "methods");
    }

    static void pushCoreTypesMarkList(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, static_cast<haylen::core::TypesClient::Mark>(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushCoreTypesMethod(lua_State* L, const haylen::core::TypesClient::Method& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.arity);
        lua_setfield(L, -2, "arity");
    }

    static void pushCoreTypesMethodList(lua_State* L, std::span<const HaylenCoreTypesMethod> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushCoreTypesMethod(L, haylen::core::TypesClient::Method::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushCoreTypesProperty(lua_State* L, const haylen::core::TypesClient::Property& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.access);
        lua_setfield(L, -2, "access");
        pushCoreTypesMarkList(L, value.marks);
        lua_setfield(L, -2, "marks");
        haylen::lua::Stack::push(L, value.unit);
        lua_setfield(L, -2, "unit");
        pushCoreTypesRange(L, value.range);
        lua_setfield(L, -2, "range");
        haylen::lua::VariantConverter::push(L, value.defaultValue);
        lua_setfield(L, -2, "defaultValue");
        haylen::lua::Stack::push(L, value.group);
        lua_setfield(L, -2, "group");
        haylen::lua::Stack::push(L, value.hint);
        lua_setfield(L, -2, "hint");
    }

    static void pushCoreTypesPropertyList(lua_State* L, std::span<const HaylenCoreTypesProperty> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushCoreTypesProperty(L, haylen::core::TypesClient::Property::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushCoreTypesRange(lua_State* L, const haylen::core::TypesClient::Range& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.minimum);
        lua_setfield(L, -2, "minimum");
        haylen::lua::Stack::push(L, value.maximum);
        lua_setfield(L, -2, "maximum");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
    }

    haylen::core::Variant readResult;
    haylen::core::Variant invokeResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::core
