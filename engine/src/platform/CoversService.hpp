#pragma once

#include <memory>
#include <mutex>
#include <vector>

#include "haylen/platform/CoverProvider.hpp"
#include "haylen/platform/CoversProvider.hpp"
#include "platform/NativeOverlays.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Covers`, which counts the covers of plugins with the covers of the native views of the process, so the app stays covered while any of them lasts. Every method is thread-safe.
class CoversService final : public CoversProvider {
  public:
    explicit CoversService(NativeOverlays& overlays) noexcept : nativeOverlays(overlays) {}

    [[nodiscard]] CoverClient cover() noexcept override;

  private:
    class Cover final : public CoverProvider {
      public:
        explicit Cover(CoversService& owner) noexcept : service(owner) {}

        void release() noexcept override;

      private:
        CoversService& service;
    };

    // Uncovers the app once for the cover and lets the cover go, which ends the call of its `release`.
    void end(const Cover& cover) noexcept;

    NativeOverlays& nativeOverlays;
    std::mutex mutex;
    std::vector<std::unique_ptr<Cover>> covers;
};

} // namespace haylen::platform
