#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/DeviceScreenProvider.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::platform {

// Provides `haylen.platform.DeviceScreen` for a platform of the engine from the functions that read and change what its screen holds around the app. It keeps the cutouts it read until the next call, which the contract lets the caller borrow.
class DeviceScreenService final : public DeviceScreenProvider {
  public:
    struct Functions {
        std::function<math::Insets()> safeArea;
        std::function<Orientation()> orientation;
        std::function<void(Orientation value, std::function<void(SystemAnswer answer)> callback)> lockOrientation;
        std::function<void(Window::StatusBar value)> statusBar;
        std::function<float()> statusBarHeight;
        std::function<void(bool visible)> navigationBar;
        std::function<void(Window::SystemGestures value)> systemGestures;
        std::function<std::optional<Fold>()> fold;
        std::function<void(std::vector<math::Rect2D>& cutouts)> cutouts;
        std::function<bool()> round;
        std::function<Ambient()> ambient;
    };

    explicit DeviceScreenService(Functions value);

    [[nodiscard]] EdgeInsets getSafeAreaInsets() noexcept override;
    [[nodiscard]] DeviceScreenClient::Orientation getOrientation() noexcept override;
    void lockOrientation(DeviceScreenClient::Orientation orientation, HaylenCallback answer) override;
    void setStatusBar(DeviceScreenClient::StatusBar value) noexcept override;
    [[nodiscard]] float getStatusBarHeight() noexcept override;
    void setNavigationBarVisible(bool value) noexcept override;
    void setSystemGestures(DeviceScreenClient::SystemGestures value) noexcept override;
    [[nodiscard]] DeviceScreenClient::Fold getFold() noexcept override;
    [[nodiscard]] DeviceScreenClient::Cutouts getCutouts() noexcept override;
    [[nodiscard]] bool isRound() noexcept override;
    [[nodiscard]] DeviceScreenClient::Ambient getAmbient() noexcept override;

  private:
    Functions functions;
    std::vector<math::Rect2D> cutouts;
    std::vector<HaylenRect> areas;
};

} // namespace haylen::platform
