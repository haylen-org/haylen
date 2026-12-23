#pragma once

#include <cstddef>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes {

// Turns the values of properties into the JSON of saved nodes and back: booleans, numbers and strings as themselves, the value of an enum by its name, vectors and rotations as arrays of their numbers, colors as text such as `#FFFFFFFF` and lists as arrays of their items.
class PropertyJson final {
  public:
    // Reads the JSON value as a value of the property of the owner, such as the name of a component type. Throws `std::invalid_argument` naming the property and its owner for a value of another shape or a number past the range of floats.
    [[nodiscard]] static core::Variant read(std::string_view owner, const core::TypeDescriptor::Property& property, const core::Json& value);

    [[nodiscard]] static core::Json write(const core::TypeDescriptor::Property& property, const core::Variant& value);

  private:
    struct Subject {
        std::string_view owner;
        const core::TypeDescriptor::Property& property;
    };

    [[nodiscard]] static core::Variant readKind(const Subject& subject, core::Variant::Kind kind, const core::Json& value);
    [[nodiscard]] static core::Json writeValue(const core::TypeDescriptor::Property& property, const core::Variant& value);
    [[nodiscard]] static float number(const Subject& subject, const core::Json& value, std::size_t index);
    [[nodiscard]] static float toFloat(const Subject& subject, const core::Json& value);
    [[noreturn]] static void refuse(const Subject& subject, std::string_view expected);
    [[noreturn]] static void refuse(const Subject& subject, core::Variant::Kind kind);
};

} // namespace haylen::nodes
