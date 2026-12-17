// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `314489791959b821ca9a9726ee2f02507760ccb338f246b280d42e007a453b8e`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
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
        Bool,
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
    };

    // The values that a number property takes, which an editor offers as a slider. A range whose ends are both 0 is no range, and a step of 0 takes any value between the ends.
    struct Range {
        double minimum{};
        double maximum{};
        double step{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesRange toC(const Range& value) noexcept {
            HaylenCoreTypesRange result{};
            result.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;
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
        std::string_view name{};
        TypesClient::Kind kind{};
        TypesClient::Access access{};
        std::span<const uint32_t> marks{};
        std::string_view unit{};
        TypesClient::Range range{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesProperty toC(const Property& value) noexcept {
            HaylenCoreTypesProperty result{};
            result.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.access = static_cast<std::uint32_t>(value.access);
            result.marks = value.marks.data();
            result.marksCount = value.marks.size();
            result.unit = core::ContractValues::toC(value.unit);
            result.range = TypesClient::Range::toC(value.range);
            return result;
        }
        [[nodiscard]] static Property fromC(const HaylenCoreTypesProperty& value) noexcept {
            Property result;
            result.name = core::ContractValues::fromC(value.name);
            result.kind = static_cast<TypesClient::Kind>(value.kind);
            result.access = static_cast<TypesClient::Access>(value.access);
            result.marks = value.marksCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.marks, value.marksCount);
            result.unit = core::ContractValues::fromC(value.unit);
            result.range = TypesClient::Range::fromC(value.range);
            result.next = value.header.next;
            return result;
        }
    };

    // A method of a type that the console calls.
    struct Method {
        std::string_view name{};
        std::uint32_t arity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesMethod toC(const Method& value) noexcept {
            HaylenCoreTypesMethod result{};
            result.header.type = HAYLEN_CORE_TYPES_METHOD_TYPE;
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
        std::string_view name{};
        TypesClient::Category category{};
        std::span<const HaylenCoreTypesProperty> properties{};
        std::span<const HaylenCoreTypesMethod> methods{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreTypesDefinition toC(const Definition& value) noexcept {
            HaylenCoreTypesDefinition result{};
            result.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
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
        return core::ContractValues::fromC(result);
    }

    void write(HaylenInstance target, std::uint32_t property, const core::Variant& value) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, target, property, core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] core::Variant invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->invoke(self, target, method, arguments.data(), arguments.size(), &result, failure.getError());
        failure.check(code, kName, "invoke");
        return core::ContractValues::fromC(result);
    }

  private:
    const HaylenCoreTypesTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::TypesClient::Category> {
    using Value = haylen::core::TypesClient::Category;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"object", Value::Object}, {"event", Value::Event}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::core::TypesClient::Kind> {
    using Value = haylen::core::TypesClient::Kind;

    static constexpr std::array<std::pair<std::string_view, Value>, 11> kNames{{{"bool", Value::Bool}, {"integer", Value::Integer}, {"number", Value::Number}, {"string", Value::String}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"vec4", Value::Vec4}, {"quat", Value::Quat}, {"color", Value::Color}, {"list", Value::List}, {"map", Value::Map}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::core::TypesClient::Access> {
    using Value = haylen::core::TypesClient::Access;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"readWrite", Value::ReadWrite}, {"readOnly", Value::ReadOnly}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::core::TypesClient::Mark> {
    using Value = haylen::core::TypesClient::Mark;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"serialize", Value::Serialize}, {"animate", Value::Animate}, {"inspect", Value::Inspect}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
