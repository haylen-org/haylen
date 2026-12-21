#pragma once

#include <atomic>
#include <cstdint>
#include <optional>

#include "haylen/platform/Event.hpp"

namespace haylen::platform {

// Takes the memory warnings that platform code raises from any thread, which the runtime hands to the engine as a low memory event on its next frame, with the highest level raised since the frame before.
class MemoryWarning final {
  public:
    void raise(Event::MemoryLevel level) noexcept;
    [[nodiscard]] std::optional<Event::MemoryLevel> take() noexcept;

  private:
    static constexpr std::uint8_t kNone = 0;

    // The level raised last plus one, or `kNone`.
    std::atomic<std::uint8_t> raised = kNone;
};

} // namespace haylen::platform
