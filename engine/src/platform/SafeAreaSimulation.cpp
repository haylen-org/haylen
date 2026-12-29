#include "haylen/platform/SafeAreaSimulation.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::platform {

float SafeAreaSimulation::readSide(const core::Json& value) {
    if (!value.is_number() || !std::isfinite(value.get<double>()) || value.get<double>() < 0.0) {
        throw std::invalid_argument("A simulated safe area needs non-negative insets.");
    }

    return core::JsonNumber::toFloat(value);
}

SafeAreaSimulation SafeAreaSimulation::fromJson(const core::Json& value) {
    SafeAreaSimulation simulation;
    if (value.is_string()) {
        const auto found = std::ranges::find(kDevices, value.get<std::string>(), &Device::name);
        if (found == kDevices.end()) {
            throw std::invalid_argument("There is no simulated device named \"" + value.get<std::string>() + "\". Use \"iphoneNotch\", \"iphoneDynamicIsland\", \"ipad\", \"androidGestureBar\", \"television\" or \"watchRound\".");
        }

        simulation.device = static_cast<std::size_t>(found - kDevices.begin());
        return simulation;
    }

    std::vector<float> sides;
    if (value.is_number()) {
        sides.assign(4, readSide(value));
    } else if (value.is_array() && (value.size() == 2 || value.size() == 4)) {
        for (const core::Json& side : value) {
            sides.push_back(readSide(side));
        }
    } else {
        throw std::invalid_argument("A simulated safe area is a device name or one, two or four insets.");
    }

    simulation.insets = sides.size() == 2 ? math::Insets{.left = sides[1], .top = sides[0], .right = sides[1], .bottom = sides[0]} : math::Insets{.left = sides[3], .top = sides[0], .right = sides[1], .bottom = sides[2]};
    return simulation;
}

math::Insets SafeAreaSimulation::getInsets(math::Vec2 framebuffer, float pixelDensity) const noexcept {
    if (!device) {
        return {.left = insets.left * pixelDensity, .top = insets.top * pixelDensity, .right = insets.right * pixelDensity, .bottom = insets.bottom * pixelDensity};
    }

    // The device turns with the window, so its insets keep their share of the screen along each axis.
    const Device& simulated = kDevices[*device];
    const bool landscape = framebuffer.x > framebuffer.y;
    const math::Vec2 screen = landscape ? math::Vec2{simulated.screen.y, simulated.screen.x} : simulated.screen;
    const math::Insets& sides = landscape ? simulated.landscape : simulated.portrait;
    const math::Vec2 scale = framebuffer / screen;
    return {.left = sides.left * scale.x, .top = sides.top * scale.y, .right = sides.right * scale.x, .bottom = sides.bottom * scale.y};
}

// A device in landscape lies with its top to the left, so the cutout at the top of its portrait screen sits along the left edge.
void SafeAreaSimulation::getCutouts(math::Vec2 framebuffer, std::vector<math::Rect2D>& cutouts) const {
    cutouts.clear();

    if (!device || kDevices[*device].cutout.width <= 0.0F) {
        return;
    }

    const Device& simulated = kDevices[*device];
    const math::Rect2D& cutout = simulated.cutout;
    const bool landscape = framebuffer.x > framebuffer.y;
    const math::Vec2 screen = landscape ? math::Vec2{simulated.screen.y, simulated.screen.x} : simulated.screen;
    const math::Rect2D turned = landscape ? math::Rect2D{cutout.y, simulated.screen.x - cutout.x - cutout.width, cutout.height, cutout.width} : cutout;
    const math::Vec2 scale = framebuffer / screen;
    cutouts.push_back({turned.x * scale.x, turned.y * scale.y, turned.width * scale.x, turned.height * scale.y});
}

bool SafeAreaSimulation::isRound() const noexcept {
    return device && kDevices[*device].round;
}

core::Json SafeAreaSimulation::toJson() const {
    if (device) {
        return std::string(kDevices[*device].name);
    }

    return core::Json::array({core::JsonNumber::fromFloat(insets.top), core::JsonNumber::fromFloat(insets.right), core::JsonNumber::fromFloat(insets.bottom), core::JsonNumber::fromFloat(insets.left)});
}

} // namespace haylen::platform
