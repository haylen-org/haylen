#include "runtime/worker/Runtime.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/FrameDriverClient.hpp"
#include "haylen/platform/InputClock.hpp"
#include "platform/LaunchOptions.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Editor.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/worker/Layer.hpp"

// clang-format off
EM_JS(double, haylen_js_shared_now, (), {
    return performance.timeOrigin + performance.now();
});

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
        HEAPF32.set(pads[pad].presses, record + 1 + pads[pad].buttons.length);
        HEAPF32.set(pads[pad].axes, record + 1 + pads[pad].buttons.length + pads[pad].presses.length);
    }
    return count;
});
// clang-format on

namespace haylen::platform::worker {

// The worker needs the animation frames of the browser, which every browser that runs WebGPU or WebGL2 in workers gives them, so a browser without them gets the reason instead of frames that a timer paces on its own. The check follows the early phase, whose plugins of the process carry the reason to the page.
int Runtime::run(int argc, char** argv) {
    if (!Player::loadPlugins(LaunchOptions::parse(argc, argv).plugins) || !Player::launchProcess(core::Kernel::Phase::Early)) {
        return Player::getExitStatus();
    }

    if (!hasAnimationFrames()) {
        const std::string reason = "This browser runs no animation frames in workers, which the Worker mode of the runtime needs. Run the runtime on the page instead.";
        core::Log::error("{}", reason);
        Player::reportFailure(core::AppError(reason).toJson());
        return 1;
    }

    // The module of the worker is the application of the platform, so the platform phase follows the early one at once.
    if (!Player::launchProcess(core::Kernel::Phase::Platform)) {
        return Player::getExitStatus();
    }

    auto* runtime = new Runtime();
    return runtime->initialize(argc, argv);
}

Runtime* Runtime::find() noexcept {
    const Layer* layer = platform::Process::getCurrent().getCapabilities().find<Layer>();
    return layer != nullptr ? layer->running : nullptr;
}

void Runtime::setFrameRate(int framesPerSecond) {
    frameRate = framesPerSecond;
    updateTiming();
}

void Runtime::receiveKey(std::string_view code, bool down, bool repeat, int modifiers) {
    Runtime* running = find();
    if (running == nullptr) {
        return;
    }

    if (const std::optional<Event> key = Events::translateKey(code, down, repeat, modifiers)) {
        running->deliver(*key);
    }
}

// The page and the worker each count `performance.now()` from an origin of their own, so the page stamps its input in the clock that both share, its time origin plus the time stamp of the event, and the age of the input in that clock turns it into the clock of the engine.
std::uint64_t Runtime::toEngineTime(double moment) noexcept {
    const double age = haylen_js_shared_now() - moment;
    return InputClock::ago(static_cast<std::int64_t>(age * 1.0e6));
}

void Runtime::receiveMouse(Events::Mouse change, int button, math::Vec2 position, math::Vec2 movement, int modifiers, double moment) {
    Runtime* running = find();
    if (running == nullptr) {
        return;
    }

    if (std::optional<Event> mouse = Events::translateMouse(change, button, position, movement, modifiers, running->window.getPixelDensity(), running->rawMotion)) {
        mouse->time = toEngineTime(moment);
        running->deliver(*mouse);
    }
}

void Runtime::receiveTouch(std::uint64_t id, Touches::Phase phase, math::Vec2 position, int modifiers, const std::optional<Pen>& pen, double moment) {
    Runtime* running = find();
    if (running == nullptr) {
        return;
    }

    if (std::optional<Event> touch = running->events.translateTouch(id, phase, position, modifiers, running->window.getPixelDensity(), pen)) {
        touch->time = toEngineTime(moment);
        running->deliver(*touch);
    }
}

void Runtime::receiveHover(Events::Hover change, math::Vec2 position, int modifiers, const Pen& pen, double moment) {
    Runtime* running = find();
    if (running == nullptr) {
        return;
    }

    Event hover = Events::translateHover(change, position, modifiers, running->window.getPixelDensity(), pen);
    hover.time = toEngineTime(moment);
    running->deliver(hover);
}

void Runtime::receiveScroll(math::Vec2 value, bool precise, int modifiers, double moment) {
    Runtime* running = find();
    if (running == nullptr) {
        return;
    }

    Event scroll = Events::translateScroll(value, precise, modifiers);
    scroll.time = toEngineTime(moment);
    running->deliver(scroll);
}

// The canvas box changed size or density, which the window reads again before the player resizes the swapchain to its drawable and the app hears it.
void Runtime::receiveChange(Change change) {
    Runtime* running = find();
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
        running->window.refresh();
        running->deliver({.type = Event::Type::Resized});
        return;
    }
}

void Runtime::setPageVisible(bool visible) {
    Runtime* running = find();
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

// The page plays the mix through its own output, shows an app that cannot go on on its error screen, edits every package that it plays file by file and hears what every batch of changes of a development server did, and the worker delivers every message of the page only once the frame returns, so the debugger never halts inside a frame.
Player::Options Runtime::getPlayerOptions() {
    return {.audioDevice = false, .keepsWindowAfterFailure = true, .overlaysEveryPackage = true, .canHaltFrames = false, .reportReloaded = &platform::web::Editor::hearReload};
}

// Without a player there is no window and no error screen, so a failure to create one goes to the log and the page, which would otherwise wait for an app that never starts.
int Runtime::initialize(int argc, char** argv) {
    Layer& layer = platform::Process::getCurrent().getCapabilities().get<Layer>();
    layer.running = this;
    try {
        Player::create(argc, argv, getPlayerOptions());
    } catch (const std::exception& error) {
        core::Log::error("The player could not start: {}", core::ExceptionText::describe(error));
        Player::reportFailure(core::AppError(core::ExceptionText::describe(error)).toJson());
        layer.running = nullptr;
        delete this;
        return 1;
    }

    Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&platform::web::Editor::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
    window.setMaxPixelDensity(Player::getOpeningConfig().window.maxPixelDensity.value_or(0.0F));
    platform::Process::getCurrent().setWindow(&window);
    emscripten_set_main_loop_arg(&Runtime::onFrame, this, 0, false);
    return 0;
}

void Runtime::frame() {
    if (!started) {
        start();
        return;
    }

    const std::uint64_t now = static_cast<std::uint64_t>(emscripten_get_now() * 1.0e6) - platform::web::Page::takeFrameAge();
    const FrameDriverClient::Start start = Process::getCurrent().getFrameDriver().offer(static_cast<double>(now) / 1.0e9, timer.next(now, 0.0));
    if (!start.plays) {
        return;
    }

    readGamepads();
    Player::frame(start.seconds);
}

// The app starts once its window opened, which takes some frames while WebGPU prepares, since the browser hands its adapter over in a later turn of the event loop of the worker.
void Runtime::start() {
    try {
        if (!openWindow()) {
            return;
        }
    } catch (const std::exception& error) {
        core::Log::error("{}", core::ExceptionText::describe(error));
        Player::reportFailure(core::AppError(core::ExceptionText::describe(error)).toJson());
        closing = true;
        return;
    }

    Player::initialize();
    started = true;
}

bool Runtime::openWindow() {
    return Player::openGpuDevice();
}

// The events before the app started find no app to hear them.
void Runtime::deliver(const Event& event) {
    if (started && !closing) {
        Player::handleEvent(event);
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
        const float* presses = record + 1 + Gamepads::kButtonCount;
        std::copy_n(record + 1, Gamepads::kButtonCount, target.buttons.begin());
        std::transform(presses, presses + Gamepads::kButtonCount, target.presses.begin(), [](float count) { return static_cast<std::uint32_t>(count); });
        std::copy_n(presses + Gamepads::kButtonCount, Gamepads::kAxisCount, target.axes.begin());
    }

    gamepads.update(gamepadRecords);
}

// The animation frames of the worker pace the frames while the page shows, which the frame rate of the app thins out, and timers pace them while it hides.
void Runtime::updateTiming() {
    if (!hidden) {
        emscripten_set_main_loop_timing(EM_TIMING_RAF, 1);
        return;
    }

    const int target = frameRate;
    const int rate = target > 0 ? std::min(target, kHiddenRate) : kHiddenRate;
    emscripten_set_main_loop_timing(EM_TIMING_SETTIMEOUT, 1000 / rate);
}

void Runtime::quit() noexcept {
    emscripten_cancel_main_loop();

    if (started) {
        started = false;
        Player::cleanup();
    }

    // The worker plays on after the entry returned, so the process ends with the runtime that the page disposes of.
    Player::shutdownProcess();
    platform::Process::getCurrent().setWindow(nullptr);
    window.close();
    platform::Process::getCurrent().getCapabilities().get<Layer>().running = nullptr;
}

} // namespace haylen::platform::worker

extern "C" {

// The input that the page reads over the canvas: a key by its `code`, a change of the mouse with the button that changed, a change of a finger or of a pen that touches, as began, moved, ended and cancelled, a change of a pen that hovers, as entered, moved and left, and a scroll, with positions and movements in CSS pixels of the canvas box, the modifiers as the bits of shift, control, alt and the super key and the moment of the event in milliseconds of the clock that the page and the worker share. A pen comes with its pressure, its tilts and the turn of its barrel as pointer events report them.
EMSCRIPTEN_KEEPALIVE void haylen_worker_key(const char* code, int down, int repeat, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveKey(code, down != 0, repeat != 0, modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_mouse(int change, int button, float x, float y, float movementX, float movementY, int modifiers, double moment) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveMouse(static_cast<haylen::platform::worker::Events::Mouse>(change), button, {x, y}, {movementX, movementY}, modifiers, moment); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_touch(double id, int phase, float x, float y, int modifiers, int pen, float pressure, float tiltX, float tiltY, float twist, double moment) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveTouch(static_cast<std::uint64_t>(id), static_cast<haylen::platform::Touches::Phase>(phase), {x, y}, modifiers, pen != 0 ? std::optional(haylen::platform::worker::Events::readPen(pressure, {tiltX, tiltY}, twist)) : std::nullopt, moment); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_hover(int change, float x, float y, int modifiers, float pressure, float tiltX, float tiltY, float twist, double moment) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveHover(static_cast<haylen::platform::worker::Events::Hover>(change), {x, y}, modifiers, haylen::platform::worker::Events::readPen(pressure, {tiltX, tiltY}, twist), moment); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_scroll(float x, float y, int precise, int modifiers, double moment) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveScroll({x, y}, precise != 0, modifiers, moment); });
}

// The changes of the window are those of `Runtime::Change`, in its order.
EMSCRIPTEN_KEEPALIVE void haylen_worker_change(int change) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::receiveChange(static_cast<haylen::platform::worker::Runtime::Change>(change)); });
}

EMSCRIPTEN_KEEPALIVE void haylen_worker_visibility(int visible) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::worker::Runtime::setPageVisible(visible != 0); });
}
}
