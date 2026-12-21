#include "haylen/platform/WindowPlacement.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::platform {

// The display is `"primary"`, a number from 1 in the order of the displays or the id of a display.
void WindowPlacement::readDisplay(const core::JsonReader& target) {
    static constexpr std::string_view kNeeds = "\"primary\", the number of a display from 1 or the id of a display";
    const core::Json& value = target.getValue();
    if (value.is_number()) {
        const std::int64_t index = target.readInteger();
        if (index < 1) {
            target.fail(kNeeds);
        }

        number = static_cast<std::size_t>(index);
        return;
    }

    if (!value.is_string() || value.get_ref<const std::string&>().empty()) {
        target.fail(kNeeds);
    }

    display = value == "primary" ? std::string() : value.get<std::string>();
}

WindowPlacement WindowPlacement::fromJson(const core::JsonReader& value) {
    WindowPlacement placement;
    if (value.getValue() == "center") {
        return placement;
    }

    if (!value.isObject()) {
        value.fail("\"center\", a point with \"x\" and \"y\" or an object with an \"anchor\"");
    }

    if (value.find("x") || value.find("y")) {
        value.requireObject({"x", "y"});
        placement.point = math::Vec2{value.at("x").readFloat(), value.at("y").readFloat()};
        return placement;
    }

    value.requireObject({"anchor", "area", "display", "offset", "fill"});
    value.readInto("anchor", placement.anchor);
    value.readInto("area", placement.area);
    value.readInto("fill", placement.fill);
    value.readInto("offset", placement.offset);
    if (const std::optional<core::JsonReader> target = value.find("display")) {
        placement.readDisplay(*target);
    }

    return placement;
}

core::Json WindowPlacement::toJson() const {
    if (point) {
        return {{"x", core::JsonNumber::fromFloat(point->x)}, {"y", core::JsonNumber::fromFloat(point->y)}};
    }

    const core::Json target = number != 0 ? core::Json(number) : core::Json(display.empty() ? std::string("primary") : display);
    return {{"anchor", core::EnumNames<Anchor>::name(anchor)}, {"area", core::EnumNames<Area>::name(area)}, {"display", target}, {"offset", {core::JsonNumber::fromFloat(offset.x), core::JsonNumber::fromFloat(offset.y)}}, {"fill", core::EnumNames<Fill>::name(fill)}};
}

const Display& WindowPlacement::findDisplay(std::span<const Display> displays) const {
    if (number >= 1 && number <= displays.size()) {
        return displays[number - 1];
    }

    const auto named = std::ranges::find(displays, display, &Display::id);
    if (!display.empty() && named != displays.end()) {
        return *named;
    }

    const auto primary = std::ranges::find_if(displays, &Display::primary);
    return primary != displays.end() ? *primary : displays.front();
}

math::Rect2D WindowPlacement::resolve(std::span<const Display> displays, math::Vec2 size) const {
    if (point) {
        return {point->x, point->y, size.x, size.y};
    }

    const Display& target = findDisplay(displays);
    const math::Rect2D& region = area == Area::Work ? target.workArea : target.bounds;
    const float width = fill == Fill::Width || fill == Fill::Both ? region.width : size.x;
    const float height = fill == Fill::Height || fill == Fill::Both ? region.height : size.y;

    float x = region.x + (region.width - width) * 0.5F;
    if (anchor == Anchor::Left || anchor == Anchor::TopLeft || anchor == Anchor::BottomLeft) {
        x = region.x;
    } else if (anchor == Anchor::Right || anchor == Anchor::TopRight || anchor == Anchor::BottomRight) {
        x = region.getRight() - width;
    }

    float y = region.y + (region.height - height) * 0.5F;
    if (anchor == Anchor::Top || anchor == Anchor::TopLeft || anchor == Anchor::TopRight) {
        y = region.y;
    } else if (anchor == Anchor::Bottom || anchor == Anchor::BottomLeft || anchor == Anchor::BottomRight) {
        y = region.getBottom() - height;
    }

    return {std::round(x + offset.x), std::round(y + offset.y), width, height};
}

} // namespace haylen::platform
