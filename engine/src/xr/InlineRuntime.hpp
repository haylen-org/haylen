#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "xr/InlineSession.hpp"

namespace haylen::xr {

// The runtime `inline` of every platform, which the XR plugin adds first, so every other runtime comes before it. Its sessions draw one view inside the window of the app, with the viewer at the origin of the spaces `viewer` and `local`, and it has no immersive mode, which a runtime of the platform or of a plugin brings.
class InlineRuntime final : public RuntimeProvider {
  public:
    static constexpr std::string_view kName = "inline";

    explicit InlineRuntime(core::Engine& owner) : engine(owner) {}

    [[nodiscard]] std::string_view getName() noexcept override;
    void getSupport(RuntimeClient::Mode mode, HaylenCallback done) override;
    [[nodiscard]] SessionClient open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient tracking) override;

    // Moves every session to the state of the app and its clock by the seconds of the frame, once in every frame before the sessions begin it.
    void update(float delta);

    // Destroys a session once the engine released it.
    void forget(const InlineSession& session) noexcept;

  private:
    core::Engine& engine;
    std::vector<std::unique_ptr<InlineSession>> sessions;
};

} // namespace haylen::xr
