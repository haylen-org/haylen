#pragma once

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes {

// Turns the values of properties into the JSON of saved nodes and back: booleans, numbers and strings as themselves, a number without end, which JSON has no form for, as `infinity` or `-infinity`, the value of an enum by its name, vectors and rotations as arrays of their numbers, colors as text such as `#FFFFFFFF`, or as an array of their red, green, blue and alpha where the text cannot hold them, such as a color of light above 1, and lists as arrays of their items.
class PropertyJson final {
  public:
    // Reads the JSON value as a value of the property of the owner, such as the name of a component type. Throws `std::invalid_argument` naming the property and its owner for a value of another shape or a number past the range of floats.
    [[nodiscard]] static core::Variant read(std::string_view owner, const core::TypeDescriptor::Property& property, const core::Json& value);

    // Returns the value that the property takes for a value that a script or a tool gives it, by the checks of `read` and with its sentences.
    [[nodiscard]] static core::Variant accept(std::string_view owner, const core::TypeDescriptor::Property& property, const core::Variant& value);

    // Writes a value of the property. Throws `std::invalid_argument` naming the property for a value that is not a number and for one of a kind that JSON does not hold.
    [[nodiscard]] static core::Json write(const core::TypeDescriptor::Property& property, const core::Variant& value);

  private:
    static constexpr std::string_view kInfinity = "infinity";
    static constexpr std::string_view kNegativeInfinity = "-infinity";

    struct Subject {
        std::string_view owner;
        const core::TypeDescriptor::Property& property;
    };

    [[nodiscard]] static core::Variant readKind(const Subject& subject, core::Variant::Kind kind, const core::Json& value);
    [[nodiscard]] static core::Json writeValue(const core::TypeDescriptor::Property& property, const core::Variant& value);
    [[nodiscard]] static float number(const Subject& subject, const core::Json& value, std::size_t index);
    [[nodiscard]] static double wideNumber(const Subject& subject, const core::Json& value, std::size_t index);
    static void requireNumbers(const core::TypeDescriptor::Property& property, std::initializer_list<float> numbers);
    [[noreturn]] static void refuseNotANumber(const core::TypeDescriptor::Property& property);
    [[nodiscard]] static core::Json writeNumber(const core::TypeDescriptor::Property& property, double value);

    // A number of the range of floats or one without end, or nothing for a value that is neither.
    [[nodiscard]] static std::optional<double> readNumber(const Subject& subject, const core::Json& value);
    [[noreturn]] static void refuse(const Subject& subject, std::string_view expected);
    [[noreturn]] static void refuse(const Subject& subject, core::Variant::Kind kind);
};

} // namespace haylen::nodes
