#pragma once

#include <memory>

#include "haylen/port/Host.hpp"

namespace haylen::platform {

class TestPortRuntime;

// The GPU device of the test port, which the runtime makes.
class TestPortHost final : public port::Host {
  public:
    explicit TestPortHost(TestPortRuntime& owner) noexcept : runtime(owner) {}

    [[nodiscard]] bool prepareGpuDevice() override;
    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;

  private:
    TestPortRuntime& runtime;
};

} // namespace haylen::platform
