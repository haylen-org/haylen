#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

// Writes the description of the kind `Kind` through the static method `describe(KindBuilder<Kind>&)` that its class declares: the description of the kind that the GUI reads properties through, and the definition of its C++ type for the type registry of the engine. Each property is named once, by the members that lead to the value that holds it, and the builder makes how it reads from JSON and Lua tables, how it reads back and how the inspector and tweens reach it, as plain functions. A change that the inspector or a tween makes settles and invalidates the node as a change of the GUI does.
template <typename Kind> class KindBuilder final {
  public:
    KindBuilder(KindDescriptor& kindDescriptor, core::TypeRegistry& typeRegistry) noexcept : descriptor(kindDescriptor), types(typeRegistry) {}

    // Names the C++ type of the kind in the type registry, such as `Slider`.
    KindBuilder& name(std::string value) {
        definition.name = std::move(value);
        return *this;
    }

    // Names the parts of the kind that a style names, such as the `track` and the `knob` of a slider.
    KindBuilder& parts(std::initializer_list<std::string_view> names) {
        descriptor.parts.insert(descriptor.parts.end(), names.begin(), names.end());
        return *this;
    }

    // Declares a value of the style of the kind with its initial value, a color or a number, such as the color of the needle of a gauge, which the styles of the kind set under `properties`.
    KindBuilder& styleProperty(std::string_view propertyName, StyleProperty::Value initial) {
        descriptor.styleProperties.push_back({.name = std::string(propertyName), .initial = std::move(initial)});
        return *this;
    }

    // Names the states that the kind adds to those of every node.
    KindBuilder& states(std::initializer_list<std::string_view> names) {
        descriptor.states.insert(descriptor.states.end(), names.begin(), names.end());
        return *this;
    }

    // Declares an event the kind reports, which registers its type the first time a kind declares it.
    template <typename Event> KindBuilder& event() {
        const core::TypeDescriptor* found = types.find<Event>();
        descriptor.events.push_back(found != nullptr ? found : &types.add<Event>());
        descriptor.eventNames.push_back(Event::kName);
        return *this;
    }

    // Declares a property held by the member at the end of the path, such as `&Slider::value`, or `&Component::common` and then `&Component::CommonProperties::visible`.
    template <auto... Path> KindBuilder& property(std::string propertyName, KindDescriptor::Options options = {}) {
        using Value = ValueAt<Path...>;
        const KindDescriptor::Property& added = descriptor.properties.emplace_back(propertyName, options, &readMember<Path...>, &writeMember<Path...>, nullptr);
        if constexpr (core::Variant::kindOf<Value>().has_value()) {
            const core::TypeDescriptor::Property::Access access{.kind = *core::Variant::kindOf<Value>(), .nullable = core::Variant::isOptional<Value>(), .reader = &readVariant<Path...>, .writer = &writeVariant<Path...>, .context = &added};
            addTypeProperty(std::move(propertyName), access, options);
        }

        return *this;
    }

    // Declares a property that takes one of the names of the `core::EnumNames` of its enum, held by a value of the enum or by an optional one that a missing property leaves empty.
    template <auto... Path> KindBuilder& choice(std::string propertyName, KindDescriptor::Options options = {}) {
        return choiceOf<kEveryChoice<ChoiceAt<Path...>>, Path...>(std::move(propertyName), options);
    }

    // Declares a property that takes the names of the values of its enum that `Allowed` lists, in the order that tools number them.
    template <const auto& Allowed, auto... Path> KindBuilder& choiceOf(std::string propertyName, KindDescriptor::Options options = {}) {
        const KindDescriptor::Property& added = descriptor.properties.emplace_back(propertyName, options, &readChoice<Allowed, Path...>, &writeChoice<Path...>, nullptr);
        const core::TypeDescriptor::Property::Access access{.kind = core::Variant::Kind::Integer, .nullable = core::Variant::isOptional<ValueAt<Path...>>(), .reader = &readChoiceVariant<Allowed, Path...>, .writer = &writeChoiceVariant<Allowed, Path...>, .enumName = &choiceName<Allowed>, .enumValue = &choiceValue<Allowed>, .context = &added};
        addTypeProperty(std::move(propertyName), access, options);
        return *this;
    }

    // Declares a length held by an optional number, which takes a non-negative number or `auto`, which lets the content decide.
    template <auto... Path> KindBuilder& length(std::string propertyName, KindDescriptor::Options options = {}) {
        const KindDescriptor::Property& added = descriptor.properties.emplace_back(propertyName, options, &readLength<Path...>, &writeLength<Path...>, nullptr);
        const core::TypeDescriptor::Property::Access access{.kind = core::Variant::Kind::Number, .nullable = true, .reader = &readVariant<Path...>, .writer = &writeVariant<Path...>, .context = &added};
        addTypeProperty(std::move(propertyName), access, options);
        return *this;
    }

    // Declares a property that the kind reads and writes itself, such as a list of items, through a member function that reads the property of the given name from the reader and a const one that returns the current value of the property of the given name, or null when the node holds none.
    template <auto Read, auto Write> KindBuilder& custom(std::string propertyName, KindDescriptor::Options options = {}) {
        descriptor.properties.emplace_back(std::move(propertyName), std::move(options), &readCustom<Read>, &writeCustom<Write>, nullptr);
        return *this;
    }

    // Returns the definition of the type, which the type registry takes once, with the values of a new node of the kind as the defaults of its properties.
    [[nodiscard]] core::TypeDescriptor::Definition take() {
        definition.type = &typeid(Kind);
        if constexpr (!std::is_same_v<Kind, Component>) {
            definition.base = &typeid(Component);
            definition.upcast = &upcastTo<Component>;
            definition.constUpcast = &constUpcastTo<Component>;
        }

        if constexpr (std::is_default_constructible_v<Kind> && !std::is_abstract_v<Kind>) {
            const Kind fresh{};
            for (core::TypeDescriptor::Property& property : definition.properties) {
                if (property.getKind() != core::Variant::Kind::Object) {
                    property.setDefaultValue(property.read(&fresh));
                }
            }
        }

        return std::move(definition);
    }

  private:
    template <auto Member, auto... Rest, typename Object> [[nodiscard]] static auto& reach(Object& object) noexcept {
        if constexpr (sizeof...(Rest) == 0) {
            return object.*Member;
        } else {
            return reach<Rest...>(object.*Member);
        }
    }

    template <auto... Path> using ValueAt = std::remove_cvref_t<decltype(reach<Path...>(std::declval<Kind&>()))>;

    template <typename Value> struct Plain {
        using Type = Value;
    };
    template <typename Value> struct Plain<std::optional<Value>> {
        using Type = Value;
    };

    template <auto... Path> using ChoiceAt = typename Plain<ValueAt<Path...>>::Type;
    template <typename Choice> static constexpr auto kEveryChoice = core::EnumNames<Choice>::values();

    // An infinite end of a range reads as the limit of the type, which messages leave out.
    template <typename Number> [[nodiscard]] static Number toBound(double value, bool lower) noexcept {
        if (std::isinf(value)) {
            return lower ? std::numeric_limits<Number>::lowest() : std::numeric_limits<Number>::max();
        }

        return static_cast<Number>(value);
    }

    template <typename Base> [[nodiscard]] static void* upcastTo(void* object) noexcept {
        return static_cast<Base*>(static_cast<Kind*>(object));
    }
    template <typename Base> [[nodiscard]] static const void* constUpcastTo(const void* object) noexcept {
        return static_cast<const Base*>(static_cast<const Kind*>(object));
    }

    void addTypeProperty(std::string propertyName, const core::TypeDescriptor::Property::Access& access, const KindDescriptor::Options& options) {
        std::optional<core::TypeDescriptor::Range> range;
        if (std::isfinite(options.min) && std::isfinite(options.max)) {
            range = core::TypeDescriptor::Range{.min = options.min, .max = options.max};
        }

        definition.properties.emplace_back(std::move(propertyName), access, core::TypeDescriptor::PropertyOptions{.flags = options.flags, .range = range, .unit = options.unit, .group = options.group, .hint = options.hint});
    }

    template <auto... Path> static void readMember(const KindDescriptor::Property& property, PropertyReader& reader, Component& component) {
        using Value = ValueAt<Path...>;
        using Number = typename Plain<Value>::Type;
        auto& member = reach<Path...>(static_cast<Kind&>(component));
        const KindDescriptor::Options& options = property.getOptions();
        if constexpr (std::is_arithmetic_v<Number> && !std::is_same_v<Number, bool>) {
            reader.read(property.getName(), options.invalidation, member, toBound<Number>(options.min, true), toBound<Number>(options.max, false));
        } else {
            reader.read(property.getName(), options.invalidation, member);
        }
    }

    template <auto... Path> static void writeMember(const KindDescriptor::Property& property, const Component& component, core::Json& values) {
        const auto& member = reach<Path...>(static_cast<const Kind&>(component));
        if constexpr (core::Variant::isOptional<ValueAt<Path...>>()) {
            if (member.has_value()) {
                values[property.getName()] = PropertyWriter::toJson(*member);
            }
        } else {
            values[property.getName()] = PropertyWriter::toJson(member);
        }
    }

    template <auto... Path> static void readLength(const KindDescriptor::Property& property, PropertyReader& reader, Component& component) {
        reader.readLength(property.getName(), property.getInvalidation(), reach<Path...>(static_cast<Kind&>(component)));
    }

    template <auto... Path> static void writeLength(const KindDescriptor::Property& property, const Component& component, core::Json& values) {
        const std::optional<float>& member = reach<Path...>(static_cast<const Kind&>(component));
        values[property.getName()] = member.has_value() ? PropertyWriter::toJson(*member) : core::Json("auto");
    }

    template <const auto& Allowed, auto... Path> static void readChoice(const KindDescriptor::Property& property, PropertyReader& reader, Component& component) {
        reader.template readChoice<ChoiceAt<Path...>>(property.getName(), property.getInvalidation(), reach<Path...>(static_cast<Kind&>(component)), Allowed);
    }

    template <auto... Path> static void writeChoice(const KindDescriptor::Property& property, const Component& component, core::Json& values) {
        using Choice = ChoiceAt<Path...>;
        const auto& member = reach<Path...>(static_cast<const Kind&>(component));
        if constexpr (std::is_same_v<ValueAt<Path...>, Choice>) {
            values[property.getName()] = PropertyWriter::toChoice(member);
        } else if (member.has_value()) {
            values[property.getName()] = PropertyWriter::toChoice(*member);
        }
    }

    template <auto Read> static void readCustom(const KindDescriptor::Property& property, PropertyReader& reader, Component& component) {
        (static_cast<Kind&>(component).*Read)(reader, property.getName(), property.getInvalidation());
    }

    template <auto Write> static void writeCustom(const KindDescriptor::Property& property, const Component& component, core::Json& values) {
        core::Json value = (static_cast<const Kind&>(component).*Write)(property.getName());
        if (!value.is_null()) {
            values[property.getName()] = std::move(value);
        }
    }

    // Throws for a number that a tool writes outside the range of the property, with the message that a GUI gives for it.
    template <typename Number> static void requireInRange(const KindDescriptor::Property& property, const Component& component, Number value) {
        const KindDescriptor::Options& options = property.getOptions();
        const Number minimum = toBound<Number>(options.min, true);
        const Number maximum = toBound<Number>(options.max, false);
        if (!(value >= minimum && value <= maximum)) {
            throw std::invalid_argument(PropertyReader::describeProperty(std::string(component.getKind()) + "." + property.getName()) + " " + PropertyReader::describeRange(minimum, maximum) + ".");
        }
    }

    template <auto... Path> [[nodiscard]] static core::Variant readVariant(const void*, const void* object) {
        return core::Variant::of(reach<Path...>(*static_cast<const Kind*>(object)));
    }

    template <auto... Path> static void writeVariant(const void* context, void* object, const core::Variant& value) {
        using Value = ValueAt<Path...>;
        using Number = typename Plain<Value>::Type;
        const auto& property = *static_cast<const KindDescriptor::Property*>(context);
        Kind& kind = *static_cast<Kind*>(object);
        Value next = value.to<Value>();
        if constexpr (std::is_arithmetic_v<Number> && !std::is_same_v<Number, bool>) {
            if constexpr (core::Variant::isOptional<Value>()) {
                if (next.has_value()) {
                    requireInRange<Number>(property, kind, *next);
                }
            } else {
                requireInRange<Number>(property, kind, next);
            }
        }

        Value previous = std::exchange(reach<Path...>(kind), std::move(next));
        settle(kind, property, previous, reach<Path...>(kind));
    }

    // Lets the node take a value that a tool wrote, and puts the earlier value back when the node refuses the new one, such as a minimum above the maximum.
    template <typename Value> static void settle(Kind& kind, const KindDescriptor::Property& property, Value& previous, Value& member) {
        try {
            static_cast<Component&>(kind).settleChange(property);
        } catch (...) {
            member = std::move(previous);
            throw;
        }
    }

    template <const auto& Allowed> [[nodiscard]] static std::string_view choiceName(std::int64_t value) {
        return value >= 0 && static_cast<std::size_t>(value) < Allowed.size() ? core::EnumNames<typename std::remove_cvref_t<decltype(Allowed)>::value_type>::name(Allowed[static_cast<std::size_t>(value)]) : std::string_view();
    }

    template <const auto& Allowed> [[nodiscard]] static std::optional<std::int64_t> choiceValue(std::string_view value) {
        const auto choice = core::EnumNames<typename std::remove_cvref_t<decltype(Allowed)>::value_type>::fromName(value);
        return choice.has_value() ? positionOf<Allowed>(*choice) : std::nullopt;
    }

    template <const auto& Allowed> [[nodiscard]] static std::optional<std::int64_t> positionOf(const typename std::remove_cvref_t<decltype(Allowed)>::value_type& value) {
        const auto found = std::ranges::find(Allowed, value);
        return found != Allowed.end() ? std::optional<std::int64_t>(found - Allowed.begin()) : std::nullopt;
    }

    template <const auto& Allowed> [[nodiscard]] static core::Variant indexOf(const typename std::remove_cvref_t<decltype(Allowed)>::value_type& value) {
        const std::optional<std::int64_t> position = positionOf<Allowed>(value);
        return position.has_value() ? core::Variant::fromInteger(*position) : core::Variant();
    }

    template <const auto& Allowed, auto... Path> [[nodiscard]] static core::Variant readChoiceVariant(const void*, const void* object) {
        const auto& member = reach<Path...>(*static_cast<const Kind*>(object));
        if constexpr (std::is_same_v<ValueAt<Path...>, ChoiceAt<Path...>>) {
            return indexOf<Allowed>(member);
        } else {
            return member.has_value() ? indexOf<Allowed>(*member) : core::Variant();
        }
    }

    template <const auto& Allowed, auto... Path> static void writeChoiceVariant(const void* context, void* object, const core::Variant& value) {
        const auto& property = *static_cast<const KindDescriptor::Property*>(context);
        Kind& kind = *static_cast<Kind*>(object);
        auto& member = reach<Path...>(kind);
        ValueAt<Path...> previous = member;
        if (value.isNil()) {
            if constexpr (!std::is_same_v<ValueAt<Path...>, ChoiceAt<Path...>>) {
                member.reset();
            }
        } else {
            const std::int64_t index = value.getInteger();
            if (index < 0 || static_cast<std::size_t>(index) >= Allowed.size()) {
                throw std::invalid_argument("The value " + std::to_string(index) + " is not a choice of the property \"" + property.getName() + "\".");
            }

            member = Allowed[static_cast<std::size_t>(index)];
        }

        settle(kind, property, previous, member);
    }

    KindDescriptor& descriptor;
    core::TypeRegistry& types;
    core::TypeDescriptor::Definition definition;
};

} // namespace haylen::ui
