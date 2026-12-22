#pragma once

#include <functional>

#include "haylen/platform/NativeHandlesProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.NativeHandles` for a platform of the engine from the function that reads the handles of the window that the app shows, on the frame thread.
class NativeHandlesService final : public NativeHandlesProvider {
  public:
    explicit NativeHandlesService(std::function<NativeHandlesClient::Handles()> value) noexcept;

    [[nodiscard]] NativeHandlesClient::Handles get() noexcept override;

  private:
    std::function<NativeHandlesClient::Handles()> read;
};

} // namespace haylen::platform
