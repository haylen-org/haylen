#include "runtime/android/GamepadMappings.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace haylen::platform::android {

float GamepadMappings::Axis::measure(float value) const noexcept {
    return maximum > minimum ? std::clamp((value - minimum) / (maximum - minimum) * 2.0F - 1.0F, -1.0F, 1.0F) : 0.0F;
}

std::optional<GamepadMapping> GamepadMappings::find(const Identity& identity) const {
    if (identity.vendor == 0) {
        return std::nullopt;
    }

    // The bus of Bluetooth, the vendor, the product and what the controller has, each with its low byte first.
    const auto swap = [](std::uint16_t value) { return static_cast<unsigned int>((value & 0xFFU) << 8U | value >> 8U); };
    const std::string key = std::format("05000000{:04x}0000{:04x}0000{:04x}{:04x},", swap(identity.vendor), swap(identity.product), swap(static_cast<std::uint16_t>(identity.keys)), swap(describeAxes(identity.axes)));
    for (std::size_t begin = 0; begin < list.size();) {
        const std::size_t end = std::min(list.find('\n', begin), list.size());
        const std::string_view line = list.substr(begin, end - begin);
        const std::size_t fields = line.find(',', key.size());
        if (line.starts_with(key) && fields != std::string_view::npos) {
            return GamepadMapping::read(line.substr(fields + 1));
        }
        begin = end + 1;
    }
    return std::nullopt;
}

// The list counts the axes by their numbers in Android, with the brake before the gas and `Z` right before `RZ`, so the pairs of a stick stay together.
std::vector<GamepadMappings::Axis> GamepadMappings::order(std::vector<Axis> axes) {
    constexpr std::int32_t kZ = 11;
    constexpr std::int32_t kRz = 14;
    constexpr std::int32_t kHatX = 15;
    constexpr std::int32_t kHatY = 16;
    constexpr std::int32_t kGas = 22;
    constexpr std::int32_t kBrake = 23;
    std::erase_if(axes, [](const Axis& axis) { return axis.id == kHatX || axis.id == kHatY; });
    // clang-format off
    const auto rank = [](const Axis& axis) {
        if (axis.id == kGas || axis.id == kBrake) {
            return axis.id == kGas ? kBrake : kGas;
        }
        if (axis.id == kZ) {
            return kRz - 1;
        }
        return axis.id > kZ && axis.id < kRz ? axis.id - 1 : axis.id;
    };
    // clang-format on
    std::ranges::stable_sort(axes, {}, rank);
    return axes;
}

// The list tells the pairs of axes of a controller, and with the highest bit that `Z` moved behind others in their order.
std::uint16_t GamepadMappings::describeAxes(const std::vector<Axis>& axes) {
    const std::vector<Axis> ordered = order(axes);
    std::uint16_t described = 0;
    for (const auto& [count, bits] : std::to_array<std::pair<std::size_t, std::uint16_t>>({{2, 0x0003}, {4, 0x000C}, {6, 0x0030}})) {
        if (ordered.size() >= count) {
            described = static_cast<std::uint16_t>(described | bits);
        }
    }

    const bool hasZ = std::ranges::find(ordered, 11, &Axis::id) != ordered.end();
    const bool hasBetween = std::ranges::any_of(ordered, [](const Axis& axis) { return axis.id == 12 || axis.id == 13; });
    return static_cast<std::uint16_t>(described | (hasZ && hasBetween ? 0x8000U : 0U));
}

} // namespace haylen::platform::android
