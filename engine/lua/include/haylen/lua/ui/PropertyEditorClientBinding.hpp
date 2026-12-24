// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b19fe9baf0d58ea4b8704be7a363c0f48242af82ba2795c7dac794493c91739a`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.PropertyEditor` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. An editor that tools, such as the `inspector`, show a value with in the row of its property. The tool builds the cell that the editor was added with, puts the fields that `show` returns into the nodes that bind them, and hands `read` each field that the person changes.
class PropertyEditorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.PropertyEditor";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"accepts", &accepts},
            {"show", &show},
            {"read", &read},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int accepts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PropertyEditorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readUiPropertyEditorField(L, 2, storage);
            const auto value = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.accepts(field, value);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int show(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PropertyEditorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readUiPropertyEditorField(L, 2, storage);
            const auto value = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.show(field, value);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PropertyEditorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readUiPropertyEditorField(L, 2, storage);
            const auto current = haylen::lua::VariantConverter::read(L, 3);
            const auto changed = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto value = haylen::lua::VariantConverter::read(L, 5);
            const auto result = client.read(field, current, changed, value);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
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

    [[nodiscard]] static haylen::ui::PropertyEditorClient::Field readUiPropertyEditorField(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PropertyEditorClient::Field result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "readOnly", [&] { result.readOnly = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minimum", [&] { result.minimum = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maximum", [&] { result.maximum = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "unit", [&] { result.unit = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "choices", [&] { result.choices = readStringList(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::ui
