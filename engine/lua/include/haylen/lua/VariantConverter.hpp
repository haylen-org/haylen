#pragma once

#include <functional>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

struct lua_State;

namespace haylen::lua {

// Moves the values of the type registry between C++ and the Lua stack: nil, booleans, integers, numbers and strings as Lua values, vectors, rotations and colors as their userdata, lists as sequences and maps as tables with text keys, and objects through the function that the binding of their type adds, such as the table of a scene, as the userdata of their type that `lua::RegisteredObjects` pushes, or as a table of their properties for a type whose objects scripts cannot hold. A property that holds an enum pushes the name of its value.
class VariantConverter final {
  public:
    static void push(lua_State* L, const haylen::core::Variant& value);
    static void pushProperty(lua_State* L, const haylen::core::TypeDescriptor::Property& property, const haylen::core::Variant& value);

    // Reads the Lua value at the index as a value for a property of the kind: nil, which a missing argument reads as, a boolean, a number, a string, which names the value of an enum or the color of a color property, the userdata of a vector, rotation or color, or a table for a list or a map. Raises a Lua error for a value of another type.
    [[nodiscard]] static haylen::core::Variant read(lua_State* L, int index, haylen::core::Variant::Kind kind);

    // Reads the Lua value at the index as a value of the property, as the reader by kind does, with each item of a list read by the kind of the items of the property, so a list of vectors takes tables of their numbers as `Stack::read` does. A list property reads a value that is no table by its own type, which the owner of the property refuses with its own sentence.
    [[nodiscard]] static haylen::core::Variant readProperty(lua_State* L, int index, const haylen::core::TypeDescriptor::Property& property);

    // Reads any Lua value that a value holds, by its own type: nil, which a missing argument reads as, a boolean, an integer, a number, a string, the userdata of a vector, rotation or color, and a table, which is a list when its keys are 1 to its length and a map when every key is a string. Raises a Lua error for any other value, such as a function, a table that mixes both kinds of keys or a table nested deeper than `kMaxDepth`, which a table that holds itself reaches.
    [[nodiscard]] static haylen::core::Variant read(lua_State* L, int index);

    // Reads a value for a call that uses it only while it runs, such as an argument of a method: an object of a registered type, which lives as long as its userdata stays on the Lua stack, or any value that `read` takes. Whoever keeps the value reads it with `read`, which refuses an object.
    [[nodiscard]] static haylen::core::Variant readCallValue(lua_State* L, int index);

    // Pushes a table with every property of the object, including those of the bases of its type, and leaves out the properties that hold nil.
    static void pushFields(lua_State* L, const haylen::core::TypeDescriptor& type, const void* object);

    // Lets the values push objects of the C++ type `T` with the function, which pushes one Lua value. The binding of a type adds it when it installs its module.
    template <typename T> static void addObject(void (*pushObject)(lua_State* L, const T& value)) {
        objects.insert_or_assign(std::type_index(typeid(T)), [pushObject](lua_State* L, const void* object) { pushObject(L, *static_cast<const T*>(object)); });
    }

    static constexpr int kMaxDepth = 64;

  private:
    using ObjectPusher = std::function<void(lua_State*, const void*)>;

    static std::unordered_map<std::type_index, ObjectPusher>& objects;

    static void pushObject(lua_State* L, const haylen::core::Variant::Object& object);
    [[nodiscard]] static haylen::core::Variant readValue(lua_State* L, int index, int depth);
    [[nodiscard]] static haylen::core::Variant readTable(lua_State* L, int index, int depth);
    [[nodiscard]] static haylen::core::Variant readList(lua_State* L, int index, int depth);
    [[nodiscard]] static haylen::core::Variant readMap(lua_State* L, int index, int depth);
    [[nodiscard]] static bool isSequence(lua_State* L, int index);
};

} // namespace haylen::lua
