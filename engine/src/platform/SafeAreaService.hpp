#pragma once

#include <cstdint>
#include <functional>

#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.SafeArea` for an engine from the function that reads its safe area, and publishes `SafeAreaChanged` once for every change that a frame finds.
class SafeAreaService final : public SafeAreaProvider {
  public:
    explicit SafeAreaService(std::function<math::Insets()> value);

    // Registers the type of the event and takes the safe area that the app starts with, which no event announces.
    void start(const core::TypesClient& types, core::EventsClient value);

    // Publishes the safe area when it differs from the one that the app heard last.
    void publish();

    [[nodiscard]] EdgeInsets getInsets() noexcept override;

  private:
    std::function<math::Insets()> read;
    core::EventsClient events;
    std::uint32_t changedType = 0;
    math::Insets published;
};

} // namespace haylen::platform
