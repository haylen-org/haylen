#include "platform/DeviceScreenService.hpp"

#include <memory>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "platform/ContractScreen.hpp"

namespace haylen::platform {

DeviceScreenService::DeviceScreenService(Functions value) : functions(std::move(value)) {}

EdgeInsets DeviceScreenService::getSafeAreaInsets() noexcept {
    return ContractScreen::write(functions.safeArea());
}

DeviceScreenClient::Orientation DeviceScreenService::getOrientation() noexcept {
    return ContractScreen::write(functions.orientation());
}

// The answer releases the callback of the contract once it ran.
void DeviceScreenService::lockOrientation(DeviceScreenClient::Orientation orientation, HaylenCallback answer) {
    auto held = std::make_shared<core::ContractCallback>(answer);
    functions.lockOrientation(ContractScreen::read(orientation), [held](SystemAnswer value) { ContractAnswers::send(*held, value); });
}

void DeviceScreenService::setStatusBar(DeviceScreenClient::StatusBar value) noexcept {
    functions.statusBar(ContractScreen::read(value));
}

float DeviceScreenService::getStatusBarHeight() noexcept {
    return functions.statusBarHeight();
}

void DeviceScreenService::setNavigationBarVisible(bool value) noexcept {
    functions.navigationBar(value);
}

void DeviceScreenService::setSystemGestures(DeviceScreenClient::SystemGestures value) noexcept {
    functions.systemGestures(ContractScreen::read(value));
}

DeviceScreenClient::Fold DeviceScreenService::getFold() noexcept {
    return ContractScreen::write(functions.fold());
}

DeviceScreenClient::Cutouts DeviceScreenService::getCutouts() noexcept {
    cutouts.clear();
    functions.cutouts(cutouts);
    areas.clear();
    for (const math::Rect2D& cutout : cutouts) {
        areas.push_back(core::ContractValues::toC(cutout));
    }

    return {.areas = areas};
}

bool DeviceScreenService::isRound() noexcept {
    return functions.round();
}

DeviceScreenClient::Ambient DeviceScreenService::getAmbient() noexcept {
    return ContractScreen::write(functions.ambient());
}

} // namespace haylen::platform
