#include "support/TestDevice.hpp"

#include <stdexcept>

#include "haylen/platform/TextInput.hpp"
#include "runtime/Process.hpp"

namespace haylen::test {

gpu::NullDevice& TestDevice::getGpu() const {
    if (gpu == nullptr) {
        throw std::logic_error("The app of the headless device draws through no null device, either before it started or through the device of a test.");
    }

    return *gpu;
}

void TestDevice::provideNativeParts(platform::RuntimePlugin& runtime) {
    switch (nativeParts) {
    case NativeParts::Recorded:
        runtime.provide(borrow(recordedCalls));
        runtime.provide(borrow(recordedScreens));
        break;
    case NativeParts::None:
        Device::provideNativeParts(runtime);
        break;
    case NativeParts::Unavailable:
        break;
    }
}

void TestDevice::recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    platformCalls.push_back({.id = id, .method = std::string(method), .paramsJson = std::string(paramsJson), .buffers = {buffers.begin(), buffers.end()}, .views = {views.begin(), views.end()}});
}

void TestDevice::answerHeldMouseMode(platform::SystemAnswer value) {
    std::exchange(heldMouseModeAnswer, {})(std::move(value));
}

void TestDevice::setTheme(platform::Theme value) {
    platform::Process::getCurrent().getSystemState().reportTheme(value);
}

void TestDevice::setBattery(const platform::Battery& value) {
    platform::Process::getCurrent().getSystemState().reportBattery(value);
}

void TestDevice::setPowerSaving(std::optional<bool> value) {
    platform::Process::getCurrent().getSystemState().reportPowerSaving(value);
}

void TestDevice::setThermalState(platform::ThermalState value) {
    platform::Process::getCurrent().getSystemState().reportThermalState(value);
}

void TestDevice::setTimeZone(std::string value) {
    platform::Process::getCurrent().getSystemState().reportTimeZone(std::move(value));
}

void TestDevice::setAccessibilitySettings(const platform::AccessibilitySettings& value) {
    platform::Process::getCurrent().getSystemState().reportAccessibilitySettings(value);
}

void TestDevice::setLanguages(std::span<const std::string> value) {
    platform::Process::getCurrent().getSystemState().reportLanguages(value);
}

void TestDevice::addSystemFont(std::u32string_view codePoints, const std::filesystem::path& file, int face) {
    systemFonts.push_back({.font = {.name = file.string() + "#" + std::to_string(face), .file = file, .face = face}, .codePoints = {codePoints.begin(), codePoints.end()}});
}

bool TestDevice::isKeyboardVisible() const noexcept {
    return platformInput.isEditing() && platformInput.getPublished().back().id == platform::TextInput::kKeyboardField;
}

} // namespace haylen::test
