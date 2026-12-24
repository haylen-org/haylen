#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FunctionTraits.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Writes the definition of the C++ type `T` for the type registry, through the static method `describe(TypeBuilder<T>&)` that the type declares next to its class. Fields, getters, setters and methods are named by their member pointers, so the builder makes the accessors of the type registry, the same accessors that the types of plugins hand through the contract, as plain functions that read and write them without allocating.
template <typename T> class TypeBuilder final {
  public:
    // Names the type with the name of its C++ type, such as `Camera2D`.
    TypeBuilder& name(std::string value) {
        definition.name = std::move(value);
        return *this;
    }

    TypeBuilder& category(TypeDescriptor::Category value) noexcept {
        definition.category = value;
        return *this;
    }

    // Takes the properties and methods of a base type, which the registry holds already.
    template <typename Base> TypeBuilder& base() noexcept {
        static_assert(std::is_base_of_v<Base, T> && !std::is_same_v<Base, T>, "A base of a type is a class it derives from.");
        definition.base = &typeid(Base);
        definition.upcast = &upcastTo<Base>;
        definition.constUpcast = &constUpcastTo<Base>;
        return *this;
    }

    // Tells when an object is no longer usable through a const member function that returns whether it is, such as `isValid` of a handle.
    template <auto Check> TypeBuilder& validity() noexcept {
        definition.validity = &checkValidity<Check>;
        return *this;
    }

    // Declares a public data member as a property. A constant member, a `std::string_view` and a pointer to an object that is not constant are read-only, as optional ones are.
    template <auto Member> TypeBuilder& field(std::string propertyName, TypeDescriptor::PropertyOptions options = {}) {
        using Field = typename FunctionTraits<decltype(Member)>::Field;
        using Plain = std::remove_cv_t<Field>;
        constexpr bool kWritable = !std::is_const_v<Field> && !isReadOnlyValue<Plain>();
        TypeDescriptor::Property::Writer writer = nullptr;
        if constexpr (kWritable) {
            writer = &writeField<Member>;
        }

        definition.properties.emplace_back(std::move(propertyName), accessOf<Plain>(&readField<Member>, writer), std::move(options));
        return *this;
    }

    // Declares a public data member of a public data member as a property, such as a field of the settings that an event carries.
    template <auto Outer, auto Inner> TypeBuilder& nested(std::string propertyName, TypeDescriptor::PropertyOptions options = {}) {
        using Field = typename FunctionTraits<decltype(Inner)>::Field;
        using Plain = std::remove_cv_t<Field>;
        constexpr bool kWritable = !std::is_const_v<Field> && !std::is_const_v<typename FunctionTraits<decltype(Outer)>::Field> && !isReadOnlyValue<Plain>();
        TypeDescriptor::Property::Writer writer = nullptr;
        if constexpr (kWritable) {
            writer = &writeNested<Outer, Inner>;
        }

        definition.properties.emplace_back(std::move(propertyName), accessOf<Plain>(&readNested<Outer, Inner>, writer), std::move(options));
        return *this;
    }

    // Declares a read-only property through a const getter.
    template <auto Getter> TypeBuilder& property(std::string propertyName, TypeDescriptor::PropertyOptions options = {}) {
        definition.properties.emplace_back(std::move(propertyName), accessOf<GetterValue<Getter>>(&readGetter<Getter>, nullptr), std::move(options));
        return *this;
    }

    // Declares a property through a const getter and a setter that takes one value.
    template <auto Getter, auto Setter> TypeBuilder& property(std::string propertyName, TypeDescriptor::PropertyOptions options = {}) {
        static_assert(!isMutableObject<GetterValue<Getter>>(), "A property that writes an object takes a pointer to a constant object.");
        static_assert(std::is_same_v<GetterValue<Getter>, Stored<SetterValue<Setter>>>, "The getter and the setter of a property take the same type.");
        definition.properties.emplace_back(std::move(propertyName), accessOf<GetterValue<Getter>>(&readGetter<Getter>, &writeSetter<Setter>), std::move(options));
        return *this;
    }

    // Declares a member function that the console calls, whose arguments and result are values that a variant holds.
    template <auto Function> TypeBuilder& method(std::string methodName) {
        constexpr std::size_t kArity = std::tuple_size_v<typename FunctionTraits<decltype(Function)>::Arguments>;
        definition.methods.emplace_back(std::move(methodName), kArity, &invokeMethod<Function>, nullptr);
        return *this;
    }

    // Takes the values of the properties of a new object of the type, which its default constructor makes, as the defaults of the properties that declare none and refer to no object, such as the settings that a new component starts with.
    TypeBuilder& defaults() noexcept {
        static_assert(std::is_default_constructible_v<T>, "A type takes the defaults of a new object only when its default constructor makes one.");
        fillDefaults = &readDefaults;
        return *this;
    }

    // Takes the defaults from the object that `Make` returns, for a type whose default constructor makes no object to read, such as a handle that stays empty until a factory makes it.
    template <auto Make> TypeBuilder& defaults() noexcept {
        fillDefaults = &readMadeDefaults<Make>;
        return *this;
    }

    // Returns the definition, which the registry takes once.
    [[nodiscard]] TypeDescriptor::Definition take() {
        definition.type = &typeid(T);
        if (fillDefaults != nullptr) {
            fillDefaults(definition);
        }

        return std::move(definition);
    }

  private:
    using DefaultsReader = void (*)(TypeDescriptor::Definition& described);

    template <auto Getter> using GetterValue = std::remove_cvref_t<std::invoke_result_t<decltype(Getter), const T&>>;
    template <auto Setter> using SetterValue = std::remove_cvref_t<std::tuple_element_t<0, typename FunctionTraits<decltype(Setter)>::Arguments>>;

    // A `std::string_view` argument reads from the string that the variant holds.
    template <typename Argument> using Stored = std::conditional_t<std::is_same_v<std::remove_cvref_t<Argument>, std::string_view>, std::string, std::remove_cvref_t<Argument>>;

    // An optional value describes the value it holds, and a pointer describes the type it points to.
    template <typename Value> [[nodiscard]] static TypeDescriptor::Property::Access accessOf(TypeDescriptor::Property::Reader reader, TypeDescriptor::Property::Writer writer) {
        constexpr bool kOptional = Variant::isOptional<Value>();
        using Held = typename std::conditional_t<kOptional, Value, std::optional<Value>>::value_type;
        constexpr std::optional<Variant::Kind> kKind = Variant::kindOf<Held>();
        static_assert(kKind.has_value(), "A property holds a value that a variant holds.");
        TypeDescriptor::Property::Access access{.kind = *kKind, .nullable = kOptional, .reader = reader, .writer = writer};
        if constexpr (*kKind == Variant::Kind::Object) {
            access.objectType = &typeid(std::remove_cv_t<std::remove_pointer_t<Held>>);
        }

        if constexpr (Variant::isVector<Held>()) {
            access.itemKind = Variant::kindOf<typename Held::value_type>();
        }

        if constexpr (std::is_enum_v<Held>) {
            access.enumName = &enumNameOf<Held>;
            access.enumValue = &enumValueOf<Held>;
            access.enumNameAt = &enumNameAtOf<Held>;
        }

        return access;
    }

    template <typename Value> [[nodiscard]] static constexpr bool isMutableObject() noexcept {
        return std::is_pointer_v<Value> && !std::is_const_v<std::remove_pointer_t<Value>>;
    }

    // A variant cannot write a view of a text, which points into storage that it does not own, or a pointer to an object that it may change.
    template <typename Value> [[nodiscard]] static constexpr bool isReadOnlyValue() noexcept {
        if constexpr (Variant::isOptional<Value>()) {
            return isReadOnlyValue<typename Value::value_type>();
        } else {
            return std::is_same_v<Value, std::string_view> || isMutableObject<Value>();
        }
    }

    template <typename Base> [[nodiscard]] static void* upcastTo(void* object) noexcept {
        return static_cast<Base*>(static_cast<T*>(object));
    }
    template <typename Base> [[nodiscard]] static const void* constUpcastTo(const void* object) noexcept {
        return static_cast<const Base*>(static_cast<const T*>(object));
    }

    template <auto Check> [[nodiscard]] static bool checkValidity(const void*, const void* object) {
        return std::invoke(Check, *static_cast<const T*>(object));
    }

    template <auto Member> [[nodiscard]] static Variant readField(const void*, const void* object) {
        return Variant::of(static_cast<const T*>(object)->*Member);
    }
    template <auto Member> static void writeField(const void*, void* object, const Variant& value) {
        using Field = std::remove_cv_t<typename FunctionTraits<decltype(Member)>::Field>;
        static_cast<T*>(object)->*Member = value.to<Field>();
    }

    template <auto Outer, auto Inner> [[nodiscard]] static Variant readNested(const void*, const void* object) {
        return Variant::of((static_cast<const T*>(object)->*Outer).*Inner);
    }
    template <auto Outer, auto Inner> static void writeNested(const void*, void* object, const Variant& value) {
        using Field = std::remove_cv_t<typename FunctionTraits<decltype(Inner)>::Field>;
        (static_cast<T*>(object)->*Outer).*Inner = value.to<Field>();
    }

    template <auto Getter> [[nodiscard]] static Variant readGetter(const void*, const void* object) {
        return Variant::of(std::invoke(Getter, *static_cast<const T*>(object)));
    }
    template <auto Setter> static void writeSetter(const void*, void* object, const Variant& value) {
        std::invoke(Setter, *static_cast<T*>(object), value.to<Stored<SetterValue<Setter>>>());
    }

    template <auto Function> [[nodiscard]] static Variant invokeMethod(const void*, void* object, std::span<const Variant> arguments) {
        using Arguments = typename FunctionTraits<decltype(Function)>::Arguments;
        return callWith<Function>(*static_cast<T*>(object), arguments, std::make_index_sequence<std::tuple_size_v<Arguments>>{});
    }
    template <auto Function, std::size_t... Index> [[nodiscard]] static Variant callWith(T& object, std::span<const Variant> arguments, std::index_sequence<Index...>) {
        using Traits = FunctionTraits<decltype(Function)>;
        using Arguments = typename Traits::Arguments;
        if constexpr (std::is_void_v<typename Traits::Result>) {
            std::invoke(Function, object, arguments[Index].template to<Stored<std::tuple_element_t<Index, Arguments>>>()...);
            return Variant();
        } else {
            return Variant::of(std::invoke(Function, object, arguments[Index].template to<Stored<std::tuple_element_t<Index, Arguments>>>()...));
        }
    }

    template <typename Enum> [[nodiscard]] static std::string_view enumNameOf(std::int64_t value) {
        const std::optional<std::size_t> found = EnumNames<Enum>::indexOf(static_cast<Enum>(value));
        const bool held = found && static_cast<std::int64_t>(EnumNames<Enum>::kNames[*found].second) == value;
        return held ? EnumNames<Enum>::kNames[*found].first : std::string_view();
    }
    static void readDefaults(TypeDescriptor::Definition& described) {
        // MSVC stops with an internal error on braces here once a default member of the type reads a temporary that braces make.
        const T fresh = T();
        readDefaultsOf(described, fresh);
    }
    template <auto Make> static void readMadeDefaults(TypeDescriptor::Definition& described) {
        const T fresh = std::invoke(Make);
        readDefaultsOf(described, fresh);
    }
    static void readDefaultsOf(TypeDescriptor::Definition& described, const T& fresh) {
        for (TypeDescriptor::Property& property : described.properties) {
            if (property.getDefaultValue() || property.getKind() == Variant::Kind::Object) {
                continue;
            }

            property.setDefaultValue(property.read(&fresh));
        }
    }

    template <typename Enum> [[nodiscard]] static std::string_view enumNameAtOf(std::size_t index) {
        return index < EnumNames<Enum>::kNames.size() ? EnumNames<Enum>::kNames[index].first : std::string_view();
    }
    template <typename Enum> [[nodiscard]] static std::optional<std::int64_t> enumValueOf(std::string_view value) {
        const std::optional<Enum> found = EnumNames<Enum>::fromName(value);
        return found ? std::optional(static_cast<std::int64_t>(*found)) : std::nullopt;
    }

    TypeDescriptor::Definition definition;
    DefaultsReader fillDefaults = nullptr;
};

} // namespace haylen::core
