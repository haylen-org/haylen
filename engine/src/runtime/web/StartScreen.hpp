#pragma once

#include <cstdint>

#include "haylen/platform/StartScreenProvider.hpp"

namespace haylen::platform::web {

// The splash of the page, whose bar goes on with the content that the app needs before it starts, on a page that follows `Module.haylen.onLoadProgress` until its splash ends.
class StartScreen final : public StartScreenProvider {
  public:
    [[nodiscard]] bool showProgress(std::uint64_t receivedBytes, std::uint64_t totalBytes) noexcept override;
};

} // namespace haylen::platform::web
