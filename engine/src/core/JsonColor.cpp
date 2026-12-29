#include "core/JsonColor.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::core {

Json JsonColor::write(const math::Color& color) {
    std::string text = color.toHex();
    if (math::Color::parse(text) == color) {
        return text;
    }

    return Json::array({JsonNumber::fromFloat(color.r), JsonNumber::fromFloat(color.g), JsonNumber::fromFloat(color.b), JsonNumber::fromFloat(color.a)});
}

std::optional<math::Color> JsonColor::read(const Json& value) {
    if (value.is_string()) {
        return math::Color::parse(value.get_ref<const std::string&>());
    }

    std::array<float, 4> channels{};
    const bool numbers = value.is_array() && value.size() == channels.size() && std::ranges::all_of(value, [](const Json& channel) { return channel.is_number() && JsonNumber::fitsFloat(channel.get<double>()); });
    if (!numbers) {
        return std::nullopt;
    }

    for (std::size_t index = 0; index < channels.size(); ++index) {
        channels[index] = JsonNumber::toFloat(value[index]);
    }

    return math::Color{channels[0], channels[1], channels[2], channels[3]};
}

} // namespace haylen::core
