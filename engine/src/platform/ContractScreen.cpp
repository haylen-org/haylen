#include "platform/ContractScreen.hpp"

#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

EdgeInsets ContractScreen::write(const math::Insets& value) noexcept {
    return {.left = value.left, .top = value.top, .right = value.right, .bottom = value.bottom};
}

math::Insets ContractScreen::read(const EdgeInsets& value) noexcept {
    return {.left = value.left, .top = value.top, .right = value.right, .bottom = value.bottom};
}

DeviceScreenClient::Orientation ContractScreen::write(Orientation value) noexcept {
    static_assert(static_cast<DeviceScreenClient::Orientation>(Orientation::Landscape) == DeviceScreenClient::Orientation::Landscape && static_cast<DeviceScreenClient::Orientation>(Orientation::Portrait) == DeviceScreenClient::Orientation::Portrait && static_cast<DeviceScreenClient::Orientation>(Orientation::Any) == DeviceScreenClient::Orientation::Any);
    return static_cast<DeviceScreenClient::Orientation>(value);
}

Orientation ContractScreen::read(DeviceScreenClient::Orientation value) noexcept {
    return static_cast<Orientation>(value);
}

DeviceScreenClient::StatusBar ContractScreen::write(Window::StatusBar value) noexcept {
    static_assert(static_cast<DeviceScreenClient::StatusBar>(Window::StatusBar::Hidden) == DeviceScreenClient::StatusBar::Hidden && static_cast<DeviceScreenClient::StatusBar>(Window::StatusBar::Auto) == DeviceScreenClient::StatusBar::Auto);
    static_assert(static_cast<DeviceScreenClient::StatusBar>(Window::StatusBar::Light) == DeviceScreenClient::StatusBar::Light && static_cast<DeviceScreenClient::StatusBar>(Window::StatusBar::Dark) == DeviceScreenClient::StatusBar::Dark);
    return static_cast<DeviceScreenClient::StatusBar>(value);
}

Window::StatusBar ContractScreen::read(DeviceScreenClient::StatusBar value) noexcept {
    return static_cast<Window::StatusBar>(value);
}

DeviceScreenClient::SystemGestures ContractScreen::write(Window::SystemGestures value) noexcept {
    static_assert(static_cast<DeviceScreenClient::SystemGestures>(Window::SystemGestures::System) == DeviceScreenClient::SystemGestures::System && static_cast<DeviceScreenClient::SystemGestures>(Window::SystemGestures::Deferred) == DeviceScreenClient::SystemGestures::Deferred);
    static_assert(static_cast<DeviceScreenClient::SystemGestures>(Window::SystemGestures::AutoHideIndicator) == DeviceScreenClient::SystemGestures::AutoHideIndicator);
    return static_cast<DeviceScreenClient::SystemGestures>(value);
}

Window::SystemGestures ContractScreen::read(DeviceScreenClient::SystemGestures value) noexcept {
    return static_cast<Window::SystemGestures>(value);
}

DeviceScreenClient::Fold ContractScreen::write(const std::optional<Fold>& value) noexcept {
    static_assert(static_cast<DeviceScreenClient::FoldAxis>(Fold::Axis::Vertical) == DeviceScreenClient::FoldAxis::Vertical && static_cast<DeviceScreenClient::FoldAxis>(Fold::Axis::Horizontal) == DeviceScreenClient::FoldAxis::Horizontal);
    static_assert(static_cast<DeviceScreenClient::FoldState>(Fold::State::Flat) == DeviceScreenClient::FoldState::Flat && static_cast<DeviceScreenClient::FoldState>(Fold::State::HalfOpened) == DeviceScreenClient::FoldState::HalfOpened);
    if (!value) {
        return {};
    }

    return {.present = true, .bounds = value->bounds, .axis = static_cast<DeviceScreenClient::FoldAxis>(value->axis), .state = static_cast<DeviceScreenClient::FoldState>(value->state), .separating = value->separating, .occluding = value->occluding};
}

std::optional<Fold> ContractScreen::read(const DeviceScreenClient::Fold& value) noexcept {
    if (!value.present) {
        return std::nullopt;
    }

    return Fold{.bounds = value.bounds, .axis = static_cast<Fold::Axis>(value.axis), .state = static_cast<Fold::State>(value.state), .separating = value.separating, .occluding = value.occluding};
}

DeviceScreenClient::Ambient ContractScreen::write(const Ambient& value) noexcept {
    return {.active = value.active, .lowBit = value.lowBit, .burnInProtection = value.burnInProtection};
}

Ambient ContractScreen::read(const DeviceScreenClient::Ambient& value) noexcept {
    return {.active = value.active, .lowBit = value.lowBit, .burnInProtection = value.burnInProtection};
}

void ContractScreen::read(const DeviceScreenClient::Cutouts& value, std::vector<math::Rect2D>& cutouts) {
    cutouts.clear();
    for (const HaylenRect& area : value.areas) {
        cutouts.push_back(core::ContractValues::fromC(area));
    }
}

} // namespace haylen::platform
