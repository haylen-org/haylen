// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `3a527bd8dac7bfe7b97fd097be397907395f1806f9befa462f76420e3a1f8af0`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Types`, which calls the table of its provider. The type registry of the engine, which the inspector, tweens by property, serializers and the bindings of every language read: a plugin registers its types with their properties, methods and events, and reads and writes the properties of any registered type by their names, found once.
class TypesClient final {
  public:
    // What a type describes.
    enum class Category : std::uint32_t {
        Object,
        Event,
    };

    // The kind of the values of a property.
    enum class Kind : std::uint32_t {
        Boolean,
        Integer,
        Number,
        String,
        Vec2,
        Vec3,
        Vec4,
        Quat,
        Color,
        List,
        Map,
        Dvec3,
        Object,
    };

    // Whether tools write a property.
    enum class Access : std::uint32_t {
        ReadWrite,
        ReadOnly,
    };

    // What tools do with a property.
    enum class Mark : std::uint32_t {
        Serialize,
        Animate,
        Inspect,
        Asset,
    };

    // The values that a number property takes, which an editor offers as a slider. A range whose ends are both 0 is no range, and a step of 0 takes any value between the ends.
    struct Range {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_RANGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.Range";

        double minimum{};
        double maximum{};
        double step{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesRange toC(const Range& value) noexcept {
            HaylenCoreTypesRange result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.step = value.step;
            return result;
        }
        [[nodiscard]] static Range fromC(const HaylenCoreTypesRange& value) noexcept {
            Range result;
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.step = value.step;
            result.next = value.header.next;
            return result;
        }
    };

    // A property of a type.
    struct Property {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.Property";

        std::string_view name{};
        TypesClient::Kind kind{};
        TypesClient::Access access{};
        std::span<const uint32_t> marks{};
        std::string_view unit{};
        TypesClient::Range range{};
        core::Variant defaultValue{};
        std::string_view group{};
        std::string_view hint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesProperty toC(const Property& value) {
            HaylenCoreTypesProperty result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.access = static_cast<std::uint32_t>(value.access);
            result.marks = value.marks.data();
            result.marksCount = value.marks.size();
            result.unit = core::ContractValues::toC(value.unit);
            result.range = TypesClient::Range::toC(value.range);
            result.defaultValue = core::ContractValues::toC(value.defaultValue);
            result.group = core::ContractValues::toC(value.group);
            result.hint = core::ContractValues::toC(value.hint);
            return result;
        }
        [[nodiscard]] static Property fromC(const HaylenCoreTypesProperty& value) {
            Property result;
            result.name = core::ContractValues::fromC(value.name);
            result.kind = static_cast<TypesClient::Kind>(value.kind);
            result.access = static_cast<TypesClient::Access>(value.access);
            result.marks = value.marksCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.marks, value.marksCount);
            result.unit = core::ContractValues::fromC(value.unit);
            result.range = TypesClient::Range::fromC(value.range);
            result.defaultValue = core::ContractValues::fromC(value.defaultValue);
            result.group = core::ContractValues::fromC(value.group);
            result.hint = core::ContractValues::fromC(value.hint);
            result.next = value.header.next;
            return result;
        }
    };

    // A method of a type that the console calls.
    struct Method {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_METHOD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.Method";

        std::string_view name{};
        std::uint32_t arity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesMethod toC(const Method& value) noexcept {
            HaylenCoreTypesMethod result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.arity = value.arity;
            return result;
        }
        [[nodiscard]] static Method fromC(const HaylenCoreTypesMethod& value) noexcept {
            Method result;
            result.name = core::ContractValues::fromC(value.name);
            result.arity = value.arity;
            result.next = value.header.next;
            return result;
        }
    };

    // Everything that a type declares when it registers.
    struct Definition {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.Definition";

        std::string_view name{};
        TypesClient::Category category{};
        std::span<const HaylenCoreTypesProperty> properties{};
        std::span<const HaylenCoreTypesMethod> methods{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesDefinition toC(const Definition& value) noexcept {
            HaylenCoreTypesDefinition result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.category = static_cast<std::uint32_t>(value.category);
            result.properties = value.properties.data();
            result.propertiesCount = value.properties.size();
            result.methods = value.methods.data();
            result.methodsCount = value.methods.size();
            return result;
        }
        [[nodiscard]] static Definition fromC(const HaylenCoreTypesDefinition& value) noexcept {
            Definition result;
            result.name = core::ContractValues::fromC(value.name);
            result.category = static_cast<TypesClient::Category>(value.category);
            result.properties = value.propertiesCount == 0 ? std::span<const HaylenCoreTypesProperty>() : std::span<const HaylenCoreTypesProperty>(value.properties, value.propertiesCount);
            result.methods = value.methodsCount == 0 ? std::span<const HaylenCoreTypesMethod>() : std::span<const HaylenCoreTypesMethod>(value.methods, value.methodsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A value of an enum that a property holds.
    struct EnumValue {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_ENUM_VALUE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.EnumValue";

        std::string_view name{};
        std::int64_t value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesEnumValue toC(const EnumValue& value) noexcept {
            HaylenCoreTypesEnumValue result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.value = value.value;
            return result;
        }
        [[nodiscard]] static EnumValue fromC(const HaylenCoreTypesEnumValue& value) noexcept {
            EnumValue result;
            result.name = core::ContractValues::fromC(value.name);
            result.value = value.value;
            result.next = value.header.next;
            return result;
        }
    };

    // A property of a registered type with what a tool or a binding needs to show and convert its values.
    struct PropertyDescription {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_PROPERTY_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.PropertyDescription";

        TypesClient::Property property{};
        bool nullable{};
        bool hasItemKind{};
        TypesClient::Kind itemKind{};
        std::string_view objectType{};
        std::span<const HaylenCoreTypesEnumValue> enumValues{};
        std::span<const HaylenString> choices{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesPropertyDescription toC(const PropertyDescription& value) {
            HaylenCoreTypesPropertyDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.property = TypesClient::Property::toC(value.property);
            result.nullable = value.nullable;
            result.hasItemKind = value.hasItemKind;
            result.itemKind = static_cast<std::uint32_t>(value.itemKind);
            result.objectType = core::ContractValues::toC(value.objectType);
            result.enumValues = value.enumValues.data();
            result.enumValuesCount = value.enumValues.size();
            result.choices = value.choices.data();
            result.choicesCount = value.choices.size();
            return result;
        }
        [[nodiscard]] static PropertyDescription fromC(const HaylenCoreTypesPropertyDescription& value) {
            PropertyDescription result;
            result.property = TypesClient::Property::fromC(value.property);
            result.nullable = value.nullable;
            result.hasItemKind = value.hasItemKind;
            result.itemKind = static_cast<TypesClient::Kind>(value.itemKind);
            result.objectType = core::ContractValues::fromC(value.objectType);
            result.enumValues = value.enumValuesCount == 0 ? std::span<const HaylenCoreTypesEnumValue>() : std::span<const HaylenCoreTypesEnumValue>(value.enumValues, value.enumValuesCount);
            result.choices = value.choicesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.choices, value.choicesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What a registered type declares, with its own properties and methods and the name of the base type whose members it takes too.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_CORE_TYPES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Types.Description";

        std::string_view name{};
        TypesClient::Category category{};
        std::string_view base{};
        std::string_view eventName{};
        std::span<const HaylenCoreTypesPropertyDescription> properties{};
        std::span<const HaylenCoreTypesMethod> methods{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesDescription toC(const Description& value) noexcept {
            HaylenCoreTypesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.category = static_cast<std::uint32_t>(value.category);
            result.base = core::ContractValues::toC(value.base);
            result.eventName = core::ContractValues::toC(value.eventName);
            result.properties = value.properties.data();
            result.propertiesCount = value.properties.size();
            result.methods = value.methods.data();
            result.methodsCount = value.methods.size();
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenCoreTypesDescription& value) noexcept {
            Description result;
            result.name = core::ContractValues::fromC(value.name);
            result.category = static_cast<TypesClient::Category>(value.category);
            result.base = core::ContractValues::fromC(value.base);
            result.eventName = core::ContractValues::fromC(value.eventName);
            result.properties = value.propertiesCount == 0 ? std::span<const HaylenCoreTypesPropertyDescription>() : std::span<const HaylenCoreTypesPropertyDescription>(value.properties, value.propertiesCount);
            result.methods = value.methodsCount == 0 ? std::span<const HaylenCoreTypesMethod>() : std::span<const HaylenCoreTypesMethod>(value.methods, value.methodsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Types";

    TypesClient() = default;
    explicit TypesClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreTypesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t add(const TypesClient::Definition& definition, TypeAccessorsClient accessors) const {
        const HaylenCoreTypesDefinition definitionValue = TypesClient::Definition::toC(definition);
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &definitionValue, accessors.getObject(), &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    [[nodiscard]] std::uint32_t find(std::string_view name) const {
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        return result;
    }

    [[nodiscard]] TypesClient::Description describe(std::uint32_t type) const {
        HaylenCoreTypesDescription result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, type, &result, failure.getError());
        failure.check(code, kName, "describe");
        return TypesClient::Description::fromC(result);
    }

    [[nodiscard]] std::uint32_t findProperty(std::uint32_t type, std::string_view name) const {
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->findProperty(self, type, core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findProperty");
        return result;
    }

    [[nodiscard]] std::uint32_t findMethod(std::uint32_t type, std::string_view name) const {
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->findMethod(self, type, core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findMethod");
        return result;
    }

    [[nodiscard]] core::Variant read(HaylenInstance target, std::uint32_t property) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, target, property, &result, failure.getError());
        failure.check(code, kName, "read");
        return core::ContractValues::fromCallVariant(result);
    }

    void write(HaylenInstance target, std::uint32_t property, const core::Variant& value) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, target, property, core::ContractValues::toCallVariant(value), failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] core::Variant invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->invoke(self, target, method, arguments.data(), arguments.size(), &result, failure.getError());
        failure.check(code, kName, "invoke");
        return core::ContractValues::fromCallVariant(result);
    }

  private:
    const HaylenCoreTypesTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::TypesClient::Category> : EnumTable<haylen::core::TypesClient::Category> {
    static constexpr std::array<Entry, 2> kNames{{{"object", Value::Object}, {"event", Value::Event}}};
};

template <> struct EnumNames<haylen::core::TypesClient::Kind> : EnumTable<haylen::core::TypesClient::Kind> {
    static constexpr std::array<Entry, 13> kNames{{{"boolean", Value::Boolean}, {"integer", Value::Integer}, {"number", Value::Number}, {"string", Value::String}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"vec4", Value::Vec4}, {"quat", Value::Quat}, {"color", Value::Color}, {"list", Value::List}, {"map", Value::Map}, {"dvec3", Value::Dvec3}, {"object", Value::Object}}};
};

template <> struct EnumNames<haylen::core::TypesClient::Access> : EnumTable<haylen::core::TypesClient::Access> {
    static constexpr std::array<Entry, 2> kNames{{{"readWrite", Value::ReadWrite}, {"readOnly", Value::ReadOnly}}};
};

template <> struct EnumNames<haylen::core::TypesClient::Mark> : EnumTable<haylen::core::TypesClient::Mark> {
    static constexpr std::array<Entry, 4> kNames{{{"serialize", Value::Serialize}, {"animate", Value::Animate}, {"inspect", Value::Inspect}, {"asset", Value::Asset}}};
};

} // namespace haylen::core
