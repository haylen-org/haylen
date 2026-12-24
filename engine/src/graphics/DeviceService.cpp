#include "graphics/DeviceService.hpp"

#include "gpu/DescriptionWriter.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

void DeviceService::start(Device& value) noexcept {
    device = &value;
}

void DeviceService::stop() noexcept {
    device = nullptr;
}

gpu::Device& DeviceService::getGpu() const noexcept {
    return device->getGpu();
}

gpu::Api DeviceService::getApi() noexcept {
    return getGpu().getApi();
}

gpu::Language DeviceService::getLanguage() noexcept {
    return getGpu().getLanguage();
}

gpu::DeviceClient::Capabilities DeviceService::getCapabilities() noexcept {
    const gpu::Device::Capabilities& capabilities = getGpu().getCapabilities();
    gpu::DeviceClient::Capabilities written = gpu::DescriptionWriter::write(capabilities);
    written.frameFormats = Device::getFrameFormats(capabilities);
    return written;
}

gpu::CaptureTool DeviceService::getCaptureTool() {
    const gpu::Device::CaptureSupport support = getGpu().getCaptureSupport();
    if (support.tool == gpu::CaptureTool::None) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, support.missing);
    }

    return support.tool;
}

} // namespace haylen::graphics
