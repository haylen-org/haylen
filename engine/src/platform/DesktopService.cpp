#include "platform/DesktopService.hpp"

#include <utility>
#include <vector>

#include "platform/ContractDesktop.hpp"

namespace haylen::platform {

DesktopService::DesktopService(Functions value) : functions(std::move(value)) {}

void DesktopService::setWindowStyle(const DesktopClient::Style& style) {
    functions.style(ContractDesktop::read(style));
}

void DesktopService::setWindowBackground(math::Color color) noexcept {
    functions.background(color);
}

void DesktopService::setWindowFrame(math::Rect2D frame) {
    functions.frame(frame);
}

void DesktopService::setMousePassthrough(DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) {
    const std::vector<math::Polygon2D::Outline> outlines = ContractDesktop::read(regions);
    functions.passthrough(ContractDesktop::read(mode), outlines);
}

void DesktopService::startWindowDrag() {
    functions.drag();
}

// A window system without limits of its own gives the window every option of the app.
DesktopClient::Limits DesktopService::getWindowLimits() noexcept {
    if (!functions.limits) {
        return {};
    }

    return functions.limits();
}

void DesktopService::watchWindow() noexcept {
    functions.watch();
}

void DesktopService::updateWindow() noexcept {
    functions.update();
}

DesktopClient::NativeWindow DesktopService::getNativeWindow() noexcept {
    return ContractDesktop::write(functions.nativeWindow());
}

} // namespace haylen::platform
