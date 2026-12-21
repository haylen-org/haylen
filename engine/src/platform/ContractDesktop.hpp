#pragma once

#include <span>
#include <vector>

#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/platform/native/HaylenNative.h"

namespace haylen::platform {

// Converts what the desktop of a platform takes and gives between the types of the engine and those of `haylen.platform.Desktop`, whose passthrough keeps the order of the passthrough of the engine.
class ContractDesktop final {
  public:
    // The regions of a passthrough in the form of the contract, which borrow the points that the holder keeps.
    class Regions final {
      public:
        [[nodiscard]] std::span<const HaylenPlatformDesktopRegion> write(std::span<const math::Polygon2D::Outline> outlines);

      private:
        std::vector<HaylenVec2> points;
        std::vector<HaylenPlatformDesktopRegion> regions;
    };

    [[nodiscard]] static DesktopClient::Style write(const WindowStyle& value) noexcept;
    [[nodiscard]] static WindowStyle read(const DesktopClient::Style& value) noexcept;

    [[nodiscard]] static DesktopClient::Passthrough write(Window::Passthrough value) noexcept;
    [[nodiscard]] static Window::Passthrough read(DesktopClient::Passthrough value) noexcept;

    [[nodiscard]] static std::vector<math::Polygon2D::Outline> read(std::span<const HaylenPlatformDesktopRegion> regions);

    [[nodiscard]] static DesktopClient::NativeWindow write(const HaylenNativeWindow& value) noexcept;
    [[nodiscard]] static HaylenNativeWindow read(const DesktopClient::NativeWindow& value) noexcept;
};

} // namespace haylen::platform
