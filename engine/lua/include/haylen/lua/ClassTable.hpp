#pragma once

#include <lua.hpp>

namespace haylen::lua {

// The metatable of a bound type while `ClassBuilder` fills it, with everything that is the same for every type: the tables of its methods and properties and the functions that find a member by its name. The tables, the name of the type and the functions for the keys that no table holds are the upvalues of those functions, so one copy of them serves every type of the engine and the apps.
class ClassTable {
  protected:
    ClassTable(lua_State* L, const char* name);
    ~ClassTable() = default;

    ClassTable(const ClassTable&) = delete;
    ClassTable& operator=(const ClassTable&) = delete;

    // Adds a method. A name that the type already has throws `std::logic_error`, for a method and a property alike.
    void addFunction(const char* name, lua_CFunction callable);

    // Adds a property, which no script writes without a setter.
    void addProperty(const char* name, lua_CFunction getter, lua_CFunction setter);
    void addMeta(const char* name, lua_CFunction callable);

    // Sends the integer keys, or the names that no method or property holds, to the getter and the setter.
    void setIndexer(lua_CFunction getter, lua_CFunction setter) noexcept;
    void setNamed(lua_CFunction getter, lua_CFunction setter) noexcept;

    // Sets what the tables hold on the metatable and takes them from the stack.
    void finish();

    lua_State* state;
    int metatable = 0;

  private:
    // The upvalues of the functions that find a member: the tables they look in, the name of the type and the function for the other keys, if any.
    static constexpr int kMethods = 1;
    static constexpr int kGetters = 2;
    static constexpr int kReadName = 3;
    static constexpr int kReadOther = 4;
    static constexpr int kSetters = 1;
    static constexpr int kWriteName = 2;
    static constexpr int kWriteOther = 3;

    void requireNewName(const char* name);

    // Pushes the member that the key names, a method or what the getter of a property returns, and returns whether a table holds it.
    static bool findMember(lua_State* L, int& results);

    // Runs the setter of the property that the key names, and returns whether a table holds it.
    static bool writeProperty(lua_State* L, int& results);

    static int refuseMember(lua_State* L);
    static int refuseProperty(lua_State* L);
    static int index(lua_State* L);
    static int indexWithIntegers(lua_State* L);
    static int indexWithNames(lua_State* L);
    static int newIndex(lua_State* L);
    static int newIndexWithIntegers(lua_State* L);
    static int newIndexWithNames(lua_State* L);

    const char* typeName;
    int methods = 0;
    int getters = 0;
    int setters = 0;
    lua_CFunction indexGetter = nullptr;
    lua_CFunction indexSetter = nullptr;
    lua_CFunction nameGetter = nullptr;
    lua_CFunction nameSetter = nullptr;
};

} // namespace haylen::lua
