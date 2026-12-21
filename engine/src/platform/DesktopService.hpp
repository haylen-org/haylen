#pragma once

#include <functional>
#include <span>

#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/DesktopProvider.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "haylen/platform/native/HaylenNative.h"

namespace haylen::platform {

// Provides `haylen.platform.Desktop` for a platform of the engine from the functions that place, style and follow its window among the other windows of its desktop.
class DesktopService final : public DesktopProvider {
  public:
    struct Functions {
        std::function<void(const WindowStyle& value)> style;
        std::function<void(const math::Color& value)> background;
        std::function<void(const math::Rect2D& value)> frame;
        std::function<void(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions)> passthrough;
        std::function<void()> drag;
        std::function<DesktopClient::Limits()> limits;
        std::function<void()> watch;
        std::function<void()> update;
        std::function<HaylenNativeWindow()> nativeWindow;
    };

    explicit DesktopService(Functions value);

    void setWindowStyle(const DesktopClient::Style& style) override;
    void setWindowBackground(math::Color color) noexcept override;
    void setWindowFrame(math::Rect2D frame) override;
    void setMousePassthrough(DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) override;
    void startWindowDrag() override;
    [[nodiscard]] DesktopClient::Limits getWindowLimits() noexcept override;
    void watchWindow() noexcept override;
    void updateWindow() noexcept override;
    [[nodiscard]] DesktopClient::NativeWindow getNativeWindow() noexcept override;

  private:
    Functions functions;
};

} // namespace haylen::platform
