#include "haylen/ui/PropertyWriter.hpp"

#include <array>
#include <optional>
#include <string_view>

#include "core/VariantJson.hpp"
#include "haylen/core/JsonNumber.hpp"

namespace haylen::ui {

core::Json PropertyWriter::toJson(bool value) {
    return value;
}

core::Json PropertyWriter::toJson(const std::string& value) {
    return value;
}

core::Json PropertyWriter::toJson(float value) {
    return core::JsonNumber::fromFloat(value);
}

core::Json PropertyWriter::toJson(double value) {
    return value;
}

core::Json PropertyWriter::toJson(int value) {
    return value;
}

core::Json PropertyWriter::toJson(const math::Color& value) {
    return value.toHex();
}

core::Json PropertyWriter::toJson(const TextValue& value) {
    if (value.key.empty()) {
        return value.literal;
    }

    core::Json translation{{"key", value.key}};
    if (!value.arguments.isNil() && !value.arguments.getKeys().empty()) {
        translation["arguments"] = core::VariantJson::toJson(value.arguments);
    }

    return translation;
}

core::Json PropertyWriter::toJson(const DirectionalInsets& value) {
    const bool complete = value.getTop() && value.getBottom() && value.getFirst() && value.getSecond();
    if (complete && !value.isLogical()) {
        return core::Json::array({core::JsonNumber::fromFloat(*value.getTop()), core::JsonNumber::fromFloat(*value.getSecond()), core::JsonNumber::fromFloat(*value.getBottom()), core::JsonNumber::fromFloat(*value.getFirst())});
    }

    core::Json sides = core::Json::object();
    const std::array<std::pair<std::string_view, const std::optional<float>*>, 4> named{{
        {"top", &value.getTop()},
        {"bottom", &value.getBottom()},
        {value.isLogical() ? "start" : "left", &value.getFirst()},
        {value.isLogical() ? "end" : "right", &value.getSecond()},
    }};

    for (const auto& [name, side] : named) {
        if (*side) {
            sides[std::string(name)] = core::JsonNumber::fromFloat(**side);
        }
    }

    return sides;
}

core::Json PropertyWriter::toJson(const text::Gradient& value) {
    core::Json stops = core::Json::array();
    for (const text::Gradient::Stop& stop : value.getStops()) {
        stops.push_back(core::Json::array({core::JsonNumber::fromFloat(stop.offset), stop.color.toHex()}));
    }

    return {{"stops", std::move(stops)}, {"angle", core::JsonNumber::fromFloat(value.getAngle())}};
}

core::Json PropertyWriter::toJson(Theme::Color value) {
    return std::string(Theme::colorName(value));
}

} // namespace haylen::ui
