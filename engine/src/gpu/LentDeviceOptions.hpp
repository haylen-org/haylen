#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gpu/LentDeviceRequester.hpp"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/DeviceOptions.hpp"

namespace haylen::gpu {

// How a device starts as a factory of a plugin receives it, with the requesters and the texts that last for its call.
class LentDeviceOptions final {
  public:
    LentDeviceOptions(const DeviceOptions& value, bool offscreen);
    LentDeviceOptions(const LentDeviceOptions&) = delete;
    LentDeviceOptions& operator=(const LentDeviceOptions&) = delete;

    [[nodiscard]] const DeviceFactoryClient::Options& get() const noexcept {
        return options;
    }

  private:
    std::string pipelineFolder;
    std::string pipelineBuild;
    std::vector<std::unique_ptr<LentDeviceRequester>> requesters;
    std::vector<HaylenGpuDeviceFactoryNamedRequester> named;
    DeviceFactoryClient::Options options{};
};

} // namespace haylen::gpu
