#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Holds the descriptor of every type that the engine, its plugins and the app register, which tools that work on any type read: the event bus, tweens by property, the inspector, serializers and the Lua bindings. A type registers once, before anything uses it, through the static method `describe` of its class. The registry finds a descriptor by its C++ type or by its name without allocating.
class TypeRegistry final {
  public:
    TypeRegistry() = default;

    TypeRegistry(const TypeRegistry&) = delete;
    TypeRegistry& operator=(const TypeRegistry&) = delete;

    // Registers the type `T` through `T::describe` and returns its descriptor.
    template <typename T> const TypeDescriptor& add() {
        TypeBuilder<T> builder;
        T::describe(builder);
        return add(builder.take());
    }

    // Registers a type from its definition, such as an event that a script declares, which has no C++ type. The types that scripts declare have names apart from those of the engine and its plugins, so neither takes a name from the other. Throws `std::invalid_argument` for a name that is not the name of a type, such as one that starts with a lowercase letter, a name or a C++ type that another type has, a base that is not registered and a member name that the type or its bases have twice.
    const TypeDescriptor& add(TypeDescriptor::Definition definition);

    template <typename T> [[nodiscard]] const TypeDescriptor* find() const noexcept {
        return find(typeid(T));
    }

    // Returns the descriptor of `T`. Throws `std::logic_error` for a type that is not registered.
    template <typename T> [[nodiscard]] const TypeDescriptor& get() const {
        return get(typeid(T));
    }

    [[nodiscard]] const TypeDescriptor* find(const std::type_info& type) const noexcept;
    [[nodiscard]] const TypeDescriptor& get(const std::type_info& type) const;
    [[nodiscard]] const TypeDescriptor* find(std::string_view name) const noexcept;

    // Returns the type that a script declared under the name, or null.
    [[nodiscard]] const TypeDescriptor* findScripted(std::string_view name) const noexcept;

    // Returns the event whose scripts listen to it by the name, such as `windowResized`, or null. An event that a script declared answers its name first, and the full name of `BuiltInName`, such as `haylen.windowResized`, always means the event of the engine or a plugin.
    [[nodiscard]] const TypeDescriptor* findEvent(std::string_view eventName) const noexcept;

    // Returns the descriptor of an id, which every id below `size` has.
    [[nodiscard]] const TypeDescriptor& at(TypeDescriptor::Id id) const;

    // Returns the reference with both names of its type, the C++ type and the id, from the one that it holds. A type without a C++ type, such as one of a plugin, keeps its id alone. Throws `std::invalid_argument` for a type that is not registered.
    [[nodiscard]] Variant::Object resolve(const Variant::Object& object) const;

    [[nodiscard]] std::size_t size() const noexcept {
        return descriptors.size();
    }

  private:
    static void requireTypeName(const std::string& name);
    static void requireUniqueMembers(const TypeDescriptor::Definition& definition, const TypeDescriptor* base);

    std::vector<std::unique_ptr<TypeDescriptor>> descriptors;
    std::unordered_map<std::type_index, const TypeDescriptor*> byType;
    using Names = std::map<std::string, const TypeDescriptor*, std::less<>>;

    [[nodiscard]] static const TypeDescriptor* findNamed(const Names& names, std::string_view name) noexcept;

    Names byName;
    Names byEventName;
    Names byScriptName;
    Names byScriptEventName;
};

} // namespace haylen::core
