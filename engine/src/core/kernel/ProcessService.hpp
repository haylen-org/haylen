#pragma once

#include "haylen/core/ProcessProvider.hpp"

namespace haylen::core {

class Kernel;
class LifetimesService;

// The provider of `haylen.core.Process`, which hands the requests of plugins to the kernel of the process.
class ProcessService final : public ProcessProvider {
  public:
    ProcessService(Kernel& owner, const LifetimesService& owners) noexcept : kernel(owner), lifetimes(owners) {}

    void exit(std::int32_t status, std::string_view reason) override;
    void holdEngine(std::string_view reason, HaylenOwner owner) override;

  private:
    Kernel& kernel;
    const LifetimesService& lifetimes;
};

} // namespace haylen::core
