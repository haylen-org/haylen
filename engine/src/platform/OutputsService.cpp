#include "platform/OutputsService.hpp"

#include <utility>

#include "platform/ContractOutputs.hpp"

namespace haylen::platform {

OutputsService::OutputsService(Functions value) : functions(std::move(value)) {}

// The refusal and the report stay valid until the next call, as the contract describes.
std::string_view OutputsService::open(std::uint32_t number, std::string_view display, const OutputsClient::Options& options) {
    refusal = functions.open(number, display, ContractOutputs::read(options));
    return refusal;
}

void OutputsService::close(std::uint32_t number) noexcept {
    functions.close(number);
}

OutputsClient::Report OutputsService::getReport(std::uint32_t number) noexcept {
    report = functions.report(number);
    return ContractOutputs::write(report);
}

GpuSurface OutputsService::prepareSurface(std::uint32_t number, const GpuSurface& native) {
    if (!functions.prepare) {
        return native;
    }

    const gpu::Surface prepared = functions.prepare(number, ContractOutputs::read(native));
    return ContractOutputs::write(prepared);
}

void OutputsService::releaseSurface(std::uint32_t number) noexcept {
    if (functions.release) {
        functions.release(number);
    }
}

void OutputsService::setExternalDisplays(bool value) noexcept {
    if (functions.externalDisplays) {
        functions.externalDisplays(value);
    }
}

} // namespace haylen::platform
