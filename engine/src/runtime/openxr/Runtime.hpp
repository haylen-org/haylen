#pragma once

#include <openxr/openxr.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/openxr/Binding.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/SystemRuntimeProvider.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/openxr/Instance.hpp"
#include "runtime/openxr/Session.hpp"

namespace haylen::platform::openxr {

// The runtime `openXr` of Windows, Linux and Android, which the platform provides as `haylen.xr.SystemRuntime` and which shows the immersive sessions of an app in the headset of the active OpenXR runtime of the system. An app reaches it only with `xr.openXr` of `haylen.json`, since the instance starts the runtime of the headset. It wraps the device of every graphics API that OpenXR binds, so the device of an app that keeps the XR plugin starts with what the runtime needs of it when a headset is connected as the app starts, and the sessions then draw with that device. It hears the events of the runtime once every frame of the player finished.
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

    explicit Runtime(Instance::Platform value) : platform(std::move(value)) {}

    // Makes the runtime of the process, adds it to the capabilities and the services of the runtime plugin and wraps the device of every graphics API of the build that OpenXR binds.
    static void provide(RuntimePlugin& plugin, Instance::Platform platform);

    [[nodiscard]] std::string_view getName() noexcept override {
        return "openXr";
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override;
    [[nodiscard]] haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override;

    // What the runtime needs of the device of the API before the device exists, or nothing where the app does not reach OpenXR or the runtime cannot draw with the device, whose reason the log tells.
    [[nodiscard]] std::shared_ptr<const gpu::DeviceRequest> require(gpu::Api api);

    // Keeps the graphics API of the device that started with the request of the runtime, or nothing for a device that started without them.
    void setDeviceApi(std::optional<gpu::Api> api) noexcept {
        deviceApi = api;
    }

    // Destroys the session once the engine released it.
    void forget() noexcept;

  private:
    [[nodiscard]] Instance* reach();
    [[nodiscard]] std::optional<std::string> findRefusal(haylen::xr::RuntimeClient::Mode mode);
    [[nodiscard]] static bool mixesWorld(const Instance& reached, XrSystemId headset);
    [[nodiscard]] bool startsAsPanel() const;
    [[nodiscard]] Session* findSession(XrSpatialContainerEXT container) const noexcept;
    void listen();
    static void hearPlayer(const core::EmbeddingClient::Report& report);
    void pollEvents();
    void handle(const XrEventDataBuffer& event);

    // Ends the session of a runtime that stopped, which the process reaches no more.
    void lose() noexcept;

    Instance::Platform platform;
    std::unique_ptr<Instance> instance;
    bool attempted = false;
    std::string failure;
    std::optional<XrSystemId> system;
    std::map<gpu::Api, std::unique_ptr<gpu::openxr::Binding>> bindings;
    std::optional<gpu::Api> deviceApi;
    std::string deviceFailure;
    std::unique_ptr<Session> session;
    bool listening = false;
    bool lost = false;
    core::LifetimeSource devices;
};

} // namespace haylen::platform::openxr
