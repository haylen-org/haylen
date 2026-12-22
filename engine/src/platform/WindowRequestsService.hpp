#pragma once

#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/platform/WindowRequestsProvider.hpp"

namespace haylen::core {
class LifetimesService;
} // namespace haylen::core

namespace haylen::platform {

class Window;

// The provider of `haylen.platform.WindowRequests`, which the platform plugin owns: it adds each request of a plugin of any language to the requests of the window of the app, ends it with its owner or its removal, and ends every request that lasts when the app stops, since the window outlives the app.
class WindowRequestsService final : public WindowRequestsProvider {
  public:
    void start(Window& target, core::LifetimesService& owners) noexcept;
    void stop() noexcept;

    [[nodiscard]] HaylenHandle addFullscreen(const WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) override;
    [[nodiscard]] HaylenHandle addMouseMode(const WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) override;
    [[nodiscard]] HaylenHandle addCursor(const WindowRequestsClient::CursorRequest& request) override;
    [[nodiscard]] HaylenHandle addOrientationLock(const WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) override;
    [[nodiscard]] HaylenHandle addStatusBar(const WindowRequestsClient::StatusBarRequest& request) override;
    [[nodiscard]] HaylenHandle addKeepScreenOn(const WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) override;
    [[nodiscard]] HaylenHandle addFrameRate(const WindowRequestsClient::FrameRateRequest& request) override;
    void remove(HaylenHandle request) override;

  private:
    // A request of the window with the connection to the end of its owner.
    struct Entry {
        HaylenHandle handle = 0;
        core::Connection request;
        core::Connection owner;
    };

    // Returns the window of the app, and throws `ContractError` with `HAYLEN_RESULT_STALE` once the app stopped.
    [[nodiscard]] Window& requireWindow() const;

    // Adds the entry of a request that ends with its owner, and returns its handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended.
    [[nodiscard]] HaylenHandle open(HaylenOwner owner);

    // Gives the entry of the handle the request of the window, or ends the request when its entry ended while the window added it.
    void attach(HaylenHandle handle, core::Connection request) noexcept;

    // Ends the request of the window and drops its entry, and does nothing for an entry that ended already.
    void end(HaylenHandle handle) noexcept;

    Window* window = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    std::vector<Entry> entries;
    HaylenHandle next = 1;
};

} // namespace haylen::platform
