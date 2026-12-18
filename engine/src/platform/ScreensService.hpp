#pragma once

#include <cstdint>
#include <functional>

#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/ScreensProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Screens` for a platform of the engine through the functions that open and dismiss the screens of its native parts of plugins, which take the request in the form of the bridge.
class ScreensService final : public ScreensProvider {
  public:
    using Open = std::function<void(const ScreenRequest& request)>;
    using Cancel = std::function<void(std::uint64_t id)>;

    ScreensService(Open open, Cancel cancel);

    void open(const ScreensClient::Request& request) override;
    void cancel(std::uint64_t id) override;

    // The request of the contract as the request of the bridge, whose parameters and state are JSON.
    [[nodiscard]] static ScreenRequest fromContract(const ScreensClient::Request& request);

  private:
    Open openScreen;
    Cancel cancelScreen;
};

} // namespace haylen::platform
