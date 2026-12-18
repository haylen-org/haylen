#include "platform/headless/HeadlessDevice.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/PixelDensityCap.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/VideoDecodersClient.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/Player.hpp"
#include "platform/SystemFontReader.hpp"

namespace haylen::platform {

HeadlessDevice::HeadlessDevice(std::filesystem::path directory, math::Vec2 size) : windowSize(size), frame{0.0F, 0.0F, size.x, size.y}, userData(std::move(directory)) {}

Process::Runtime HeadlessDevice::getRuntime(std::function<std::unique_ptr<core::Application>()> createApplication, std::function<void(core::PluginSet& set)> configureProcess) {
    return {.name = "headless", .capabilities = {}, .createServices = [this] { return createServices(); }, .createApplication = std::move(createApplication), .configureProcess = std::move(configureProcess)};
}

// The device outlives every process that plays on it, so the process holds the device and its services without owning them.
port::Services HeadlessDevice::createServices() {
    gpu::Devices::add(gpu::Device::Api::Port, std::make_unique<GpuDevices>(*this), gpuOwner.getLifetime());

    port::Services services{.platform = std::shared_ptr<port::PlatformService>(std::shared_ptr<void>(), this), .provisions = {}};
    std::vector<port::Provision>& provisions = services.provisions;
    provisions.push_back(borrow(windowService));
    provisions.push_back(borrow(system));
    provisions.push_back(borrow(userData));
    provisions.push_back(borrow(systemDisplays));
    provisions.push_back(borrow(deviceScreen));
    provisions.push_back(borrow(desktop));
    provisions.push_back(borrow(backgroundAudio));
    provisions.push_back(borrow(crashReports));
    provisions.push_back(borrow(network));
    provisions.push_back(borrow(turnScreen));
    provisions.push_back(borrow(screenReader));
    provisions.push_back(borrow(fonts));
    provisions.push_back(borrow(videos));
    provisions.push_back(borrow(clipboardService));
    provisions.push_back(borrow(gamepadsService));
    provisions.push_back(borrow(textInputService));
    provisions.push_back(borrow(outputsService));
    if (nativeParts) {
        provisions.push_back(borrow(nativeCalls));
        provisions.push_back(borrow(screens));
    }

    if (audioOutput.isPresent()) {
        provisions.push_back({.service = AudioOutputClient::kName, .object = audioOutput.getObject(), .provider = nullptr});
    }

    return services;
}

void HeadlessDevice::initialize() {
    NativeWindow::install(this);
}

void HeadlessDevice::shutdown() noexcept {
    NativeWindow::install(nullptr);
}

std::shared_ptr<io::Package> HeadlessDevice::openBundledPackage() {
    if (package == nullptr) {
        throw std::runtime_error("The headless device ships no app. Name the folder or the zip file of the app to play.");
    }

    return package;
}

gpu::Surface::Size HeadlessDevice::getSurfaceSize() const noexcept {
    return PixelDensityCap::apply(static_cast<int>(windowSize.x), static_cast<int>(windowSize.y), dpiScale, maxPixelDensity);
}

math::Vec2 HeadlessDevice::getFramebufferSize() const noexcept {
    const gpu::Surface::Size size = getSurfaceSize();
    return {static_cast<float>(size.width), static_cast<float>(size.height)};
}

float HeadlessDevice::getDpiScale() const noexcept {
    return dpiScale * PixelDensityCap::getShare(getSurfaceSize());
}

void HeadlessDevice::resize(math::Vec2 size) {
    windowSize = size;
    Process::getCurrent().postEvent({.type = Event::Type::Resized});
}

gpu::NullDevice& HeadlessDevice::getGpu() const {
    if (gpu == nullptr) {
        throw std::logic_error("The app of the headless device draws through no null device, either before it started or through the device of a test.");
    }

    return *gpu;
}

void HeadlessDevice::answerHeldMouseMode(SystemAnswer value) {
    std::exchange(heldMouseModeAnswer, {})(std::move(value));
}

void HeadlessDevice::setTheme(Theme value) {
    Process::getCurrent().getSystemState().reportTheme(value);
}

void HeadlessDevice::setBattery(const Battery& value) {
    Process::getCurrent().getSystemState().reportBattery(value);
}

void HeadlessDevice::setPowerSaving(std::optional<bool> value) {
    Process::getCurrent().getSystemState().reportPowerSaving(value);
}

void HeadlessDevice::setThermalState(ThermalState value) {
    Process::getCurrent().getSystemState().reportThermalState(value);
}

void HeadlessDevice::setTimeZone(std::string value) {
    Process::getCurrent().getSystemState().reportTimeZone(std::move(value));
}

void HeadlessDevice::setAccessibilitySettings(const AccessibilitySettings& value) {
    Process::getCurrent().getSystemState().reportAccessibilitySettings(value);
}

void HeadlessDevice::setLanguages(std::span<const std::string> value) {
    Process::getCurrent().getSystemState().reportLanguages(value);
}

void HeadlessDevice::addSystemFont(std::u32string_view codePoints, const std::filesystem::path& file, int face) {
    systemFonts.push_back({.font = {.name = file.string() + "#" + std::to_string(face), .file = file, .face = face}, .codePoints = {codePoints.begin(), codePoints.end()}});
}

void HeadlessDevice::setClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback) {
    if (clipboardAnswer.state == SystemAnswer::State::Granted) {
        clipboard = value;
    }

    callback(clipboardAnswer);
}

bool HeadlessDevice::isKeyboardVisible() const noexcept {
    return platformInput.isEditing() && platformInput.getPublished().back().id == TextInput::kKeyboardField;
}

// The window fills the screen of the device at the size that the program gives it, with the samples and the transparency of the first app that opens it, which last for the whole run as they do on a desktop.
void HeadlessDevice::openWindowFor(GpuApi value) {
    if (ContractWindow::read(value) != gpu::Device::Api::Port) {
        throw std::runtime_error("The headless window draws through the graphics API \"port\" alone.");
    }

    const core::AppConfig::Window& opening = Player::getOpeningConfig().window;
    sampleCount = opening.sampleCount;
    transparencySupported = opening.transparent;
    api = value;
}

// The null device draws into the window, while a device that a test made draws offscreen.
GpuSurface HeadlessDevice::getSurface() const {
    GpuSurface surface = ContractOutputs::write({.kind = gpu::Surface::Kind::Port, .size = getSurfaceSize(), .sampleCount = sampleCount, .vsync = true, .transparent = transparencySupported});
    surface.detached = static_cast<bool>(gpuDeviceMaker);
    return surface;
}

// The window moves to the display that the engine resolved, as a desktop window does.
void HeadlessDevice::enterFullscreen(const Window::Fullscreen& target, const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        const auto display = std::ranges::find(displays, target.display, &Display::id);
        if (display != displays.end()) {
            frame = display->bounds;
        }

        fullscreen = true;
        fullscreenTarget = target;
    }

    callback(windowAnswer);
}

void HeadlessDevice::leaveFullscreen(const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        fullscreen = false;
        fullscreenTarget = {};
    }

    callback(windowAnswer);
}

void HeadlessDevice::setMouseMode(std::function<void(SystemAnswer answer)> callback) {
    if (std::exchange(holdingMouseModeAnswer, false)) {
        heldMouseModeAnswer = std::move(callback);
        return;
    }

    callback(windowAnswer);
}

bool HeadlessDevice::canBeTransparent() const noexcept {
    return transparencySupported;
}

// No person watches a headless app, so a halt whose client never lets it go on ends at a bound instead of holding the program forever.
bool HeadlessDevice::pumpHaltedEvents() noexcept {
    ++haltedPumps;
    return finishingHalts || haltedPumps > kMaxHaltedPumps;
}

void HeadlessDevice::keepScreenOn(bool value, const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        screenKeptOn = value;
    }

    callback(windowAnswer);
}

bool HeadlessDevice::GpuDevices::prepare(const gpu::DeviceOptions&) {
    return true;
}

std::unique_ptr<gpu::Device> HeadlessDevice::GpuDevices::create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions&) {
    return device.createGpuDevice(surface);
}

// The null device takes the surface of the window, while the window of a device that a test makes is detached, so that device draws offscreen.
std::unique_ptr<gpu::Device> HeadlessDevice::createGpuDevice(const std::optional<gpu::Surface>& surface) {
    if (gpuDeviceMaker) {
        gpu = nullptr;
        return gpuDeviceMaker();
    }

    auto device = std::make_unique<gpu::NullDevice>();
    device->detachSurface();
    if (surface) {
        device->attachSurface(*surface);
    }

    gpu = device.get();
    return device;
}

std::string HeadlessDevice::openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
    outputRequests.push_back({.number = number, .display = std::string(display), .options = options});
    if (outputRefusal.empty()) {
        outputReports[number] = {};
    }

    return outputRefusal;
}

void HeadlessDevice::closeOutput(std::uint32_t number) {
    outputReports.erase(number);
    closedOutputs.push_back(number);
    surfacesAtClose.push_back(gpu != nullptr ? gpu->getAddedSurfaces().size() : 0);
}

// A granted answer lists every display.
void HeadlessDevice::answerEveryScreen(const std::function<void(SystemAnswer answer)>& callback) {
    if (everyScreenAnswer.state == SystemAnswer::State::Granted) {
        unlistedDisplays = false;
    }

    callback(everyScreenAnswer);
}

void HeadlessDevice::lockOrientation(Orientation value, const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        orientationLock = value;
    }

    callback(windowAnswer);
}

void HeadlessDevice::applyStyle(const WindowStyle& value) {
    style = value;
}

void HeadlessDevice::setPassthrough(Window::Passthrough mode, std::span<const math::Polygon::Outline> regions) {
    passthrough = mode;
    passthroughRegions.assign(regions.begin(), regions.end());
}

// The device has no decoder of video files until the program gives it one.
std::unique_ptr<NativeVideoDecoder> HeadlessDevice::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) const {
    if (!videoOpener) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(VideoDecodersClient::kAbsent));
    }

    return videoOpener(std::move(file), path);
}

void HeadlessDevice::recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    platformCalls.push_back({.id = id, .method = std::string(method), .paramsJson = std::string(paramsJson), .buffers = {buffers.begin(), buffers.end()}, .views = {views.begin(), views.end()}});
}

// The device has no font of the system until the program gives it one, which draws the code points it names from a font file.
std::optional<SystemFont> HeadlessDevice::findSystemFont(char32_t codePoint) {
    ++systemFontLookups;

    for (const TestSystemFont& font : systemFonts) {
        if (font.codePoints.contains(codePoint)) {
            return font.font;
        }
    }

    return std::nullopt;
}

std::vector<std::uint8_t> HeadlessDevice::readSystemFont(const SystemFont& font) {
    ++systemFontReads;
    return SystemFontReader::read(font);
}

void HeadlessDevice::showAccessibilityTree(std::span<const AccessibilityElement> elements, std::uint64_t focused) {
    accessibilityTrees.push_back({.elements = {elements.begin(), elements.end()}, .focused = focused});
}

void HeadlessDevice::announce(std::string_view text, bool interrupt) {
    announcements.push_back({.text = std::string(text), .interrupt = interrupt});
}

} // namespace haylen::platform
