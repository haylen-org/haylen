#include "runtime/headless/Device.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/PixelDensityCap.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/NoticesFolder.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/SystemFontReader.hpp"
#include "runtime/headless/SystemEvents.hpp"

namespace haylen::platform::headless {

Device::Device(std::filesystem::path directory, math::Vec2 size) : windowSize(size), frame{0.0F, 0.0F, size.x, size.y}, userData(std::move(directory), userDataRefusal) {}

Process::Runtime Device::getRuntime(std::function<std::unique_ptr<core::Application>()> createApplication, std::function<void(core::PluginSet& set)> configureProcess, std::function<std::span<const core::AppPlugins::Entry>()> appPlugins, std::function<void(NativeLibraries& libraries)> nativeLibraries) {
    // clang-format off
    return {.name = "headless", .provide = [this](RuntimePlugin& runtime) { provide(runtime); }, .openBundledPackage = [this] { return openBundledPackage(); }, .openNotices = &NoticesFolder::open, .createApplication = std::move(createApplication), .configureProcess = std::move(configureProcess), .appPlugins = std::move(appPlugins), .nativeLibraries = std::move(nativeLibraries)};
    // clang-format on
}

// The device outlives every process that plays on it, so the process holds the device and its services without owning them.
void Device::provide(RuntimePlugin& runtime) {
    gpu::Devices::add(gpu::Api::Port, std::make_unique<GpuDevices>(*this), gpuOwner.getLifetime());

    runtime.provide(borrow(windowService));
    runtime.provide(borrow(system));
    runtime.provide(borrow(userData));
    runtime.provide(borrow(appGroups));
    runtime.provide(borrow(systemDisplays));
    runtime.provide(borrow(deviceScreen));
    runtime.provide(borrow(desktop));
    runtime.provide(borrow(backgroundAudio));
    runtime.provide(borrow(crashReports));
    runtime.provide(borrow(network));
    runtime.provide(borrow(turnScreen));
    runtime.provide(borrow(screenReader));
    runtime.provide(borrow(fonts));
    runtime.provide(borrow(formatter));
    runtime.provide(borrow(videos));
    runtime.provide(borrow(clipboardService));
    runtime.provide(borrow(gamepadsService));
    runtime.provide(borrow(textInputService));
    runtime.provide(borrow(outputsService));
    provideNativeParts(runtime);

    if (audioOutput.isPresent()) {
        runtime.provide({.service = audio::OutputClient::kName, .object = audioOutput.getObject(), .provider = nullptr});
    }
    if (audioRoute.isPresent()) {
        runtime.provide({.service = AudioRouteClient::kName, .object = audioRoute.getObject(), .provider = nullptr});
    }

    if (nativeViews.isPresent()) {
        runtime.provide({.service = NativeViewsClient::kName, .object = nativeViews.getObject(), .provider = nullptr});
    }
    if (nativeHandles.isPresent()) {
        runtime.provide({.service = NativeHandlesClient::kName, .object = nativeHandles.getObject(), .provider = nullptr});
    }

    // clang-format off
    runtime.setPhases({.launch = [this] { Process::getCurrent().setWindow(this); }, .end = [] { Process::getCurrent().setWindow(nullptr); }});
    // clang-format on
}

std::shared_ptr<io::Package> Device::openBundledPackage() {
    if (package == nullptr) {
        throw std::runtime_error("The headless device ships no app. Name the folder or the zip file of the app to play.");
    }

    return package;
}

gpu::Surface::Size Device::getSurfaceSize() const noexcept {
    return PixelDensityCap::apply(static_cast<int>(windowSize.x), static_cast<int>(windowSize.y), pixelDensity, maxPixelDensity);
}

math::Vec2 Device::getFramebufferSize() const noexcept {
    const gpu::Surface::Size size = getSurfaceSize();
    return {static_cast<float>(size.width), static_cast<float>(size.height)};
}

float Device::getPixelDensity() const noexcept {
    return pixelDensity * PixelDensityCap::getShare(getSurfaceSize());
}

void Device::resize(math::Vec2 size) {
    windowSize = size;
    Process::getCurrent().postEvent({.type = Event::Type::Resized});
}

bool Device::refresh() {
    SystemEvents::deliver();
    refreshTime += kRefresh;
    const double time = std::chrono::duration<double>(refreshTime).count();
    const double seconds = std::chrono::duration<double>(kRefresh).count();
    const FrameDriverClient::Start start = Process::getCurrent().getFrameDriver().offer(time, seconds);
    if (!start.plays) {
        return false;
    }

    Process::getCurrent().getEmbedding().frame(start.seconds);
    return true;
}

void Device::writeClipboard(std::string_view value, const std::function<void(SystemAnswer answer)>& callback) {
    if (clipboardAnswer.state == SystemAnswer::State::Granted) {
        clipboard = value;
    }

    callback(clipboardAnswer);
}

// The window fills the screen of the device at the size that the program gives it, with the samples and the transparency of the first app that opens it, which last for the whole run as they do on a desktop.
void Device::openWindowFor(gpu::Api value) {
    if (value != gpu::Api::Port) {
        throw std::runtime_error("The headless window draws through the graphics API \"port\" alone.");
    }

    const core::AppConfig::Window& opening = platform::Player::getOpeningConfig().window;
    sampleCount = opening.sampleCount;
    transparencySupported = opening.transparent;
    api = value;
}

// The null device draws into the window, while a device that a test made draws offscreen.
GpuSurface Device::getSurface() const {
    GpuSurface surface = ContractOutputs::write({.kind = gpu::SurfaceKind::Port, .size = getSurfaceSize(), .sampleCount = sampleCount, .vsync = vsync, .transparent = transparencySupported});
    surface.detached = static_cast<bool>(gpuDeviceMaker);
    return surface;
}

// The window moves to the display that the engine resolved, as a desktop window does.
void Device::enterFullscreen(const Window::Fullscreen& target, const std::function<void(SystemAnswer answer)>& callback) {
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

void Device::leaveFullscreen(const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        fullscreen = false;
        fullscreenTarget = {};
    }

    callback(windowAnswer);
}

void Device::setMouseMode(std::function<void(SystemAnswer answer)> callback) {
    if (std::exchange(holdingMouseModeAnswer, false)) {
        heldMouseModeAnswer = std::move(callback);
        return;
    }

    callback(windowAnswer);
}

bool Device::canBeTransparent() const noexcept {
    return transparencySupported;
}

// No person watches a headless app, so a halt whose client never lets it go on ends at a bound instead of holding the program forever.
bool Device::pumpHaltedEvents() noexcept {
    ++haltedPumps;
    return finishingHalts || haltedPumps > kMaxHaltedPumps;
}

void Device::keepScreenOn(bool value, const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        screenKeptOn = value;
    }

    callback(windowAnswer);
}

bool Device::GpuDevices::prepare(const gpu::DeviceOptions&) {
    return true;
}

std::unique_ptr<gpu::Device> Device::GpuDevices::create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) {
    return device.createGpuDevice(surface, options);
}

// The null device takes the surface of the window, while the window of a device that a test makes is detached, so that device draws offscreen.
std::unique_ptr<gpu::Device> Device::createGpuDevice(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) {
    if (gpuDeviceMaker) {
        gpu = nullptr;
        return gpuDeviceMaker();
    }

    auto device = std::make_unique<gpu::NullDevice>();
    device->setExtendedRange(options.extendedRange);
    device->setDisplayP3(options.displayP3);
    device->setWindowDepth(options.windowDepth);
    device->detachSurface();
    if (surface) {
        device->attachSurface(*surface);
    }

    gpu = device.get();
    return device;
}

std::string Device::openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
    outputRequests.push_back({.number = number, .display = std::string(display), .options = options});
    if (outputRefusal.empty()) {
        outputReports[number] = {};
    }

    return outputRefusal;
}

void Device::closeOutput(std::uint32_t number) {
    outputReports.erase(number);
    closedOutputs.push_back(number);
    surfacesAtClose.push_back(gpu != nullptr ? gpu->getAddedSurfaces().size() : 0);
}

// A granted answer lists every display.
void Device::answerEveryScreen(const std::function<void(SystemAnswer answer)>& callback) {
    if (everyScreenAnswer.state == SystemAnswer::State::Granted) {
        unlistedDisplays = false;
    }

    callback(everyScreenAnswer);
}

void Device::lockOrientation(Orientation value, const std::function<void(SystemAnswer answer)>& callback) {
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        orientationLock = value;
    }

    callback(windowAnswer);
}

void Device::applyStyle(const WindowStyle& value) {
    style = value;
}

void Device::setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) {
    passthrough = mode;
    passthroughRegions.assign(regions.begin(), regions.end());
}

// The device has no decoder of video files until the program gives it one.
std::unique_ptr<NativeVideoDecoder> Device::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) const {
    if (!videoOpener) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(SystemVideoDecodersClient::kAbsent));
    }

    return videoOpener(std::move(file), path);
}

void Device::provideNativeParts(RuntimePlugin& runtime) {
    runtime.provide(borrow(nativeCalls));
}

void Device::refuseCall(std::uint64_t id, std::string_view method) {
    Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(id, false, core::Json{{"message", BridgeRelay::describeUnanswered(method)}, {"code", "noHandler"}}.dump());
}

// The device has no font of the system until the program gives it one, which draws the code points it names from a font file.
std::optional<SystemFont> Device::findSystemFont(char32_t codePoint) {
    ++systemFontLookups;

    for (const TestSystemFont& font : systemFonts) {
        if (font.codePoints.contains(codePoint)) {
            return font.font;
        }
    }

    return std::nullopt;
}

std::vector<std::uint8_t> Device::readSystemFont(const SystemFont& font) {
    ++systemFontReads;
    return SystemFontReader::read(font);
}

// The device keeps the whole tree that the screen reader holds after each update, so tests read what a screen reader reads.
void Device::showAccessibilityTree(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    AccessibilityTree tree{.output = output, .focused = changes.focused, .changed = changes.changed.size()};
    addAccessibilityElements(*elements, 0, tree.elements);
    accessibilityTrees.push_back(std::move(tree));
}

void Device::addAccessibilityElements(const AccessibilityElements& elements, std::uint64_t parent, std::vector<AccessibilityElement>& placed) {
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

void Device::announce(std::string_view text, bool interrupt) {
    announcements.push_back({.text = std::string(text), .interrupt = interrupt});
}

} // namespace haylen::platform::headless
