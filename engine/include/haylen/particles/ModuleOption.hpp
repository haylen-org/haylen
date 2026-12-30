#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles {

// An option that an emitter of either dimension gives a module of a plugin, by the name that the module declares, such as the strength of a vortex: one to four numbers, whose numbers past the size are 0.
struct ModuleOption {
    static constexpr std::uint32_t kMostNumbers = 4;

    ModuleOption() = default;
    ModuleOption(std::string option, float number);
    ModuleOption(std::string option, math::Vec2 numbers);
    ModuleOption(std::string option, math::Vec3 numbers);
    ModuleOption(std::string option, math::Vec4 numbers, std::uint32_t count = kMostNumbers);
    ModuleOption(std::string option, const math::Color& color);

    // Takes a number, a vector, a color or a list of one to four numbers. Throws `std::invalid_argument` with a sentence that names the option for any other value.
    [[nodiscard]] static ModuleOption fromVariant(std::string option, const core::Variant& value);

    // The value as the number or the vector of its size.
    [[nodiscard]] core::Variant toVariant() const;

    [[nodiscard]] bool operator==(const ModuleOption&) const = default;

    std::string name;
    math::Vec4 value{};
    std::uint32_t size = 1;

  private:
    [[nodiscard]] static ModuleOption fromList(std::string option, std::span<const core::Variant> items);
    [[nodiscard]] static float toFloat(double number, std::string_view option);
};

} // namespace haylen::particles
