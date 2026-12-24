#include "gpu/LentDeviceOptions.hpp"

namespace haylen::gpu {

LentDeviceOptions::LentDeviceOptions(const DeviceOptions& value, bool offscreen) {
    if (value.pipelineCache) {
        const std::u8string folder = value.pipelineCache->folder.u8string();
        pipelineFolder.assign(folder.begin(), folder.end());
        pipelineBuild = value.pipelineCache->build;
    }

    for (const std::shared_ptr<const DeviceRequest>& request : value.requests) {
        LentDeviceRequester& requester = *requesters.emplace_back(std::make_unique<LentDeviceRequester>(request));
        named.push_back(DeviceFactoryClient::NamedRequester::toC({.owner = request->owner, .requester = requester.getClient()}));
    }

    options = {
        .offscreen = offscreen,
        .validation = value.validation,
        .adapter = value.adapter,
        .extendedRange = value.extendedRange,
        .displayP3 = value.displayP3,
        .xrCompatible = value.xrCompatible,
        .pipelineFolder = pipelineFolder,
        .pipelineBuild = pipelineBuild,
        .requesters = named,
    };
}

} // namespace haylen::gpu
