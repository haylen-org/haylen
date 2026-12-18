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

  private:
    AndroidRuntime& runtime;
};

} // namespace haylen::platform
