#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/input/GamepadLabels.hpp"

namespace haylen::platform {

// Tells how a gamepad labels its face buttons from the USB vendor id of its maker, which Android reports and which browsers write into the `id` of a controller of the Gamepad API.
class GamepadVendors final {
  public:
    [[nodiscard]] static input::GamepadLabels getLabels(std::uint16_t vendor) noexcept;

    // Returns the USB vendor id that a browser writes into the `id` of a controller, as `Vendor: 054c` in Chromium and as the hexadecimal number before the first dash in Firefox and Safari, such as `54c-0ce6-`, and the vendor of the controllers of XInput, which browsers name by that API alone.
    [[nodiscard]] static std::optional<std::uint16_t> findInBrowserId(std::string_view id) noexcept;

    // Returns the USB product id that a browser writes into the `id` of a controller, as `Product: 0ce6` in Chromium and as the hexadecimal number between the first two dashes in Firefox and Safari, such as `54c-0ce6-`.
    [[nodiscard]] static std::optional<std::uint16_t> findProductInBrowserId(std::string_view id) noexcept;

  private:
    static constexpr std::uint16_t kXInputVendor = 0x045E;

    static constexpr std::array<std::pair<std::uint16_t, input::GamepadLabels>, 3> kVendors{{
        {0x045E, input::GamepadLabels::Letters},
        {0x054C, input::GamepadLabels::Shapes},
        {0x057E, input::GamepadLabels::SwappedLetters},
    }};

    [[nodiscard]] static std::optional<std::uint16_t> readHex(std::string_view text) noexcept;
    [[nodiscard]] static bool namesXInput(std::string_view id) noexcept;
};

} // namespace haylen::platform
