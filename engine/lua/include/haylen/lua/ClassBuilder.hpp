#pragma once

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <tuple>
#include <type_traits>

#include "haylen/core/FunctionTraits.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/MissingMember.hpp"
#include "haylen/lua/NativeProperty.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeTable.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// Builds the metatable of a bound type with methods, read-write properties and metamethods. Unknown keys raise errors. A name that the type already has throws `std::logic_error`, since the second member would hide the first. Number, `Vec2`, `Vec3`, `Quat` and `Color` fields and accessors are also recorded as native properties, which tweens animate without running Lua. The metatable keeps the getters of the properties under `__properties` and their setters under `__writable`, which the inspector of the debug tools reads to list and edit the properties of any bound object.
template <Bound T> class ClassBuilder final {
  public:
    explicit ClassBuilder(lua_State* L) : state(L) {
        Userdata::newMetatable(L, Type<T>::kName);
        metatable = lua_gettop(L);
        TypeTable::add<T>(L, metatable);
        lua_newtable(L);
        methods = lua_gettop(L);
        lua_newtable(L);
        getters = lua_gettop(L);
        lua_newtable(L);
        setters = lua_gettop(L);
    }

    ClassBuilder(const ClassBuilder&) = delete;
    ClassBuilder& operator=(const ClassBuilder&) = delete;

    ClassBuilder& function(const char* name, lua_CFunction callable) {
        requireNewName(name);
        lua_pushcfunction(state, callable);
        lua_setfield(state, methods, name);
        return *this;
    }

    template <auto Method> ClassBuilder& method(const char* name) {
        return function(name, &Binding::method<Method>);
    }

    ClassBuilder& property(const char* name, lua_CFunction getter, lua_CFunction setter = nullptr) {
        requireNewName(name);
        lua_pushcfunction(state, getter);
        lua_setfield(state, getters, name);

        if (setter != nullptr) {
            lua_pushcfunction(state, setter);
            lua_setfield(state, setters, name);
        }

        return *this;
    }

    template <auto Member> ClassBuilder& field(const char* name) {
        using Field = typename haylen::core::FunctionTraits<decltype(Member)>::Field;
        if constexpr (NativeProperty::kindOf<Field>().has_value()) {
            NativeProperty::record(state, metatable, name, fieldProperty<Member>);
        }

        return property(name, &Binding::getField<Member>, &Binding::setField<Member>);
    }

    // Exposes a field whose new values pass `Check` first, a static function that throws `std::invalid_argument` with the sentence that says what the field takes, both when Lua sets the field and when a tween writes it.
    template <auto Member, auto Check> ClassBuilder& checkedField(const char* name) {
        using Field = typename haylen::core::FunctionTraits<decltype(Member)>::Field;
        if constexpr (NativeProperty::kindOf<Field>().has_value()) {
            NativeProperty::record(state, metatable, name, checkedFieldProperty<Member, Check>);
        }

        return property(name, &Binding::getField<Member>, &setChecked<Member, Check>);
    }

    // Exposes a getter and setter pair of member functions as a read-write property.
    template <auto Getter, auto Setter> ClassBuilder& accessor(const char* name) {
        using Value = std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>;
        if constexpr (NativeProperty::kindOf<Value>().has_value()) {
            NativeProperty::record(state, metatable, name, accessorProperty<Getter, Setter>);
        }

        return property(name, &Binding::method<Getter>, &setThrough<Setter>);
    }

    // Exposes a getter and setter pair of a handle to something that may go before the handle, such as a physics body, whose `isValid` turns false once it went. A tween of the property ends then, as it ends for an object that was released.
    template <auto Getter, auto Setter> ClassBuilder& liveAccessor(const char* name) {
        using Value = std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>;
        static_assert(NativeProperty::kindOf<Value>().has_value(), "A live accessor reads a value that tweens animate.");
        NativeProperty::record(state, metatable, name, liveAccessorProperty<Getter, Setter>);
        return property(name, &Binding::method<Getter>, &setThrough<Setter>);
    }

    template <auto Outer, auto Inner> ClassBuilder& nestedField(const char* name) {
        using Field = typename haylen::core::FunctionTraits<decltype(Inner)>::Field;
        if constexpr (NativeProperty::kindOf<Field>().has_value()) {
            NativeProperty::record(state, metatable, name, nestedProperty<Outer, Inner>);
        }

        return property(name, &Binding::getNestedField<Outer, Inner>, &Binding::setNestedField<Outer, Inner>);
    }

    // Sends integer keys to the getter and the setter before any method or property, such as the values of a buffer. They receive the object, the key and, for the setter, the value.
    ClassBuilder& indexer(lua_CFunction getter, lua_CFunction setter) {
        indexGetter = getter;
        indexSetter = setter;
        return *this;
    }

    // Sends the names that no method or property holds to the getter and the setter, such as the properties that the kind of a UI node describes. They receive the object, the name and, for the setter, the value.
    ClassBuilder& named(lua_CFunction getter, lua_CFunction setter) {
        nameGetter = getter;
        nameSetter = setter;
        return *this;
    }

    ClassBuilder& meta(const char* name, lua_CFunction callable) {
        lua_pushcfunction(state, callable);
        lua_setfield(state, metatable, name);
        return *this;
    }

    void install() {
        if constexpr (FinalizedBound<T>) {
            lua_pushcfunction(state, &collect);
            lua_setfield(state, metatable, "__gc");
        }

        lua_pushvalue(state, getters);
        lua_setfield(state, metatable, "__properties");
        lua_pushvalue(state, setters);
        lua_setfield(state, metatable, "__writable");

        lua_pushvalue(state, methods);
        lua_pushvalue(state, getters);

        if (indexGetter != nullptr) {
            lua_pushcfunction(state, indexGetter);
            lua_pushcclosure(state, &indexWithIntegers, 3);
        } else if (nameGetter != nullptr) {
            lua_pushcfunction(state, nameGetter);
            lua_pushcclosure(state, &indexWithNames, 3);
        } else {
            lua_pushcclosure(state, &index, 2);
        }

        lua_setfield(state, metatable, "__index");

        lua_pushvalue(state, setters);

        if (indexSetter != nullptr) {
            lua_pushcfunction(state, indexSetter);
            lua_pushcclosure(state, &newIndexWithIntegers, 2);
        } else if (nameSetter != nullptr) {
            lua_pushcfunction(state, nameSetter);
            lua_pushcclosure(state, &newIndexWithNames, 2);
        } else {
            lua_pushcclosure(state, &newIndex, 1);
        }

        lua_setfield(state, metatable, "__newindex");

        lua_settop(state, metatable - 1);
    }

  private:
    void requireNewName(const char* name) {
        const int top = lua_gettop(state);
        const bool taken = lua_getfield(state, methods, name) != LUA_TNIL || lua_getfield(state, getters, name) != LUA_TNIL;
        lua_settop(state, top);
        if (taken) {
            lua_settop(state, metatable - 1);
            throw std::logic_error(std::format("The type \"{}\" has two members with the name \"{}\". Give each member a name of its own.", Type<T>::kName, name));
        }
    }

    // Returns the object a userdata block of the type holds, or null when a shared object was released or the owner of a weak one destroyed it.
    [[nodiscard]] static T* objectOf(void* storage) noexcept {
        auto* stored = static_cast<typename Type<T>::Storage*>(storage);
        if constexpr (SharedBound<T>) {
            return stored->get();
        } else if constexpr (WeakBound<T>) {
            return stored->lock().get();
        } else {
            return stored;
        }
    }

    template <auto Member> static bool readField(void* storage, NativeProperty::Values& values) {
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        NativeProperty::pack(object->*Member, values);
        return true;
    }

    template <auto Member> static bool writeField(void* storage, const NativeProperty::Values& values) {
        using Field = typename haylen::core::FunctionTraits<decltype(Member)>::Field;
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        object->*Member = NativeProperty::unpack<Field>(values);
        return true;
    }

    template <auto Member, auto Check> static bool writeCheckedField(void* storage, const NativeProperty::Values& values) {
        using Field = typename haylen::core::FunctionTraits<decltype(Member)>::Field;
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        const Field value = NativeProperty::unpack<Field>(values);
        Check(value);
        object->*Member = value;
        return true;
    }

    template <auto Member, auto Check> static int setChecked(lua_State* L) {
        using Field = typename haylen::core::FunctionTraits<decltype(Member)>::Field;
        // clang-format off
        return Binding::guarded(L, [L] {
            T& object = Userdata::check<T>(L, 1);
            const Field value = Stack::read<Field>(L, 3);
            Check(value);
            object.*Member = value;
            return 0;
        });
        // clang-format on
    }

    template <auto Outer, auto Inner> static bool readNested(void* storage, NativeProperty::Values& values) {
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        NativeProperty::pack((object->*Outer).*Inner, values);
        return true;
    }

    template <auto Outer, auto Inner> static bool writeNested(void* storage, const NativeProperty::Values& values) {
        using Field = typename haylen::core::FunctionTraits<decltype(Inner)>::Field;
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        (object->*Outer).*Inner = NativeProperty::unpack<Field>(values);
        return true;
    }

    template <auto Getter> static bool readAccessor(void* storage, NativeProperty::Values& values) {
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        NativeProperty::pack((object->*Getter)(), values);
        return true;
    }

    template <auto Getter, auto Setter> static bool writeAccessor(void* storage, const NativeProperty::Values& values) {
        using Value = std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>;
        T* object = objectOf(storage);
        if (object == nullptr) {
            return false;
        }

        (object->*Setter)(NativeProperty::unpack<Value>(values));
        return true;
    }

    template <auto Getter> static bool readLiveAccessor(void* storage, NativeProperty::Values& values) {
        T* object = objectOf(storage);
        if (object == nullptr || !object->isValid()) {
            return false;
        }

        NativeProperty::pack((object->*Getter)(), values);
        return true;
    }

    template <auto Getter, auto Setter> static bool writeLiveAccessor(void* storage, const NativeProperty::Values& values) {
        using Value = std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>;
        T* object = objectOf(storage);
        if (object == nullptr || !object->isValid()) {
            return false;
        }

        (object->*Setter)(NativeProperty::unpack<Value>(values));
        return true;
    }

    // Setters receive the object, the key and the value, the way `__newindex` calls them, so the value sits at index 3.
    template <auto Setter> static int setThrough(lua_State* L) {
        using Value = std::remove_cvref_t<std::tuple_element_t<0, typename haylen::core::FunctionTraits<decltype(Setter)>::Arguments>>;
        // clang-format off
        return Binding::guarded(L, [L] {
            (Userdata::check<T>(L, 1).*Setter)(Stack::read<Value>(L, 3));
            return 0;
        });
        // clang-format on
    }

    template <auto Member> static inline NativeProperty fieldProperty{NativeProperty::kindOf<typename haylen::core::FunctionTraits<decltype(Member)>::Field>().value_or(NativeProperty::Kind::Number), &readField<Member>, &writeField<Member>};
    template <auto Member, auto Check> static inline NativeProperty checkedFieldProperty{NativeProperty::kindOf<typename haylen::core::FunctionTraits<decltype(Member)>::Field>().value_or(NativeProperty::Kind::Number), &readField<Member>, &writeCheckedField<Member, Check>};
    template <auto Outer, auto Inner> static inline NativeProperty nestedProperty{NativeProperty::kindOf<typename haylen::core::FunctionTraits<decltype(Inner)>::Field>().value_or(NativeProperty::Kind::Number), &readNested<Outer, Inner>, &writeNested<Outer, Inner>};
    template <auto Getter, auto Setter> static inline NativeProperty liveAccessorProperty{NativeProperty::kindOf<std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>>().value_or(NativeProperty::Kind::Number), &readLiveAccessor<Getter>, &writeLiveAccessor<Getter, Setter>};
    template <auto Getter, auto Setter> static inline NativeProperty accessorProperty{NativeProperty::kindOf<std::remove_cvref_t<typename haylen::core::FunctionTraits<decltype(Getter)>::Result>>().value_or(NativeProperty::Kind::Number), &readAccessor<Getter>, &writeAccessor<Getter, Setter>};

    // Only the collector calls it, because Lua cannot reach the protected metatable. Dropping the metatable keeps a userdata that another finalizer brings back away from the destroyed object.
    static int collect(lua_State* L)
        requires FinalizedBound<T>
    {
        using Storage = typename Type<T>::Storage;
        static_cast<Storage*>(lua_touserdata(L, 1))->~Storage();
        lua_pushnil(L);
        lua_setmetatable(L, 1);
        Userdata::getCounter<T>().remove();
        return 0;
    }

    static int refuseMember(lua_State* L) {
        MissingMember::raise(L, std::format("The type \"{}\" has no member", Type<T>::kName), 2, {lua_upvalueindex(1), lua_upvalueindex(2)});
    }

    static int refuseProperty(lua_State* L) {
        MissingMember::raise(L, std::format("The type \"{}\" has no writable property", Type<T>::kName), 2, {lua_upvalueindex(1)});
    }

    static int index(lua_State* L) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
            return 1;
        }

        lua_pop(L, 1);

        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(2)) == LUA_TFUNCTION) {
            const lua_CFunction getter = lua_tocfunction(L, -1);
            lua_pop(L, 1);
            return getter(L);
        }

        return Binding::native<&refuseMember>(L);
    }

    static int indexWithIntegers(lua_State* L) {
        if (lua_type(L, 2) == LUA_TNUMBER) {
            return lua_tocfunction(L, lua_upvalueindex(3))(L);
        }

        return index(L);
    }

    static int indexWithNames(lua_State* L) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
            return 1;
        }

        lua_pop(L, 1);
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(2)) == LUA_TFUNCTION) {
            const lua_CFunction getter = lua_tocfunction(L, -1);
            lua_pop(L, 1);
            return getter(L);
        }

        lua_pop(L, 1);
        return lua_tocfunction(L, lua_upvalueindex(3))(L);
    }

    static int newIndexWithNames(lua_State* L) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(1)) == LUA_TFUNCTION) {
            const lua_CFunction setter = lua_tocfunction(L, -1);
            lua_pop(L, 1);
            return setter(L);
        }

        lua_pop(L, 1);
        return lua_tocfunction(L, lua_upvalueindex(2))(L);
    }

    static int newIndexWithIntegers(lua_State* L) {
        if (lua_type(L, 2) == LUA_TNUMBER) {
            return lua_tocfunction(L, lua_upvalueindex(2))(L);
        }

        return newIndex(L);
    }

    static int newIndex(lua_State* L) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(1)) == LUA_TFUNCTION) {
            const lua_CFunction setter = lua_tocfunction(L, -1);
            lua_pop(L, 1);
            return setter(L);
        }

        return Binding::native<&refuseProperty>(L);
    }

    lua_State* state;
    int metatable = 0;
    int methods = 0;
    int getters = 0;
    int setters = 0;
    lua_CFunction indexGetter = nullptr;
    lua_CFunction indexSetter = nullptr;
    lua_CFunction nameGetter = nullptr;
    lua_CFunction nameSetter = nullptr;
};

} // namespace haylen::lua
