#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "xr/SimulatorSession.hpp"

namespace haylen::xr {

// The runtime `simulator`, which the XR plugin adds in development, after the runtime `inline` and before the runtime of the platform, so a headset that the platform reaches serves first. It runs `immersiveVr` sessions in the window, whose head and controllers the keyboard and the mouse drive, so an app of XR runs without a headset.
class SimulatorRuntime final : public RuntimeProvider {
  public:
    static constexpr std::string_view kName = "simulator";

    explicit SimulatorRuntime(core::Engine& owner) : engine(owner) {}

    [[nodiscard]] std::string_view getName() noexcept override;
    void getSupport(RuntimeClient::Mode mode, HaylenCallback done) override;
    [[nodiscard]] SessionClient open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient tracking) override;

    // Moves every session once in every frame before the sessions begin it.
    void update(float delta);

    // Destroys a session once the engine released it.
    void forget(const SimulatorSession& session) noexcept;

  private:
    core::Engine& engine;
    std::vector<std::unique_ptr<SimulatorSession>> sessions;
};

} // namespace haylen::xr
