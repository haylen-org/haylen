#pragma once

#include <optional>

#include "haylen/core/TypeDescriptor.hpp"

struct lua_State;

namespace haylen::lua {

// Shows the objects of every type of the type registry to scripts without a binding of their own, such as the types that a plugin of C registers through the contract: each object is a userdata whose properties scripts read and write by their names and whose methods they call with `:`, with every value moving through `VariantConverter`. Each access first asks the type whether the object is still usable, so a script that keeps an object after its plugin let go of it gets an error instead of reaching freed memory.
class TypeObjects final {
  public:
    struct Object {
        const haylen::core::TypeDescriptor* type = nullptr;
        void* pointer = nullptr;
    };

    // Pushes the object, which must be of the type or of a type that derives from it. Throws `std::invalid_argument` for a type that cannot tell whether its objects are still usable, since a script may keep the object longer than whoever handed it over.
    static void push(lua_State* L, const haylen::core::TypeDescriptor& type, void* object);

    // Returns the object at the index, or nothing for a value that is no object of a registered type.
    [[nodiscard]] static std::optional<Object> test(lua_State* L, int index);

  private:
    static constexpr const char* kMetatablePrefix = "haylen.object.";

    // The field that marks the metatables of these objects, so `test` tells them from every other userdata.
    static constexpr const char* kMarker = "__haylenObject";

    static void pushMetatable(lua_State* L, const haylen::core::TypeDescriptor& type);
    [[nodiscard]] static Object& check(lua_State* L, int index);
    static int index(lua_State* L);
    static int newIndex(lua_State* L);
    static int call(lua_State* L);
    static int equal(lua_State* L);
    static int toString(lua_State* L);
};

} // namespace haylen::lua
