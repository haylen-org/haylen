#include "haylen/ui/PropertyWriter.hpp"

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
    if (!value.arguments.empty()) {
        translation["args"] = value.arguments;
    }

    return translation;
}

core::Json PropertyWriter::toJson(const math::Insets& value) {
    return core::Json::array({core::JsonNumber::fromFloat(value.top), core::JsonNumber::fromFloat(value.right), core::JsonNumber::fromFloat(value.bottom), core::JsonNumber::fromFloat(value.left)});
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
