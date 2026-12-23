#include "haylen/debug/PropertyInspector.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <system_error>

#include <fast_float/fast_float.h>

#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::debug {

// The properties sort by name before they reach the entries, so each entry holds the same property in every listing and its texts keep their storage.
void PropertyInspector::list(const core::TypeDescriptor& type, Reader read, Inspector::Writer& entries) {
    listed.clear();
    for (const core::TypeDescriptor* current = &type; current != nullptr; current = current->getBase()) {
        for (const core::TypeDescriptor::Property& property : current->getProperties()) {
            if (property.getFlags().inspect) {
                listed.push_back(&property);
            }
        }
    }

    std::ranges::sort(listed, {}, &core::TypeDescriptor::Property::getName);
    for (const core::TypeDescriptor::Property* property : listed) {
        if (entries.isFull()) {
            return;
        }

        const core::Variant value = read(*property);
        Inspector::Entry& entry = entries.add(property->getName(), getTypeName(*property), false);
        describeValue(*property, value, entry.value);
        describeMetadata(*property, entry.metadata);
        entry.editable = isEditable(*property);
    }
}

const core::TypeDescriptor::Property& PropertyInspector::find(const core::TypeDescriptor& type, std::string_view name) {
    const core::TypeDescriptor::Property* property = type.findProperty(name);
    if (property == nullptr || !property->getFlags().inspect) {
        throw std::invalid_argument(std::format("A \"{}\" shows no property \"{}\" in the inspector.", type.getName(), name));
    }

    return *property;
}

core::Variant PropertyInspector::read(const core::TypeDescriptor::Property& property, std::string_view text) {
    if (!isEditable(property)) {
        throw std::invalid_argument(std::format("The property \"{}\" cannot be edited in the inspector.", property.getName()));
    }

    const char* const last = text.data() + text.size();
    switch (property.getKind()) {
    case core::Variant::Kind::Bool:
        if (text != "true" && text != "false") {
            throw std::invalid_argument(std::format("The property \"{}\" takes \"true\" or \"false\", not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromBool(text == "true");
    case core::Variant::Kind::Integer: {
        if (property.isEnum()) {
            return core::Variant::fromString(std::string(text));
        }

        std::int64_t value = 0;
        const auto [end, error] = std::from_chars(text.data(), last, value);
        if (error != std::errc{} || end != last) {
            throw std::invalid_argument(std::format("The property \"{}\" takes a whole number, not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromInteger(value);
    }
    case core::Variant::Kind::Number: {
        double value = 0.0;
        const auto [end, error] = fast_float::from_chars(text.data(), last, value);
        if (error != std::errc{} || end != last || !std::isfinite(value)) {
            throw std::invalid_argument(std::format("The property \"{}\" takes a number, not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromNumber(value);
    }
    case core::Variant::Kind::String:
        return core::Variant::fromString(std::string(text));
    default:
        return readVector(property, text);
    }
}

core::Variant PropertyInspector::readVector(const core::TypeDescriptor::Property& property, std::string_view text) {
    const core::Variant::Kind kind = property.getKind();
    if (kind == core::Variant::Kind::Color && text.starts_with('#')) {
        if (const std::optional<math::Color> color = math::Color::parse(text)) {
            return core::Variant::fromColor(*color);
        }
    }

    if (kind == core::Variant::Kind::Dvec3) {
        std::array<double, 3> place{};
        if (!Inspector::readNumbers(text, place)) {
            throw std::invalid_argument(std::format("The property \"{}\" takes 3 numbers apart by commas, not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromDVec3({place[0], place[1], place[2]});
    }

    std::array<float, 4> values{};
    const std::size_t count = kind == core::Variant::Kind::Vec2 ? 2 : kind == core::Variant::Kind::Vec3 ? 3 : 4;
    if (!Inspector::readNumbers(text, std::span(values).first(count))) {
        const std::string_view form = kind == core::Variant::Kind::Color ? " or a color such as \"#FF3366CC\"" : "";
        throw std::invalid_argument(std::format("The property \"{}\" takes {} numbers apart by commas{}, not \"{}\".", property.getName(), count, form, text));
    }

    switch (kind) {
    case core::Variant::Kind::Vec2:
        return core::Variant::fromVec2({values[0], values[1]});
    case core::Variant::Kind::Vec3:
        return core::Variant::fromVec3({values[0], values[1], values[2]});
    case core::Variant::Kind::Vec4:
        return core::Variant::fromVec4({values[0], values[1], values[2], values[3]});
    case core::Variant::Kind::Quat:
        return core::Variant::fromQuat({values[0], values[1], values[2], values[3]});
    default:
        return core::Variant::fromColor({values[0], values[1], values[2], values[3]});
    }
}

bool PropertyInspector::isEditable(const core::TypeDescriptor::Property& property) noexcept {
    if (property.isReadOnly()) {
        return false;
    }

    switch (property.getKind()) {
    case core::Variant::Kind::Bool:
    case core::Variant::Kind::Integer:
    case core::Variant::Kind::Number:
    case core::Variant::Kind::String:
    case core::Variant::Kind::Vec2:
    case core::Variant::Kind::Vec3:
    case core::Variant::Kind::Vec4:
    case core::Variant::Kind::Dvec3:
    case core::Variant::Kind::Quat:
    case core::Variant::Kind::Color:
        return true;
    case core::Variant::Kind::Null:
    case core::Variant::Kind::Object:
    case core::Variant::Kind::List:
    case core::Variant::Kind::Map:
        return false;
    }

    return false;
}

// A boolean takes the name that the inspector window shows as a check box, and an enum the name of its values.
std::string_view PropertyInspector::getTypeName(const core::TypeDescriptor::Property& property) noexcept {
    if (property.isEnum()) {
        return "enum";
    }

    return property.getKind() == core::Variant::Kind::Bool ? std::string_view("boolean") : core::EnumNames<core::Variant::Kind>::name(property.getKind());
}

// The names of an enum are copied into the strings that the entry keeps, so listing the same property again allocates nothing.
void PropertyInspector::describeMetadata(const core::TypeDescriptor::Property& property, Inspector::Metadata& metadata) {
    metadata.group.assign(property.getGroup());
    metadata.hint.assign(property.getHint());
    metadata.range = property.getRange();
    metadata.unit.assign(property.getUnit());
    if (!property.getChoices().empty()) {
        metadata.options = property.getChoices();
        return;
    }

    std::size_t count = 0;
    for (std::string_view name = property.getEnumNameAt(0); !name.empty(); name = property.getEnumNameAt(++count)) {
        if (count == metadata.options.size()) {
            metadata.options.emplace_back();
        }

        metadata.options[count].assign(name);
    }

    metadata.options.resize(count);
}

void PropertyInspector::describeValue(const core::TypeDescriptor::Property& property, const core::Variant& value, std::string& text) {
    if (property.isEnum() && value.getKind() == core::Variant::Kind::Integer) {
        text.assign(property.getEnumName(value.getInteger()));
        return;
    }

    appendValue(text, value);
}

void PropertyInspector::appendValue(std::string& output, const core::Variant& value) {
    switch (value.getKind()) {
    case core::Variant::Kind::Null:
        output += "null";
        break;
    case core::Variant::Kind::Bool:
        output += value.getBool() ? "true" : "false";
        break;
    case core::Variant::Kind::Integer:
        Inspector::appendInteger(output, value.getInteger());
        break;
    case core::Variant::Kind::Number:
        Inspector::appendNumber(output, value.getNumber());
        break;
    case core::Variant::Kind::String:
        Inspector::appendText(output, value.getString(), Inspector::kMaxValueText);
        break;
    case core::Variant::Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        Inspector::appendTuple(output, std::array{vector.x, vector.y});
        break;
    }
    case core::Variant::Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        Inspector::appendTuple(output, std::array{vector.x, vector.y, vector.z});
        break;
    }
    case core::Variant::Kind::Vec4: {
        const math::Vec4 vector = value.getVec4();
        Inspector::appendTuple(output, std::array{vector.x, vector.y, vector.z, vector.w});
        break;
    }
    case core::Variant::Kind::Dvec3: {
        const math::DVec3 vector = value.getDVec3();
        Inspector::appendTuple(output, std::array{vector.x, vector.y, vector.z});
        break;
    }
    case core::Variant::Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        Inspector::appendTuple(output, std::array{rotation.x, rotation.y, rotation.z, rotation.w});
        break;
    }
    case core::Variant::Kind::Color: {
        const math::Color color = value.getColor();
        Inspector::appendTuple(output, std::array{color.r, color.g, color.b, color.a});
        break;
    }
    case core::Variant::Kind::Object:
        output += "object";
        break;
    case core::Variant::Kind::List:
        Inspector::appendCount(output, value.getList().size(), "value", "values");
        break;
    case core::Variant::Kind::Map:
        Inspector::appendCount(output, value.getKeys().size(), "key", "keys");
        break;
    }
}

} // namespace haylen::debug
