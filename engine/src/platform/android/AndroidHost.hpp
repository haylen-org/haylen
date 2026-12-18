#pragma once

#include <memory>

#include "platform/NativeHost.hpp"

namespace haylen::platform {

class AndroidRuntime;

// The host of Android apps, whose window, the surface of the `GameActivity` that `AndroidRuntime` runs, `AndroidWindowService` hands the engine.
class AndroidHost final : public NativeHost {
  public:
    explicit AndroidHost(AndroidRuntime& activityRuntime) noexcept : runtime(activityRuntime) {}

    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;
    [[nodiscard]] bool prepareGpuDevice() override;
    [[nodiscard]] audio::Mixer::Setup getAudioSetup() const override;
    [[nodiscard]] math::Insets getReservedInsets() const override;
    void appStarted(core::Engine&, bool playing) override;
    void appStopping() override;
    void framePlayed(core::Engine& engine) override;
    void preparePostedEvent(Event& event) const override;

  private:
    void reportBack(bool captured);

    // Whether the activity last heard that the app takes the back button. Each activity creates its own host and starts with its back callback enabled, and every app that starts holds back until its first frame.
    bool backReported = true;
    AndroidRuntime& runtime;
};

} // namespace haylen::platform
