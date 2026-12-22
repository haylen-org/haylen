#pragma once

#include <optional>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::platform {

// Converts what the screen of a device holds around the app between the types of the engine and those of `haylen.platform.DeviceScreen`, whose enums keep the order of the enums of the engine.
class ContractScreen final {
  public:
    [[nodiscard]] static EdgeInsets write(const math::Insets& value) noexcept;
    [[nodiscard]] static math::Insets read(const EdgeInsets& value) noexcept;

    [[nodiscard]] static DeviceScreenClient::Orientation write(Orientation value) noexcept;
    [[nodiscard]] static Orientation read(DeviceScreenClient::Orientation value) noexcept;

    [[nodiscard]] static DeviceScreenClient::StatusBar write(Window::StatusBar value) noexcept;
    [[nodiscard]] static Window::StatusBar read(DeviceScreenClient::StatusBar value) noexcept;

    [[nodiscard]] static DeviceScreenClient::SystemGestures write(Window::SystemGestures value) noexcept;
    [[nodiscard]] static Window::SystemGestures read(DeviceScreenClient::SystemGestures value) noexcept;

    [[nodiscard]] static DeviceScreenClient::Fold write(const std::optional<Fold>& value) noexcept;
    [[nodiscard]] static std::optional<Fold> read(const DeviceScreenClient::Fold& value) noexcept;

    [[nodiscard]] static DeviceScreenClient::Ambient write(const Ambient& value) noexcept;
    [[nodiscard]] static Ambient read(const DeviceScreenClient::Ambient& value) noexcept;

    // Copies the cutouts, which the contract lends until the next call.
    static void read(const DeviceScreenClient::Cutouts& value, std::vector<math::Rect2D>& cutouts);
};

} // namespace haylen::platform
