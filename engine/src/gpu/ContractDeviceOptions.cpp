#include "gpu/ContractDeviceOptions.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "gpu/ContractDeviceRequester.hpp"
#include "gpu/LentDeviceRequester.hpp"
#include "haylen/core/ContractEnums.hpp"

namespace haylen::gpu {

DeviceOptions ContractDeviceOptions::read(const DeviceFactoryClient::Options& options, Api api) {
    DeviceOptions read{
        .validation = options.validation,
        .adapter = core::ContractEnums::check(options.adapter, "adapter"),
        .extendedRange = options.extendedRange,
        .displayP3 = options.displayP3,
        .xrCompatible = options.xrCompatible,
    };
    if (!options.pipelineFolder.empty()) {
        read.pipelineCache = PipelineFile::Location{.folder = std::filesystem::path(std::u8string(options.pipelineFolder.begin(), options.pipelineFolder.end())), .build = std::string(options.pipelineBuild)};
    }

    for (const HaylenGpuDeviceFactoryNamedRequester& requester : options.requesters) {
        addRequest(read, DeviceFactoryClient::NamedRequester::fromC(requester), api);
    }

    return read;
}

void ContractDeviceOptions::addRequest(DeviceOptions& options, const DeviceFactoryClient::NamedRequester& requester, Api api) {
    if (std::shared_ptr<const DeviceRequest> lent = LentDeviceRequester::find(requester.requester)) {
        options.requests.push_back(std::move(lent));
        return;
    }

    std::optional<DeviceRequest> request = ContractDeviceRequester::ask(requester.requester, api, std::string(requester.owner));
    if (!request) {
        return;
    }

    // clang-format off
    request->onDeclined = [client = requester.requester, api](const std::string& reason) {
        client.answer(api, DeviceRequesterClient::Outcome::Declined, reason);
    };
    // clang-format on
    options.requests.push_back(std::make_shared<const DeviceRequest>(std::move(*request)));
}

} // namespace haylen::gpu
