#pragma once

#include <functional>
#include <string>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemDisplaysProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.SystemDisplays` for a platform of the engine from the functions that read its displays and the frame of its window. It keeps what it read until the next call, which the contract lets the caller borrow.
class SystemDisplaysService final : public SystemDisplaysProvider {
  public:
    using List = std::function<std::vector<Display>()>;
    using WindowDisplay = std::function<std::string()>;
    using Unlisted = std::function<bool()>;
    using Request = std::function<void(std::function<void(SystemAnswer answer)> callback)>;
    using WindowFrame = std::function<math::Rect2D()>;

    // A platform that lists every display of the device, which has nothing to ask for when the app wants every screen.
    SystemDisplaysService(List list, WindowDisplay windowDisplay, WindowFrame windowFrame);

    // A platform that leaves displays out of its list until the person lets the app see every screen, as a browser does.
    SystemDisplaysService(List list, WindowDisplay windowDisplay, Unlisted unlisted, Request request, WindowFrame windowFrame);

    [[nodiscard]] SystemDisplaysClient::List getDisplays() override;
    [[nodiscard]] std::string_view getWindowDisplayId() override;
    [[nodiscard]] bool hasUnlistedDisplays() noexcept override;
    void requestEveryScreen(HaylenCallback answer) override;
    [[nodiscard]] math::Rect2D getWindowFrame() override;

  private:
    // A platform that lists every display leaves none out, and grants a request for every screen at once.
    [[nodiscard]] static bool leavesDisplaysOut() noexcept;
    static void grantEveryScreen(const std::function<void(SystemAnswer answer)>& callback);

    List listDisplays;
    WindowDisplay readWindowDisplay;
    Unlisted readUnlisted;
    Request requestEvery;
    WindowFrame readWindowFrame;
    std::vector<Display> displays;
    std::vector<HaylenPlatformSystemDisplaysMode> modes;
    std::vector<HaylenPlatformSystemDisplaysDisplay> described;
    std::string windowDisplayId;
};

} // namespace haylen::platform
