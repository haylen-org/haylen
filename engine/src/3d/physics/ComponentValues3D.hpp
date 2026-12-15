#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Reads the properties of the physics components of 3D nodes from their JSON values, with sentences that name the component and the property of a value it refuses.
class ComponentValues3D final {
  public:
    // Each throws `std::invalid_argument` for a value of another kind or a number that is not finite.
    [[nodiscard]] static float readNumber(std::string_view component, std::string_view property, const core::Json& value);
    [[nodiscard]] static bool readBoolean(std::string_view component, std::string_view property, const core::Json& value);
    [[nodiscard]] static math::Vec3 readVector(std::string_view component, std::string_view property, const core::Json& value);

    // Reads one of the names of an enum. Throws `std::invalid_argument` for another value, with the names it takes.
    template <typename Enum> [[nodiscard]] static Enum readName(std::string_view component, std::string_view property, const core::Json& value) {
        const std::optional<Enum> found = value.is_string() ? core::EnumNames<Enum>::fromName(value.get<std::string>()) : std::nullopt;
        if (!found) {
            throw std::invalid_argument(refusal(component, property, names(core::EnumNames<Enum>::kNames)));
        }

        return *found;
    }

    [[nodiscard]] static core::Json write(math::Vec3 value);

    // The sentence for an unknown property of a component.
    [[nodiscard]] static std::string unknown(std::string_view component, std::string_view property);

  private:
    [[nodiscard]] static std::string refusal(std::string_view component, std::string_view property, std::string_view expected);

    template <typename Names> [[nodiscard]] static std::string names(const Names& table) {
        std::string text = "one of";
        for (std::size_t index = 0; index < table.size(); ++index) {
            text += index == 0 ? " \"" : index + 1 == table.size() ? " or \"" : ", \"";
            text += table[index].first;
            text += '"';
        }

        return text;
    }
};

} // namespace haylen::physics3d
