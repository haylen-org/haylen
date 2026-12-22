#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_VISION
#import <CompositorServices/CompositorServices.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/SystemRuntimeProvider.hpp"
#include "runtime/apple/xr/Session.hpp"

namespace haylen::platform::apple::xr {

// The runtime `compositorServices` of visionOS, which the platform provides as `haylen.xr.SystemRuntime` and which shows the immersive sessions of an app in an immersive space of the system. The windowed app opens the space as a SwiftUI scene through the Swift class `HaylenImmersiveSpace`, which the tooling adds to the app for the kinds of sessions that `xr.modes` of `haylen.json` names, with full immersion for `immersiveVr` and mixed with the room for `immersiveAr`, and which needs visionOS 26. The compositor layer of the space draws with the Metal device of the app, and while the window of the app is hidden the frames go on at the refreshes that the system paces for the space.
class API_AVAILABLE(visionos(26.0)) Runtime final : public haylen::xr::RuntimeProvider {
  public:
    // The provider of `haylen.xr.SystemRuntime`, which hands the engine the runtime.
    class System final : public haylen::xr::SystemRuntimeProvider {
      public:
        explicit System(std::shared_ptr<Runtime> value) : runtime(std::move(value)) {}

        [[nodiscard]] haylen::xr::RuntimeClient getRuntime() noexcept override {
            return runtime->getClient();
        }

      private:
        std::shared_ptr<Runtime> runtime;
    };

    [[nodiscard]] std::string_view getName() noexcept override {
        return "compositorServices";
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override;
    [[nodiscard]] haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override;

    // The layer renderer of the space that opened for the session, from the compositor layer of the space.
    void attach(cp_layer_renderer_t renderer);

    // A pinch or a touch of the person in the space.
    void receive(const Session::SpatialEvent& event);

    // Keeps the frames of the app running while the space shows and the window is hidden.
    void setShown(bool shown);

    // Asks the system to close the space of the session.
    void closeSpace();

    // Destroys the session once the engine released it, and closes its space if it still shows.
    void forget() noexcept;

  private:
    // The identifiers of the scenes of `HaylenImmersiveSpace`, one for each kind of immersive session.
    static constexpr std::string_view kVrSpace = "haylen.immersiveVr";
    static constexpr std::string_view kArSpace = "haylen.immersiveAr";

    [[nodiscard]] static std::optional<std::string> findRefusal(haylen::xr::RuntimeClient::Mode mode);
    [[nodiscard]] static bool declares(haylen::xr::RuntimeClient::Mode mode);
    void openSpace(haylen::xr::RuntimeClient::Mode mode);
    void listen();
    static void hearPlayer(const core::EmbeddingClient::Report& report);

    std::unique_ptr<Session> session;
    bool shown = false;
    bool listening = false;
};

} // namespace haylen::platform::apple::xr
#endif
