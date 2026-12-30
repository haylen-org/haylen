#include "haylen/particles/ModuleOption.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

namespace haylen::particles {

ModuleOption::ModuleOption(std::string option, float number) : name(std::move(option)), value{number, 0.0F, 0.0F, 0.0F} {}

ModuleOption::ModuleOption(std::string option, math::Vec2 numbers) : name(std::move(option)), value{numbers.x, numbers.y, 0.0F, 0.0F}, size(2) {}

ModuleOption::ModuleOption(std::string option, math::Vec3 numbers) : name(std::move(option)), value{numbers.x, numbers.y, numbers.z, 0.0F}, size(3) {}

ModuleOption::ModuleOption(std::string option, math::Vec4 numbers, std::uint32_t count) : name(std::move(option)), value(numbers), size(count) {}

ModuleOption::ModuleOption(std::string option, const math::Color& color) : name(std::move(option)), value{color.r, color.g, color.b, color.a}, size(kMostNumbers) {}

ModuleOption ModuleOption::fromVariant(std::string option, const core::Variant& value) {
    using Kind = core::Variant::Kind;
    switch (value.getKind()) {
    case Kind::Integer:
    case Kind::Number:
        return {option, toFloat(value.getNumber(), option)};
    case Kind::Vec2:
        return {std::move(option), value.getVec2()};
    case Kind::Vec3:
        return {std::move(option), value.getVec3()};
    case Kind::Vec4:
        return {std::move(option), value.getVec4()};
    case Kind::Color:
        return {std::move(option), value.getColor()};
    case Kind::List:
        return fromList(std::move(option), value.getList());
    default:
        throw std::invalid_argument(std::format("The option \"{}\" of a particle module takes a number, a vector, a color or a list of 1 to 4 numbers.", option));
    }
}

ModuleOption ModuleOption::fromList(std::string option, std::span<const core::Variant> items) {
    // clang-format off
    const bool numeric = std::ranges::all_of(items, [](const core::Variant& item) {
        return item.getKind() == core::Variant::Kind::Integer || item.getKind() == core::Variant::Kind::Number;
    });
    // clang-format on
    if (!numeric || items.empty() || items.size() > kMostNumbers) {
        throw std::invalid_argument(std::format("The option \"{}\" of a particle module takes a list of 1 to 4 numbers.", option));
    }

    std::array<float, kMostNumbers> numbers{};
    for (std::size_t index = 0; index < items.size(); ++index) {
        numbers[index] = toFloat(items[index].getNumber(), option);
    }

    return {std::move(option), math::Vec4{numbers[0], numbers[1], numbers[2], numbers[3]}, static_cast<std::uint32_t>(items.size())};
}

float ModuleOption::toFloat(double number, std::string_view option) {
    if (!(std::abs(number) <= std::numeric_limits<float>::max())) {
        throw std::invalid_argument(std::format("The option \"{}\" of a particle module takes a finite number.", option));
    }

    return static_cast<float>(number);
}

core::Variant ModuleOption::toVariant() const {
    switch (size) {
    case 1:
        return core::Variant::fromNumber(value.x);
    case 2:
        return core::Variant::fromVec2({value.x, value.y});
    case 3:
        return core::Variant::fromVec3({value.x, value.y, value.z});
    default:
        return core::Variant::fromVec4(value);
    }
}

} // namespace haylen::particles
