#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/GpuApi.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/SystemRuntimeProvider.hpp"
#include "runtime/web/xr/Session.hpp"

namespace haylen::platform::web::xr {

// The runtime `webXr` of the page, which the web platform provides as `haylen.xr.SystemRuntime`. The `HaylenPageXr` of `platform/web/haylen-page.js` asks `navigator.xr`, opens the immersive sessions inside the activation that a click, a tap or a key of the person gives the page, binds them to the WebGL2 context of the canvas, or to the WebGPU device of the app through the binding of WebXR and WebGPU where the browser has it, and plays the frames of the engine from the animation frames of the session, whose views the sessions read in the frame. The Worker mode has no WebXR, since browsers offer it only to pages, so the runtime of a worker answers `unsupported` with the reason.
class Runtime final : public haylen::xr::RuntimeProvider {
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

    explicit Runtime(bool page) : onPage(page) {}

    [[nodiscard]] std::string_view getName() noexcept override {
        return "webXr";
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override;
    [[nodiscard]] haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override;

    // The page answers a question of `getSupport` and reports what happens to a session.
    void answer(std::uint64_t question, std::string_view state, std::string_view reason);
    void report(std::uint64_t session, std::string_view kind, std::string_view state, std::string_view message) const;

    // Destroys a session once the engine released it.
    void forget(std::uint64_t session) noexcept;

    // Holds the main callbacks of SDL while an immersive session plays the frames of the engine from its animation frames, whose views exist only inside them, and gives the frames back once it ends.
    static void holdFrames(bool held);

    // Plays one frame of the engine inside an animation frame of a session.
    static void playFrame();

    // The graphics API that the app draws through, whose images the sessions hand the engine.
    [[nodiscard]] static platform::GpuApi getApi();

  private:
    template <typename T> [[nodiscard]] static T readName(std::string_view name);
    [[nodiscard]] static std::string joinFeatures(std::span<const HaylenString> features);

    static constexpr std::string_view kWorkerReason = "WebXR runs only on pages, and this app runs in a worker of the page. Run the app on the page, without \"Module.haylen.hosting\", to show it in a headset.";

    bool onPage;
    std::uint64_t nextQuestion = 1;
    std::uint64_t nextSession = 1;
    std::map<std::uint64_t, core::ContractCallback> questions;
    std::map<std::uint64_t, std::unique_ptr<Session>> sessions;
};

} // namespace haylen::platform::web::xr
