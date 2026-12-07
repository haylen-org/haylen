#pragma once

#include "haylen/core/ProcessProvider.hpp"

namespace haylen::core {

class Kernel;

// The provider of `haylen.core.Process`, which hands the requests of plugins to the kernel of the process.
class ProcessService final : public ProcessProvider {
  public:
    explicit ProcessService(Kernel& owner) noexcept : kernel(owner) {}

    void exit(std::int32_t status, std::string_view reason) override;

  private:
    Kernel& kernel;
};

} // namespace haylen::core
