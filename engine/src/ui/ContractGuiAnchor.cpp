#include "ui/ContractGuiAnchor.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>

#include "haylen/math/Color.hpp"

namespace haylen::ui {

ContractGuiAnchor::~ContractGuiAnchor() {
    client.release();
}

GuiAnchor::Spot ContractGuiAnchor::locate(const Frame& frame) {
    const GuiAnchorClient::Spot answer = client.locate({.display = frame.display, .safe = frame.safe, .number = frame.number, .seconds = frame.seconds});
    const bool finite = answer.point.isFinite() && answer.pivot.isFinite() && std::isfinite(answer.scale) && std::isfinite(answer.opacity) && std::isfinite(answer.distance);
    if (!finite) {
        throw std::invalid_argument("The anchor that a plugin gives a GUI must answer its spot in finite numbers.");
    }

    Spot spot{
        .visible = answer.visible,
        .point = answer.point,
        .pivot = answer.pivot,
        .scale = answer.scale,
        .opacity = answer.opacity,
        .distance = answer.distance,
        .clampToScreen = answer.clampToScreen,
        .area = answer.area,
        .arrow = answer.arrow,
        .moving = answer.moving,
    };
    if (answer.leader.width > 0.0F) {
        const std::optional<math::Color> color = answer.leader.color.a > 0.0F ? std::optional(answer.leader.color) : std::nullopt;
        spot.leader = {.point = answer.leader.point, .color = color, .width = answer.leader.width};
    }

    return spot;
}

} // namespace haylen::ui
