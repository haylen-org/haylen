#pragma once

#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/Pen.hpp"

namespace haylen::platform {

// Turns what a pen reports into the struct of the plugin contract and back.
class ContractPen final {
  public:
    ContractPen() = delete;

    [[nodiscard]] static EventQueueClient::Pen write(const Pen& pen) noexcept {
        return {.pressure = pen.pressure, .tilt = pen.tilt, .rotation = pen.rotation, .next = nullptr};
    }

    [[nodiscard]] static Pen read(const EventQueueClient::Pen& pen) noexcept {
        return {.pressure = pen.pressure, .tilt = pen.tilt, .rotation = pen.rotation};
    }
};

} // namespace haylen::platform
