#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <typeinfo>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Describes one type of the engine or the app for the tools that work on any type: its name, its base, its properties with their kinds and marks, and its methods. The type registry makes descriptors from the definitions that `TypeBuilder` writes, and they live as long as the registry.
class TypeDescriptor final {
  public:
    using Id = std::uint32_t;

    // An object is anything that lives in the app, such as a camera, and an event is something that the event bus publishes, such as a resized window.
    enum class Category : std::uint8_t {
        Object,
        Event,
    };

    // Where a type comes from: the engine, a plugin or the app in C++ or through the contract, or a script that declares an event whose listeners run as the script calls them.
    enum class Origin : std::uint8_t {
        Native,
        Script,
    };

    // What the tools do with a property: save it with the object, animate it with tweens and tracks, and show it in the inspector, and whether its text names an asset of the package, which serializers save by the id of the asset where it has one.
    struct Flags {
        bool serialize = false;
        bool animate = false;
        bool inspect = false;
        bool asset = false;

        [[nodiscard]] bool operator==(const Flags&) const noexcept = default;
    };

    // The values that a number property takes, which an editor offers as a slider. A step of 0 takes any value between the ends.
    struct Range {
        double min = 0.0;
        double max = 0.0;
        double step = 0.0;

        [[nodiscard]] bool operator==(const Range&) const noexcept = default;
    };

    struct PropertyOptions {
        Flags flags{};
        std::optional<Range> range{};

        // The unit that people read next to the value, such as `meters` or `seconds`.
        std::string unit{};

        // The value that a new object of the type starts with, which a tool offers to restore.
        std::optional<Variant> defaultValue{};

        // The group of properties that a tool shows the property in, such as `Physics`, and the sentence it shows next to the property, such as a tooltip.
        std::string group{};
        std::string hint{};

        // The texts that a string property takes, which an editor offers as a list, or none for a property that takes any text.
        std::vector<std::string> choices{};
    };

    class Property final {
      public:
        // The accessors receive the context of the property, such as the accessors of a type that a plugin registers, which the accessors that `TypeBuilder` makes leave null.
        using Reader = Variant (*)(const void* context, const void* object);
        using Writer = void (*)(const void* context, void* object, const Variant& value);
        using EnumName = std::string_view (*)(std::int64_t value);
        using EnumValue = std::optional<std::int64_t> (*)(std::string_view name);
        using EnumNameAt = std::string_view (*)(std::size_t index);

        // How a property reads and writes its value on an object of the type that declares it. A property without a writer is read-only, an integer property with enum functions holds an enum, and a nullable property also holds null.
        struct Access {
            Variant::Kind kind = Variant::Kind::Null;
            bool nullable = false;
            const std::type_info* objectType = nullptr;
            std::optional<Variant::Kind> itemKind{};
            Reader reader = nullptr;
            Writer writer = nullptr;
            EnumName enumName = nullptr;
            EnumValue enumValue = nullptr;
            EnumNameAt enumNameAt = nullptr;
            const void* context = nullptr;
        };

        Property(std::string name, Access access, PropertyOptions options);

        [[nodiscard]] const std::string& getName() const noexcept {
            return name;
        }
        [[nodiscard]] Variant::Kind getKind() const noexcept {
            return access.kind;
        }

        // Returns the C++ type of the objects that an object property refers to, or null for a property of another kind and for one of a plugin, which takes the objects that its accessors know.
        [[nodiscard]] const std::type_info* getObjectType() const noexcept {
            return access.objectType;
        }
        // Returns the kind of every item of a list property that a `std::vector` holds, or nothing for a property of another kind.
        [[nodiscard]] std::optional<Variant::Kind> getItemKind() const noexcept {
            return access.itemKind;
        }
        [[nodiscard]] const Flags& getFlags() const noexcept {
            return options.flags;
        }
        [[nodiscard]] const std::optional<Range>& getRange() const noexcept {
            return options.range;
        }
        [[nodiscard]] const std::string& getUnit() const noexcept {
            return options.unit;
        }
        [[nodiscard]] const std::optional<Variant>& getDefaultValue() const noexcept {
            return options.defaultValue;
        }
        // Takes the value that a new object of the type starts with, which follows the rules of the default of the options, and throws `std::invalid_argument` for a value that the property cannot hold.
        void setDefaultValue(const Variant& value);
        [[nodiscard]] const std::string& getGroup() const noexcept {
            return options.group;
        }
        [[nodiscard]] const std::string& getHint() const noexcept {
            return options.hint;
        }
        [[nodiscard]] const std::vector<std::string>& getChoices() const noexcept {
            return options.choices;
        }

        // Tells whether the property takes the text, which one without choices always does.
        [[nodiscard]] bool isChoice(std::string_view text) const noexcept;
        [[nodiscard]] bool isReadOnly() const noexcept {
            return access.writer == nullptr;
        }
        [[nodiscard]] bool isEnum() const noexcept {
            return access.enumName != nullptr;
        }
        [[nodiscard]] bool isNullable() const noexcept {
            return access.nullable;
        }

        // Returns the type that declares the property, which may be a base of the type it was found through.
        [[nodiscard]] const TypeDescriptor& getOwner() const noexcept {
            return *owner;
        }

        // Returns the name of an enum value, or an empty name for a value that the enum does not have.
        [[nodiscard]] std::string_view getEnumName(std::int64_t value) const;
        [[nodiscard]] std::optional<std::int64_t> findEnumValue(std::string_view value) const;

        // Returns the names of every value of an enum property in the order of its table, or no names for a property of another kind, and the name at one place of that order, or an empty name past its end.
        [[nodiscard]] std::vector<std::string_view> getEnumNames() const;
        [[nodiscard]] std::string_view getEnumNameAt(std::size_t index) const;

        // Reads and writes the property of an object of its owner type. A write takes a value of the kind of the property, one of its choices for a text that has them, null for a nullable property and for one that refers to no object, the name of a value of an enum and a number for an integer when the number has no fraction. Both throw `std::invalid_argument` for a value it cannot take, and a write throws `std::logic_error` for a read-only property.
        [[nodiscard]] Variant read(const void* object) const;
        void write(void* object, const Variant& value) const;

      private:
        friend class TypeDescriptor;

        [[nodiscard]] Variant convert(const Variant& value) const;
        [[nodiscard]] Variant checkDefault(const Variant& value) const;

        std::string name;
        Access access;
        PropertyOptions options;
        const TypeDescriptor* owner = nullptr;
    };

    class Method final {
      public:
        using Invoker = Variant (*)(const void* context, void* object, std::span<const Variant> arguments);

        Method(std::string name, std::size_t arity, Invoker invoker, const void* context);

        [[nodiscard]] const std::string& getName() const noexcept {
            return name;
        }
        [[nodiscard]] std::size_t getArity() const noexcept {
            return arity;
        }
        [[nodiscard]] const TypeDescriptor& getOwner() const noexcept {
            return *owner;
        }

        // Calls the method on an object of its owner type and returns its result, or null for a method without one. Throws `std::invalid_argument` for a count of arguments that the method does not take or an argument it cannot read.
        Variant invoke(void* object, std::span<const Variant> arguments) const;

      private:
        friend class TypeDescriptor;

        std::string name;
        std::size_t arity;
        Invoker invoker;
        const void* context;
        const TypeDescriptor* owner = nullptr;
    };

    using Upcast = void* (*)(void* object);
    using ConstUpcast = const void* (*)(const void* object);
    using Validity = bool (*)(const void* context, const void* object);

    // Everything that a type declares when it registers. A type without a C++ type, such as an event that a script declares, leaves `type` null.
    struct Definition {
        std::string name{};
        Category category = Category::Object;
        Origin origin = Origin::Native;
        const std::type_info* type = nullptr;

        // The base type, registered before, and the conversions of a pointer to the type into a pointer to its base.
        const std::type_info* base = nullptr;
        Upcast upcast = nullptr;
        ConstUpcast constUpcast = nullptr;

        // Tells whether an object is still usable, such as a handle whose object went away, and nothing else of it is read when it is not.
        Validity validity = nullptr;

        // The context that the validity check receives.
        const void* context = nullptr;

        std::vector<Property> properties{};
        std::vector<Method> methods{};
    };

    TypeDescriptor(Id typeId, Definition definition, const TypeDescriptor* baseType);

    TypeDescriptor(const TypeDescriptor&) = delete;
    TypeDescriptor& operator=(const TypeDescriptor&) = delete;

    [[nodiscard]] Id getId() const noexcept {
        return id;
    }

    // Returns the name of the type, which is the name of its C++ type and of its Lua type alike, such as `Camera2D`, with the id of its plugin in front for the type of a plugin, such as `maps.MapView`.
    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // Returns the name that scripts listen to an event by, the name of the type with a lowercase first letter, such as `windowResized` or `maps.regionChanged` for the type `maps.RegionChanged` of a plugin, or an empty name for an object.
    [[nodiscard]] const std::string& getEventName() const noexcept {
        return eventName;
    }
    [[nodiscard]] Category getCategory() const noexcept {
        return category;
    }
    [[nodiscard]] Origin getOrigin() const noexcept {
        return origin;
    }
    [[nodiscard]] const std::type_info* getType() const noexcept {
        return type;
    }
    [[nodiscard]] const TypeDescriptor* getBase() const noexcept {
        return base;
    }

    // Returns the properties and methods that the type declares itself, without those of its bases.
    [[nodiscard]] std::span<const Property> getProperties() const noexcept {
        return properties;
    }
    [[nodiscard]] std::span<const Method> getMethods() const noexcept {
        return methods;
    }

    // Finds a property or method of the type or of one of its bases, or returns null.
    [[nodiscard]] const Property* findProperty(std::string_view value) const noexcept;
    [[nodiscard]] const Method* findMethod(std::string_view value) const noexcept;

    // Whether the type is the given type or derives from it.
    [[nodiscard]] bool isA(const TypeDescriptor& other) const noexcept;

    // Whether the object of this type, and every base of it, is still usable.
    [[nodiscard]] bool isValid(const void* object) const;

    // Whether the type or one of its bases tells when an object is no longer usable, which a holder that may outlive the object needs.
    [[nodiscard]] bool checksValidity() const noexcept;

    // Read, write and invoke a property or method found through this type on an object of this type, which the call turns into the object of the base that declares it. Each throws `std::invalid_argument` for a property or method that the type does not have and `std::logic_error` for an object that is no longer usable.
    [[nodiscard]] Variant read(const void* object, const Property& property) const;
    void write(void* object, const Property& property, const Variant& value) const;
    Variant invoke(void* object, const Method& method, std::span<const Variant> arguments) const;

  private:
    void requireMembers(const void* object, const TypeDescriptor& owner) const;
    [[nodiscard]] const void* toOwner(const void* object, const TypeDescriptor& owner) const;
    [[nodiscard]] void* toOwner(void* object, const TypeDescriptor& owner) const;

    Id id;
    std::string name;
    std::string eventName;
    Category category;
    Origin origin;
    const std::type_info* type;
    const TypeDescriptor* base;
    Upcast upcast;
    ConstUpcast constUpcast;
    Validity validity;
    const void* context;
    std::vector<Property> properties;
    std::vector<Method> methods;
};

template <> struct EnumNames<haylen::core::TypeDescriptor::Category> : EnumTable<haylen::core::TypeDescriptor::Category> {
    static constexpr std::array<Entry, 2> kNames{{{"object", Value::Object}, {"event", Value::Event}}};
};

template <> struct EnumNames<haylen::core::TypeDescriptor::Origin> : EnumTable<haylen::core::TypeDescriptor::Origin> {
    static constexpr std::array<Entry, 2> kNames{{{"native", Value::Native}, {"script", Value::Script}}};
};

} // namespace haylen::core
