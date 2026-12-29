// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ad427f2a6af8d446c407e099b2e766fd5b3fc2319275b4f30dcbd549ae3780d2`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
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

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "find", "describe", "findProperty", "findMethod", "read", "write", "invoke"});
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

    [[nodiscard]] haylen::core::TypesClient::Description describe(std::uint32_t type) override {
        results.clear();
        haylen::core::TypesClient::Description result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            callMethod(L, 1, 1);
            result = readCoreTypesDescription(L, -1, results);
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
        haylen::lua::Stack::push(L, value.min);
        lua_setfield(L, -2, "min");
        haylen::lua::Stack::push(L, value.max);
        lua_setfield(L, -2, "max");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
    }

    [[nodiscard]] static haylen::core::TypesClient::Description readCoreTypesDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "category", [&] { result.category = haylen::lua::Stack::read<haylen::core::TypesClient::Category>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "base", [&] { result.base = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "eventName", [&] { result.eventName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "properties", [&] { result.properties = readCoreTypesPropertyDescriptionList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "methods", [&] { result.methods = readCoreTypesMethodList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::core::TypesClient::EnumValue readCoreTypesEnumValue(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::EnumValue result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<std::int64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenCoreTypesEnumValue> readCoreTypesEnumValueList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenCoreTypesEnumValue> items = storage.makeItems<HaylenCoreTypesEnumValue>(count);
        const std::span<haylen::core::TypesClient::EnumValue> values = storage.makeItems<haylen::core::TypesClient::EnumValue>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readCoreTypesEnumValue(L, -1, storage); });
            items[position] = haylen::core::TypesClient::EnumValue::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static std::span<const uint32_t> readCoreTypesMarkList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = static_cast<std::uint32_t>(haylen::lua::Stack::read<haylen::core::TypesClient::Mark>(L, -1)); });
        }
        return items;
    }

    [[nodiscard]] static haylen::core::TypesClient::Method readCoreTypesMethod(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Method result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "arity", [&] { result.arity = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenCoreTypesMethod> readCoreTypesMethodList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenCoreTypesMethod> items = storage.makeItems<HaylenCoreTypesMethod>(count);
        const std::span<haylen::core::TypesClient::Method> values = storage.makeItems<haylen::core::TypesClient::Method>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readCoreTypesMethod(L, -1, storage); });
            items[position] = haylen::core::TypesClient::Method::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::core::TypesClient::Property readCoreTypesProperty(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Property result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::core::TypesClient::Kind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "access", [&] { result.access = haylen::lua::Stack::read<haylen::core::TypesClient::Access>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "marks", [&] { result.marks = readCoreTypesMarkList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "unit", [&] { result.unit = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "range", [&] { result.range = readCoreTypesRange(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "defaultValue", [&] { result.defaultValue = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "group", [&] { result.group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "hint", [&] { result.hint = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::core::TypesClient::PropertyDescription readCoreTypesPropertyDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::PropertyDescription result;
        haylen::lua::ContractValues::readField(L, table, "property", [&] { result.property = readCoreTypesProperty(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "nullable", [&] { result.nullable = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasItemKind", [&] { result.hasItemKind = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "itemKind", [&] { result.itemKind = haylen::lua::Stack::read<haylen::core::TypesClient::Kind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "objectType", [&] { result.objectType = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "enumValues", [&] { result.enumValues = readCoreTypesEnumValueList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "choices", [&] { result.choices = readStringList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenCoreTypesPropertyDescription> readCoreTypesPropertyDescriptionList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenCoreTypesPropertyDescription> items = storage.makeItems<HaylenCoreTypesPropertyDescription>(count);
        const std::span<haylen::core::TypesClient::PropertyDescription> values = storage.makeItems<haylen::core::TypesClient::PropertyDescription>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readCoreTypesPropertyDescription(L, -1, storage); });
            items[position] = haylen::core::TypesClient::PropertyDescription::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::core::TypesClient::Range readCoreTypesRange(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Range result;
        haylen::lua::ContractValues::readField(L, table, "min", [&] { result.min = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "max", [&] { result.max = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    haylen::core::Variant readResult;
    haylen::core::Variant invokeResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::core
