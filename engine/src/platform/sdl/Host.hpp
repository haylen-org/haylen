#pragma once

#include <memory>

#include "platform/NativeHost.hpp"

namespace haylen::platform::sdl {

class Runtime;

// The host of the platforms that SDL runs, whose frames the GPU device of the graphics API that the runtime chose draws, while `sdl::WindowService` hands the engine the window that SDL opens.
class Host final : public platform::NativeHost {
  public:
    explicit Host(Runtime& owner) noexcept : runtime(owner) {}

    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;
    [[nodiscard]] bool prepareGpuDevice() override;
    [[nodiscard]] audio::Mixer::Setup getAudioSetup() const override;
    void appStarted(core::Engine& engine, bool playing) override;
    void appStartFailed(const core::Json& report) override;
    void appStopping() override;
    void appStopped(bool playing) override;
    void frameFinished(core::Engine& engine) override;
    void developmentEnabled(DevelopmentSession& session) override;
    [[nodiscard]] bool keepsWindowAfterFailure() const noexcept override;
    [[nodiscard]] bool overlaysEveryPackage() const noexcept override;
    [[nodiscard]] bool canHaltFrames() const noexcept override;

  private:
    Runtime& runtime;
};

} // namespace haylen::platform::sdl
