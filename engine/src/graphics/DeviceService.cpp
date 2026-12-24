#include "graphics/DeviceService.hpp"

#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

// The surfaces that plugins added and the images that they made end with the lost device, so plugins add and make them again.
void DeviceService::start(Device& device, FrameComposer& composer, const core::Lifetime& owner) {
    current.emplace(device, composer);
    preparations.emplace(device.getPreparations());
    pipelines.emplace(device.getPipelineQueue());
    device.follow({.restored = [this](gpu::Device&) { current->forgetObjects(); }}, owner);
}

void DeviceService::stop() {
    current->removeSurfaces();
    current.reset();
    preparations.reset();
    pipelines.reset();
}

gpu::Api DeviceService::getApi() noexcept {
    return current->getApi();
}

gpu::Language DeviceService::getLanguage() noexcept {
    return current->getLanguage();
}

gpu::DeviceCapabilities DeviceService::getCapabilities() noexcept {
    return current->getCapabilities();
}

gpu::CaptureTool DeviceService::getCaptureTool() {
    const gpu::GraphicsDeviceClient::CaptureSupport support = current->getCaptureSupport();
    if (support.tool == gpu::CaptureTool::None) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(support.missing));
    }

    return support.tool;
}

gpu::GraphicsDeviceClient DeviceService::getGraphicsDevice() {
    return current->getClient();
}

gpu::GraphicsQueueClient DeviceService::getPreparationQueue() {
    return preparations->getClient();
}

gpu::GraphicsQueueClient DeviceService::getPipelineQueue() {
    return pipelines->getClient();
}

} // namespace haylen::graphics
