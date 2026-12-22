#include "graphics/PresenterService.hpp"

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

PresenterClient::Needs PresenterService::getNeeds() noexcept {
    return {};
}

void PresenterService::mark(PresenterClient::FrameMarker, std::uint64_t) noexcept {}

void PresenterService::beforeInputSample(std::uint64_t) {
    composer.getDevice().getGpu().waitForDisplay();
}

void PresenterService::present(const PresenterClient::Frame& frame) {
    composer.presentFrame(frame);
}

void PresenterService::presentImage(std::uint64_t image, std::int32_t surface) {
    composer.presentImage(image, surface);
}

} // namespace haylen::graphics
