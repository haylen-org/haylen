#include "ui/PropertyEditorBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "toolkit/StackScope.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

int PropertyEditorBinding::add(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options optionFields(L, 1, {kFields});

    haylen::ui::PropertyEditors::Match match;
    optionFields.read("type", match.type);
    optionFields.read("property", match.property);

    if (lua_getfield(L, 1, "cell") != LUA_TTABLE) {
        return luaL_error(L, "A property editor needs the node table of its cell in \"cell\".");
    }

    haylen::ui::PropertyEditors::Editor editor;
    editor.cell = UiBinding::convertTemplate(L, -1);
    lua_pop(L, 1);

    int owner = 0;
    if (lua_getfield(L, 1, "owner") != LUA_TNIL) {
        lua::Owners::checkOwner(L, -1);
        owner = lua_gettop(L);
    } else {
        lua_pop(L, 1);
        owner = lua::Owners::pushDefault(L);
    }

    auto functions = std::make_shared<Functions>();
    functions->main = lua::Runtime::getMainThread(L);
    functions->show = readFunction(L, "show", owner);
    functions->read = readFunction(L, "read", owner);
    functions->accepts = readFunction(L, "accepts", owner);

    if (!functions->show || !functions->read) {
        return luaL_error(L, "A property editor needs the functions \"show\" and \"read\".");
    }

    // clang-format off
    editor.show = [functions](const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value, haylen::core::Json& fields) {
        show(*functions, field, value, fields);
    };
    editor.read = [functions](const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Json& value) {
        return read(*functions, field, current, changed, value);
    };
    if (functions->accepts) {
        editor.accepts = [functions](const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value) {
            return accepts(*functions, field, value);
        };
    }
    // clang-format on

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    haylen::core::Connection connection = UiBinding::getPlugin(L).getComponents().getPropertyEditors().add(std::move(match), std::move(editor), lifetime);
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    return 1;
}

std::shared_ptr<lua::Owners::Function> PropertyEditorBinding::readFunction(lua_State* L, const char* name, int owner) {
    std::shared_ptr<lua::Owners::Function> function;
    if (lua_getfield(L, 1, name) != LUA_TNIL) {
        lua::Table::requireType(L, name, LUA_TFUNCTION);
        function = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), owner);
    }

    lua_pop(L, 1);
    return function;
}

// The field reaches the functions as a table of what the editor shows: the name and type of the property, whether it is read-only, its range, unit and choices.
void PropertyEditorBinding::pushField(lua_State* L, const haylen::ui::PropertyEditors::Field& field) {
    lua_createtable(L, 0, 8);
    lua::Stack::push(L, field.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, field.type);
    lua_setfield(L, -2, "type");
    lua_pushboolean(L, field.readOnly ? 1 : 0);
    lua_setfield(L, -2, "readOnly");
    if (field.range) {
        lua_pushnumber(L, field.range->min);
        lua_setfield(L, -2, "min");
        lua_pushnumber(L, field.range->max);
        lua_setfield(L, -2, "max");
        lua_pushnumber(L, field.range->step);
        lua_setfield(L, -2, "step");
    }

    if (!field.unit.empty()) {
        lua::Stack::push(L, field.unit);
        lua_setfield(L, -2, "unit");
    }

    if (!field.choices.empty()) {
        lua_createtable(L, static_cast<int>(field.choices.size()), 0);
        lua_Integer place = 1;
        for (const std::string& choice : field.choices) {
            lua::Stack::push(L, choice);
            lua_rawseti(L, -2, place++);
        }

        lua_setfield(L, -2, "choices");
    }
}

bool PropertyEditorBinding::push(lua_State* L, const std::shared_ptr<lua::Owners::Function>& function) {
    return function && function->push(L);
}

// The function returns a table of the fields that the cell binds, which join the fields the inspector gives the row.
void PropertyEditorBinding::show(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value, haylen::core::Json& fields) {
    lua_State* L = functions.main;
    const lua::StackScope scope(L);
    if (!push(L, functions.show)) {
        return;
    }

    pushField(L, field);
    lua::VariantConverter::push(L, value);
    lua::Runtime::protectedCall(L, 2, 1);
    if (lua_type(L, -1) != LUA_TTABLE) {
        throw std::invalid_argument("The \"show\" function of the property editor of \"" + std::string(field.name) + "\" must return a table of the fields of its cell.");
    }

    fields.update(lua::JsonConverter::read(L, -1));
}

// The function returns the new value, or `nil` and a sentence for a change that makes no value, which keeps the value as it was.
haylen::core::Variant PropertyEditorBinding::read(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Json& value) {
    lua_State* L = functions.main;
    const lua::StackScope scope(L);
    if (!push(L, functions.read)) {
        throw std::invalid_argument("The property editor of \"" + std::string(field.name) + "\" ended with its owner.");
    }

    pushField(L, field);
    lua::VariantConverter::push(L, current);
    lua::Stack::push(L, changed);
    lua::JsonConverter::push(L, value);
    lua::Runtime::protectedCall(L, 4, 2);
    if (lua_isnil(L, -2) && lua_type(L, -1) == LUA_TSTRING) {
        throw std::invalid_argument(lua::Stack::read<std::string>(L, -1));
    }

    return lua::VariantConverter::read(L, -2);
}

bool PropertyEditorBinding::accepts(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value) {
    lua_State* L = functions.main;
    const lua::StackScope scope(L);
    if (!push(L, functions.accepts)) {
        return false;
    }

    pushField(L, field);
    lua::VariantConverter::push(L, value);
    lua::Runtime::protectedCall(L, 2, 1);
    return lua_toboolean(L, -1) != 0;
}

} // namespace haylen::lua::ui
