#include "platform/headless/HeadlessDevice.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/PixelDensityCap.hpp"
#include "haylen/platform/VideoDecodersClient.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/SystemFontReader.hpp"

namespace haylen::platform {

HeadlessDevice::HeadlessDevice(std::filesystem::path directory, math::Vec2 size) : windowSize(size), frame{0.0F, 0.0F, size.x, size.y}, userData(std::move(directory), userDataRefusal) {}

Process::Runtime HeadlessDevice::getRuntime(std::function<std::unique_ptr<core::Application>()> createApplication, std::function<void(core::PluginSet& set)> configureProcess, std::function<std::span<const core::AppPlugins::Entry>()> appPlugins, std::function<void(NativeLibraries& libraries)> nativeLibraries) {
    // clang-format off
    return {.name = "headless", .provide = [this](RuntimePlugin& runtime) { provide(runtime); }, .openBundledPackage = [this] { return openBundledPackage(); }, .createApplication = std::move(createApplication), .configureProcess = std::move(configureProcess), .appPlugins = std::move(appPlugins), .nativeLibraries = std::move(nativeLibraries)};
    // clang-format on
}

// The device outlives every process that plays on it, so the process holds the device and its services without owning them.
void HeadlessDevice::provide(RuntimePlugin& runtime) {
    gpu::Devices::add(gpu::Device::Api::Port, std::make_unique<GpuDevices>(*this), gpuOwner.getLifetime());

    runtime.provide(borrow(windowService));
    runtime.provide(borrow(system));
    runtime.provide(borrow(userData));
    runtime.provide(borrow(systemDisplays));
    runtime.provide(borrow(deviceScreen));
    runtime.provide(borrow(desktop));
    runtime.provide(borrow(backgroundAudio));
    runtime.provide(borrow(crashReports));
    runtime.provide(borrow(network));
    runtime.provide(borrow(turnScreen));
    runtime.provide(borrow(screenReader));
    runtime.provide(borrow(fonts));
    runtime.provide(borrow(videos));
    runtime.provide(borrow(clipboardService));
    runtime.provide(borrow(gamepadsService));
    runtime.provide(borrow(textInputService));
    runtime.provide(borrow(outputsService));
    if (nativeParts) {
        runtime.provide(borrow(nativeCalls));
        runtime.provide(borrow(screens));
    }

    if (audioOutput.isPresent()) {
        runtime.provide({.service = AudioOutputClient::kName, .object = audioOutput.getObject(), .provider = nullptr});
    }

    // clang-format off
    runtime.setPhases({.launch = [this] { Process::getCurrent().setWindow(this); }, .end = [] { Process::getCurrent().setWindow(nullptr); }});
    // clang-format on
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

void HeadlessDevice::setClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback) {
    if (clipboardAnswer.state == SystemAnswer::State::Granted) {
        clipboard = value;
    }

    callback(clipboardAnswer);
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

void HeadlessDevice::setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) {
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

// The device keeps the whole tree that the screen reader holds after each update, so tests read what a screen reader reads.
void HeadlessDevice::showAccessibilityTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    AccessibilityTree tree{.focused = changes.focused, .changed = changes.changed.size()};
    addAccessibilityElements(*elements, 0, tree.elements);
    accessibilityTrees.push_back(std::move(tree));
}

void HeadlessDevice::addAccessibilityElements(const AccessibilityElements& elements, std::uint64_t parent, std::vector<AccessibilityElement>& placed) {
    for (const std::uint64_t id : elements.getChildren(parent)) {
        const AccessibilityElements::Entry entry = elements.find(id).value();
        AccessibilityElement element = entry.element;
        element.bounds = elements.getScreenBounds(id).value();
        element.box = elements.getScreenBox(id).value();
        element.offset = entry.offset;
        if (entry.clipsChildren) {
            element.states |= AccessibilityElement::ClipsChildren;
        }

        placed.push_back(std::move(element));
        addAccessibilityElements(elements, id, placed);
    }
}

void HeadlessDevice::announce(std::string_view text, bool interrupt) {
    announcements.push_back({.text = std::string(text), .interrupt = interrupt});
}

} // namespace haylen::platform
