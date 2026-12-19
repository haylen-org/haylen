#pragma once

#include <cstddef>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Moves the values of the type registry between variants and the JSON of files, such as the components of a node in its description: null, booleans, integers, numbers and strings as JSON values, vectors and rotations as arrays of their numbers, colors as arrays of red, green, blue and alpha, lists as arrays and maps as objects. An object of the app has no JSON form.
class VariantJson final {
  public:
    // Writes a value as JSON. Throws `std::invalid_argument` for an object.
    [[nodiscard]] static Json write(const Variant& value);

    // Writes the value of a property as JSON, with the name of the value of an enum, and with the errors of the other `write`.
    [[nodiscard]] static Json write(const TypeDescriptor::Property& property, const Variant& value);

    // Reads any JSON value by its own type: an array as a list, an object as a map, and a number without a fraction or an exponent as an integer.
    [[nodiscard]] static Variant read(const Json& value);

    // Reads the JSON value of a property as the kind of the property: a vector, a rotation or a color from an array of its numbers, the value of an enum from its name, a number for a number or an integer property, null for a nullable property and any value for a property of any kind. Throws `std::invalid_argument` with a sentence that names the property and what it takes, and the property checks the value further as it is written.
    [[nodiscard]] static Variant read(const TypeDescriptor::Property& property, const Json& value);

  private:
    template <std::size_t Count> [[nodiscard]] static bool isNumbers(const Json& value) {
        if (!value.is_array() || value.size() != Count) {
            return false;
        }

        for (const Json& item : value) {
            if (!item.is_number()) {
                return false;
            }
        }

        return true;
    }

    [[nodiscard]] static Variant readKind(const TypeDescriptor::Property& property, const Json& value);
    [[nodiscard]] static const char* describeKind(Variant::Kind kind) noexcept;
};

} // namespace haylen::core
