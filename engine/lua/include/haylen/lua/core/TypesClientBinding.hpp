// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e6474b61253d2755e17b4825e8a63e51e2d4012aa6d00f7fe17180904816413b`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/core/ScriptedTypeAccessorsProvider.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Types` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The type registry of the engine, which the inspector, tweens by property, serializers and the bindings of every language read: a plugin registers its types with their properties, methods and events, and reads and writes the properties of any registered type by their names, found once.
class TypesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Types";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"add", &add},
            {"find", &find},
            {"findProperty", &findProperty},
            {"findMethod", &findMethod},
            {"read", &read},
            {"write", &write},
            {"invoke", &invoke},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto definition = readCoreTypesDefinition(L, 2, storage);
            const auto accessors = readCoreTypeAccessorsObject(L, 3, storage);
            const auto result = client.add(definition, accessors);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int findProperty(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.findProperty(type, name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int findMethod(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.findMethod(type, name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto property = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto value = haylen::lua::ContractValues::readCallVariant(L, 4, storage);
            client.write(target, property, value);
            return 0;
        });
        // clang-format on
    }

    static int invoke(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::TypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = haylen::lua::ContractValues::readInstance(L, 2);
            const auto method = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto arguments = readCallVariantList(L, 4, storage);
            const auto result = client.invoke(target, method, arguments);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const HaylenVariant> readCallVariantList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVariant> items = storage.makeItems<HaylenVariant>(count);
        const std::span<haylen::core::Variant> values = storage.makeItems<haylen::core::Variant>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = haylen::lua::ContractValues::readCallVariant(L, -1, storage); });
            items[position] = haylen::core::ContractValues::toCallVariant(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::core::TypeAccessorsClient readCoreTypeAccessorsObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.TypeAccessors", object)) {
            return haylen::core::TypeAccessorsClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::core::ScriptedTypeAccessorsProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::core::TypeAccessorsClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.TypeAccessors", true);
        return haylen::core::TypeAccessorsClient();
    }

    [[nodiscard]] static haylen::core::TypesClient::Definition readCoreTypesDefinition(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Definition result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "category", [&] { result.category = haylen::lua::Stack::read<haylen::core::TypesClient::Category>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "properties", [&] { result.properties = readCoreTypesPropertyList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "methods", [&] { result.methods = readCoreTypesMethodList(L, -1, storage); });
        return result;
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

    [[nodiscard]] static std::span<const HaylenCoreTypesProperty> readCoreTypesPropertyList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenCoreTypesProperty> items = storage.makeItems<HaylenCoreTypesProperty>(count);
        const std::span<haylen::core::TypesClient::Property> values = storage.makeItems<haylen::core::TypesClient::Property>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readCoreTypesProperty(L, -1, storage); });
            items[position] = haylen::core::TypesClient::Property::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::core::TypesClient::Range readCoreTypesRange(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::TypesClient::Range result;
        haylen::lua::ContractValues::readField(L, table, "minimum", [&] { result.minimum = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maximum", [&] { result.maximum = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::core
