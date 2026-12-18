#pragma once

#include <memory>

#include "platform/NativeHost.hpp"

namespace haylen::platform::worker {

class Runtime;

// The host of the Worker mode of the web, whose window the `OffscreenCanvas` of the worker is, which `worker::WindowService` hands the engine, while the page owns everything of the document and hears what the player does with its apps.
class Host final : public platform::NativeHost {
  public:
    explicit Host(Runtime& owner) noexcept : runtime(owner) {}

    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;
    [[nodiscard]] bool prepareGpuDevice() override;
    void appStarted(core::Engine& engine, bool playing) override;
    void appStartFailed(const core::Json& report) override;
    void appStopped(bool playing) override;
    void frameFinished(core::Engine& engine) override;
    void developmentEnabled(DevelopmentSession& session) override;

  private:
    Runtime& runtime;
};

} // namespace haylen::platform::worker
