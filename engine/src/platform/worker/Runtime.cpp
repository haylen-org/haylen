#include "platform/worker/Runtime.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/CrashGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Services.hpp"
#include "platform/worker/Host.hpp"

// clang-format off
EM_JS(int, haylen_js_has_animation_frames, (), {
    return typeof requestAnimationFrame === "function" ? 1 : 0;
});

EM_JS(int, haylen_js_gamepads_revision, (), {
    return Module.haylenRuntime.page.gamepads().revision;
});

EM_JS(char*, haylen_js_gamepad_ids, (), {
    return stringToNewUTF8(JSON.stringify(Module.haylenRuntime.page.gamepads().pads.map((pad) => pad.id)));
});

EM_JS(int, haylen_js_read_gamepads, (float* values, int capacity, int recordSize), {
    const pads = Module.haylenRuntime.page.gamepads().pads;
    const count = Math.min(pads.length, capacity);
    for (let pad = 0; pad < count; ++pad) {
        const record = (values >> 2) + pad * recordSize;
        HEAPF32[record] = pads[pad].index;
        HEAPF32.set(pads[pad].buttons, record + 1);
        HEAPF32.set(pads[pad].axes, record + 1 + pads[pad].buttons.length);
    }
    return count;
});
// clang-format on

namespace haylen::platform::worker {

// The worker needs the animation frames of the browser, which every browser that runs WebGPU or WebGL2 in workers gives them, so a browser without them gets the reason instead of frames that a timer paces on its own.
int Runtime::run(int argc, char* argv[], port::Services services) {
    CrashGuard::install();
    Services::install(std::move(services));

    if (!hasAnimationFrames()) {
        const std::string reason = "This browser runs no animation frames in workers, which the Worker mode of the runtime needs. Run the runtime on the page instead.";
        core::Log::error("{}", reason);
        Services::reportError(core::AppError(reason).toJson());
        return 1;
    }

    // The module of the worker is the application of the platform, so the platform phase follows the early one at once.
    if (!Player::launchProcess(core::Kernel::Phase::Early) || !Player::launchProcess(core::Kernel::Phase::Platform)) {
        return Player::getExitStatus();
    }

    auto* runtime = new Runtime();
    return runtime->initialize(argc, argv);
}

std::unique_ptr<gpu::Device> Runtime::createDevice() {
    if (openedDevice != nullptr) {
        return std::move(openedDevice);
    }

    if (recovering) {
        recovering = false;
        window.renewGlContext();
    }

    return gpu::DeviceFactory::create(window.getApi(), window.getSurface(), getDeviceOptions());
}

// The device that replaces a lost one waits until the browser restored the WebGL2 context of the canvas.
bool Runtime::prepareDevice() {
    if (recovering && window.isGlContextLost()) {
        return false;
    }

    return openedDevice != nullptr || gpu::DeviceFactory::prepare(window.getApi(), getDeviceOptions());
}

void Runtime::setFrameRate(int framesPerSecond) {
    frameRate.setTarget(framesPerSecond);
    updateTiming();
}

void Runtime::setMaxPixelDensity(float cap) {
    window.setMaxPixelDensity(cap);
    followDrawable();
}

void Runtime::receiveKey(std::string_view code, bool down, bool repeat, int modifiers) {
    if (running == nullptr) {
        return;
    }

    if (const std::optional<Event> key = Events::translateKey(code, down, repeat, modifiers)) {
        running->deliver(*key);
    }
}

void Runtime::receiveMouse(Events::Mouse change, int button, math::Vec2 position, math::Vec2 movement, int modifiers) {
    if (running == nullptr) {
        return;
    }

    if (const std::optional<Event> mouse = Events::translateMouse(change, button, position, movement, modifiers, running->window.getPixelDensity())) {
        running->deliver(*mouse);
    }
}

void Runtime::receiveTouch(std::uint64_t id, Touches::Phase phase, math::Vec2 position, int modifiers) {
    if (running == nullptr) {
        return;
    }

    if (const std::optional<Event> touch = running->events.translateTouch(id, phase, position, modifiers, running->window.getPixelDensity())) {
        running->deliver(*touch);
    }
}

void Runtime::receiveScroll(math::Vec2 value, bool precise, int modifiers) {
    if (running != nullptr) {
        running->deliver(Events::translateScroll(value, precise, modifiers));
    }
}

// The canvas box changed size or density, so the swapchain follows the drawable before the app hears it.
void Runtime::receiveChange(Change change) {
    if (running == nullptr) {
        return;
    }

    switch (change) {
    case Change::FocusGained:
        running->deliver({.type = Event::Type::FocusGained});
        return;
    case Change::FocusLost:
        running->deliver({.type = Event::Type::FocusLost});
        return;
    case Change::MouseEnter:
        running->deliver({.type = Event::Type::MouseEnter});
        return;
    case Change::MouseLeave:
        running->deliver({.type = Event::Type::MouseLeave});
        return;
    case Change::Resized:
        running->followDrawable();
        running->deliver({.type = Event::Type::Resized});
        return;
    }
}

void Runtime::setPageVisible(bool visible) {
    if (running == nullptr) {
        return;
    }

    running->hidden = !visible;
    running->updateTiming();
}

void Runtime::onFrame(void* state) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto* runtime = static_cast<Runtime*>(state);
        if (!runtime->closing) {
            runtime->frame();
            return;
        }

        runtime->quit();
        delete runtime;
    });
    // clang-format on
}

bool Runtime::hasAnimationFrames() noexcept {
    return haylen_js_has_animation_frames() != 0;
}

// Debug builds validate every call of the graphics API, as on the page.
gpu::DeviceOptions Runtime::getDeviceOptions() noexcept {
#if defined(NDEBUG)
    constexpr bool validation = false;
#else
    constexpr bool validation = true;
#endif
    return {.validation = validation, .lowPower = Player::getOpeningConfig().window.lowPowerGpu};
}

// Without a player there is no window and no error screen, so a failure to create one goes to the log and the page, which would otherwise wait for an app that never starts.
int Runtime::initialize(int argc, char* argv[]) {
    running = this;
    try {
        Player::create(argc, argv, std::make_unique<Host>(*this));
    } catch (const std::exception& error) {
        core::Log::error("The player could not start: {}", error.what());
        Services::reportError(core::AppError(error.what()).toJson());
        running = nullptr;
        delete this;
        return 1;
    }

    window.setMaxPixelDensity(Player::getOpeningConfig().window.maxPixelDensity);
    platform::NativeWindow::install(&window);
    apiFallback.emplace(Player::getGraphicsApis(), "No graphics API could start in this browser, so the app cannot draw into its canvas.");
    emscripten_set_main_loop_arg(&Runtime::onFrame, this, 0, false);
    return 0;
}

void Runtime::frame() {
    if (!started) {
        start();
        return;
    }

    // A lost device gives way at every refresh, before the device answers whether it takes a frame, since the frames in flight on a context that the browser lost and restored never end.
    recover();

    const double milliseconds = emscripten_get_now();
    // A refresh plays no frame while the GPU still runs as many frames as the device keeps in flight, which only a device whose thread may never wait for them, such as WebGPU, reports.
    if (!Player::canTakeFrame() || !frameRate.takeFrame(milliseconds / 1000.0)) {
        return;
    }

    readGamepads();
    Player::frame(timer.next(static_cast<std::uint64_t>(milliseconds * 1.0e6)));
}

// The app starts once its window opened, which takes some frames while WebGPU prepares, since the browser hands its adapter over in a later turn of the event loop of the worker.
void Runtime::start() {
    try {
        if (!openWindow()) {
            return;
        }
    } catch (const std::exception& error) {
        core::Log::error("{}", error.what());
        Services::reportError(core::AppError(error.what()).toJson());
        closing = true;
        return;
    }

    Player::initialize();
    started = true;
}

bool Runtime::openWindow() {
    FallbackWindow target(window);
    openedDevice = apiFallback->open(target);
    return openedDevice != nullptr;
}

bool Runtime::FallbackWindow::prepare(gpu::Device::Api api) {
    return gpu::DeviceFactory::prepare(api, getDeviceOptions());
}

gpu::Device::Api Runtime::FallbackWindow::getApi() const noexcept {
    return window.getApi();
}

void Runtime::FallbackWindow::open(gpu::Device::Api api) {
    window.open(Player::getOpeningConfig().window, api);
}

bool Runtime::FallbackWindow::hasArea() {
    window.refresh();
    return window.getSurfaceSize().hasArea();
}

std::unique_ptr<gpu::Device> Runtime::FallbackWindow::createDevice(gpu::Device::Api api) {
    return gpu::DeviceFactory::create(api, window.getSurface(), getDeviceOptions());
}

void Runtime::FallbackWindow::close() noexcept {
    window.close();
}

// A device that stopped working, such as a WebGL2 context that the browser lost, gives way to a new one, which the app starts again on. A device gets one replacement, and a replacement that stops working too ends the app with the reason.
void Runtime::recover() {
    const gpu::Device* device = Player::getGpuDevice();
    if (device == nullptr || (!device->isLost() && !window.wasGlContextLost())) {
        return;
    }

    if (const std::optional<std::string> failure = deviceRecovery.recordLoss(window.getApi())) {
        Player::fail(*failure);
        return;
    }

    if (window.isGlContextLost()) {
        core::Log::info("The browser lost the WebGL2 context of the canvas, so the app starts again once the browser restores it.");
    }

    recovering = true;
    Player::restart();
}

// The events before the app started find no app to hear them.
void Runtime::deliver(const Event& event) {
    if (started && !closing) {
        Player::handleEvent(event);
    }
}

// A canvas without area, such as one that its page hides, leaves the device with the last surface that had one, since the engine draws nothing until the canvas has an area again.
void Runtime::followDrawable() {
    window.refresh();
    const gpu::Surface::Size size = window.getSurfaceSize();
    gpu::Device* device = Player::getGpuDevice();
    if (device != nullptr && size.hasArea()) {
        device->resizeSurface(size);
    }
}

// The ids of the controllers change only when the page connected or lost one, so a frame reads them only then and otherwise only the values of their buttons and axes.
void Runtime::readGamepads() {
    const int count = haylen_js_read_gamepads(gamepadValues.data(), static_cast<int>(kMaxControllers), static_cast<int>(kRecordSize));
    const int revision = haylen_js_gamepads_revision();
    if (revision != gamepadRevision) {
        gamepadRevision = revision;
        char* text = haylen_js_gamepad_ids();
        gamepadIds = core::Json::parse(text).get<std::vector<std::string>>();
        std::free(text);
    }

    gamepadRecords.resize(static_cast<std::size_t>(count));
    for (std::size_t pad = 0; pad < gamepadRecords.size(); ++pad) {
        const float* record = gamepadValues.data() + pad * kRecordSize;
        Gamepads::Record& target = gamepadRecords[pad];
        target.index = static_cast<std::size_t>(record[0]);
        target.id = gamepadIds.at(pad);
        std::copy_n(record + 1, Gamepads::kButtonCount, target.buttons.begin());
        std::copy_n(record + 1 + Gamepads::kButtonCount, Gamepads::kAxisCount, target.axes.begin());
    }

    gamepads.update(gamepadRecords);
}

// The animation frames of the worker pace the frames while the page shows, which the frame rate of the app thins out, and timers pace them while it hides.
void Runtime::updateTiming() {
    if (!hidden) {
        emscripten_set_main_loop_timing(EM_TIMING_RAF, 1);
        return;
    }

    const int target = frameRate.getTarget();
    const int rate = target > 0 ? std::min(target, kHiddenRate) : kHiddenRate;
    emscripten_set_main_loop_timing(EM_TIMING_SETTIMEOUT, 1000 / rate);
}

void Runtime::quit() noexcept {
    emscripten_cancel_main_loop();

    if (started) {
        started = false;
        Player::cleanup();
    }

    platform::NativeWindow::install(nullptr);
    openedDevice.reset();
    window.close();
    running = nullptr;
}

} // namespace haylen::platform::worker

extern "C" {

// The input that the page reads over the canvas: a key by its `code`, a change of the mouse with the button that changed, a change of a finger, as began, moved, ended and cancelled, and a scroll, with positions and movements in CSS pixels of the canvas box and the modifiers as the bits of shift, control, alt and the super key.
EMSCRIPTEN_KEEPALIVE void haylen_worker_key(const char* code, int down, int repeat, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveKey(code, down != 0, repeat != 0, modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_mouse(int change, int button, float x, float y, float movementX, float movementY, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveMouse(static_cast<haylen::platform::worker::Events::Mouse>(change), button, {x, y}, {movementX, movementY}, modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_touch(double id, int phase, float x, float y, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveTouch(static_cast<std::uint64_t>(id), static_cast<haylen::platform::Touches::Phase>(phase), {x, y}, modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_scroll(float x, float y, int precise, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveScroll({x, y}, precise != 0, modifiers); });
}

// The changes of the window are those of `Runtime::Change`, in its order.
EMSCRIPTEN_KEEPALIVE void haylen_worker_change(int change) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveChange(static_cast<haylen::platform::worker::Runtime::Change>(change)); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_visibility(int visible) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::setPageVisible(visible != 0); });
}
}
