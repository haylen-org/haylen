#include "haylen/lua/TypeObjects.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/SimilarName.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua {

void TypeObjects::push(lua_State* L, const haylen::core::TypeDescriptor& type, void* object) {
    if (!type.checksValidity()) {
        throw std::invalid_argument(std::format("The type \"{}\" does not tell when its objects stop being usable, so scripts cannot hold them. Register it with a check of whether an object is still usable.", type.getName()));
    }

    auto* stored = static_cast<Object*>(lua_newuserdatauv(L, sizeof(Object), 0));
    *stored = Object{&type, object};
    pushMetatable(L, type);
    lua_setmetatable(L, -2);
}

std::optional<TypeObjects::Object> TypeObjects::test(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TUSERDATA || lua_getmetatable(L, index) == 0) {
        return std::nullopt;
    }

    const bool isObject = lua_getfield(L, -1, kMarker) == LUA_TBOOLEAN;
    lua_pop(L, 2);
    if (!isObject) {
        return std::nullopt;
    }

    return *static_cast<Object*>(lua_touserdata(L, index));
}

// Each type has one metatable, whose `__index` keeps the functions of the methods it already found, so a method is looked up once.
void TypeObjects::pushMetatable(lua_State* L, const haylen::core::TypeDescriptor& type) {
    const std::string name = kMetatablePrefix + type.getName();
    if (!Userdata::newMetatable(L, name.c_str())) {
        return;
    }

    lua_pushstring(L, type.getName().c_str());
    lua_setfield(L, -2, "__name");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, kMarker);

    lua_newtable(L);
    lua_pushcclosure(L, &Binding::native<&index>, 1);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, &Binding::native<&newIndex>);
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, &Binding::native<&equal>);
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, &Binding::native<&toString>);
    lua_setfield(L, -2, "__tostring");
}

TypeObjects::Object& TypeObjects::check(lua_State* L, int index) {
    if (!test(L, index)) {
        ValueCheck::failType(L, index, "object of a registered type");
    }

    auto& object = *static_cast<Object*>(lua_touserdata(L, index));
    if (!object.type->isValid(object.pointer)) {
        throw std::logic_error(std::format("The \"{}\" is no longer usable, since whoever made it let go of it. Stop using it once it ends.", object.type->getName()));
    }

    return object;
}

int TypeObjects::index(lua_State* L) {
    const Object& object = check(L, 1);
    if (lua_type(L, 2) != LUA_TSTRING) {
        throw std::invalid_argument(std::format("Read a \"{}\" by the names of its properties and methods.", object.type->getName()));
    }

    lua_pushvalue(L, 2);
    if (lua_rawget(L, lua_upvalueindex(1)) == LUA_TFUNCTION) {
        return 1;
    }

    lua_pop(L, 1);
    const std::string_view name = lua_tostring(L, 2);
    if (const haylen::core::TypeDescriptor::Property* property = object.type->findProperty(name)) {
        const haylen::core::Variant value = object.type->read(object.pointer, *property);
        VariantConverter::pushProperty(L, *property, value);
        return 1;
    }

    const haylen::core::TypeDescriptor::Method* method = object.type->findMethod(name);
    if (method == nullptr) {
        haylen::core::SimilarName similar(name);
        for (const haylen::core::TypeDescriptor::Property& known : object.type->getProperties()) {
            similar.offer(known.getName());
        }

        for (const haylen::core::TypeDescriptor::Method& known : object.type->getMethods()) {
            similar.offer(known.getName());
        }

        throw std::invalid_argument(std::format("The \"{}\" has no property or method \"{}\".{}", object.type->getName(), name, similar.getQuestion()));
    }

    lua_pushlightuserdata(L, const_cast<haylen::core::TypeDescriptor::Method*>(method));
    lua_pushcclosure(L, &Binding::native<&call>, 1);
    lua_pushvalue(L, 2);
    lua_pushvalue(L, -2);
    lua_rawset(L, lua_upvalueindex(1));
    return 1;
}

int TypeObjects::newIndex(lua_State* L) {
    const Object& object = check(L, 1);
    const std::string_view name = luaL_checkstring(L, 2);
    const haylen::core::TypeDescriptor::Property* property = object.type->findProperty(name);
    if (property == nullptr) {
        throw std::invalid_argument(std::format("The \"{}\" has no property \"{}\".{}", object.type->getName(), name, haylen::core::SimilarName::ask(name, object.type->getProperties(), &haylen::core::TypeDescriptor::Property::getName)));
    }

    if (property->isReadOnly() || object.type->getCategory() == haylen::core::TypeDescriptor::Category::Event) {
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" is read-only.", name, object.type->getName()));
    }

    const bool refers = property->getKind() == haylen::core::Variant::Kind::Object;
    const haylen::core::Variant value = refers ? VariantConverter::readCallValue(L, 3) : VariantConverter::readProperty(L, 3, *property);
    object.type->write(object.pointer, *property, value);
    return 0;
}

// Calls a method with the object before its arguments, as `object:method(...)` does.
int TypeObjects::call(lua_State* L) {
    const auto& method = *static_cast<const haylen::core::TypeDescriptor::Method*>(lua_touserdata(L, lua_upvalueindex(1)));
    const std::optional<Object> self = test(L, 1);
    if (!self || !self->type->isA(method.getOwner())) {
        throw std::invalid_argument(std::format("Call the method \"{}\" of \"{}\" with \":\", so its object comes first.", method.getName(), method.getOwner().getName()));
    }

    const Object& object = check(L, 1);
    const auto count = static_cast<std::size_t>(lua_gettop(L) - 1);
    if (count != method.getArity()) {
        throw std::invalid_argument(std::format("The method \"{}\" of \"{}\" takes {} arguments, not {}.", method.getName(), object.type->getName(), method.getArity(), count));
    }

    std::vector<haylen::core::Variant> arguments;
    arguments.reserve(count);
    for (std::size_t argument = 0; argument < count; ++argument) {
        arguments.push_back(VariantConverter::readCallValue(L, static_cast<int>(argument) + 2));
    }

    const haylen::core::Variant result = object.type->invoke(object.pointer, method, arguments);
    VariantConverter::push(L, result);
    return 1;
}

int TypeObjects::equal(lua_State* L) {
    const std::optional<Object> left = test(L, 1);
    const std::optional<Object> right = test(L, 2);
    lua_pushboolean(L, left && right && left->pointer == right->pointer && left->type == right->type);
    return 1;
}

int TypeObjects::toString(lua_State* L) {
    const std::optional<Object> object = test(L, 1);
    lua_pushfstring(L, "%s: %p", object->type->getName().c_str(), object->pointer);
    return 1;
}

} // namespace haylen::lua
