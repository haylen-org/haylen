#pragma once

#include <functional>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

struct lua_State;

namespace haylen::lua {

// Pushes the values of the type registry onto the Lua stack: nil, booleans, integers, numbers and strings as Lua values, vectors, rotations and colors as their userdata, and objects through the function that the binding of their type adds, such as the table of a scene. A property that holds an enum pushes the name of its value.
class VariantConverter final {
  public:
    static void push(lua_State* L, const haylen::core::Variant& value);
    static void pushProperty(lua_State* L, const haylen::core::TypeDescriptor::Property& property, const haylen::core::Variant& value);

    // Reads the Lua value at the index as a value for a property of the kind: nil, a boolean, a number, a string, which names the value of an enum or the color of a color property, or the userdata of a vector, rotation or color. Raises a Lua error for a value of another type.
    [[nodiscard]] static haylen::core::Variant read(lua_State* L, int index, haylen::core::Variant::Kind kind);

    // Pushes a table with every property of the object, including those of the bases of its type, and leaves out the properties that hold nil.
    static void pushFields(lua_State* L, const haylen::core::TypeDescriptor& type, const void* object);

    // Lets the values push objects of the C++ type `T` with the function, which pushes one Lua value. The binding of a type adds it when it installs its module.
    template <typename T> static void addObject(void (*pushObject)(lua_State* L, const T& value)) {
        objects.insert_or_assign(std::type_index(typeid(T)), [pushObject](lua_State* L, const void* object) { pushObject(L, *static_cast<const T*>(object)); });
    }

  private:
    using ObjectPusher = std::function<void(lua_State*, const void*)>;

    static std::unordered_map<std::type_index, ObjectPusher>& objects;

    static void pushObject(lua_State* L, const haylen::core::Variant::Object& object);
};

} // namespace haylen::lua
