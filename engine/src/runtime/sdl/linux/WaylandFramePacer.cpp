#include "runtime/sdl/linux/WaylandFramePacer.hpp"

#include <dlfcn.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>

#include <SDL3/SDL_properties.h>

#include <algorithm>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/linux/Glib.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl::linux {

void WaylandFramePacer::attach(Runtime& runtime) {
    if (std::unique_ptr<WaylandFramePacer> pacer = create(runtime.getWindow().get())) {
        runtime.setPacer(std::move(pacer));
    }
}

// SDL loaded the library of Wayland when it chose the Wayland driver, so the pacer reaches the same library and the same display without loading another copy.
std::unique_ptr<WaylandFramePacer> WaylandFramePacer::create(SDL_Window* window) {
    if (!WaylandDisplays::isSession()) {
        return nullptr;
    }

    void* handle = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
    wl_proxy* surface = findSurface(window);
    if (handle == nullptr || surface == nullptr) {
        return nullptr;
    }

    Library functions;
    bool complete = true;
    complete = platform::linux::Glib::find(handle, functions.marshal, "wl_proxy_marshal_flags") && complete;
    complete = platform::linux::Glib::find(handle, functions.addListener, "wl_proxy_add_listener") && complete;
    complete = platform::linux::Glib::find(handle, functions.destroy, "wl_proxy_destroy") && complete;
    complete = platform::linux::Glib::find(handle, functions.getVersion, "wl_proxy_get_version") && complete;
    functions.callbackInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_callback_interface"));
    if (!complete || functions.callbackInterface == nullptr) {
        dlclose(handle);
        return nullptr;
    }

    // The library stays loaded while SDL uses it, so the handle that this lookup took goes back at once.
    dlclose(handle);
    return std::unique_ptr<WaylandFramePacer>(new WaylandFramePacer(functions, surface));
}

WaylandFramePacer::WaylandFramePacer(const Library& functions, wl_proxy* windowSurface) : library(functions), surface(windowSurface), wakeType(SDL_RegisterEvents(1)) {}

WaylandFramePacer::~WaylandFramePacer() {
    if (timer != 0) {
        SDL_RemoveTimer(timer);
    }

    if (pending != nullptr) {
        library.destroy(pending);
    }
}

void WaylandFramePacer::setHiddenRate(int framesPerSecond) {
    const int rate = std::max(framesPerSecond, 1);
    if (rate == timerRate) {
        return;
    }

    if (timer != 0) {
        SDL_RemoveTimer(timer);
    }

    timerRate = rate;
    const auto interval = static_cast<std::uint64_t>(SDL_NS_PER_SECOND / rate);
    timer = SDL_AddTimerNS(interval, &WaylandFramePacer::tickTimer, this);
}

void WaylandFramePacer::pace(int, int hiddenRate, bool hidden) {
    setHiddenRate(hiddenRate);
    gate.setSuspended(hidden);
}

void WaylandFramePacer::followScreen() {}

void WaylandFramePacer::followWindow(SDL_Window* window) {
    if (pending != nullptr) {
        library.destroy(std::exchange(pending, nullptr));
        gate.receiveCallback();
    }

    surface = findSurface(window);
}

wl_proxy* WaylandFramePacer::findSurface(SDL_Window* window) noexcept {
    if (window == nullptr) {
        return nullptr;
    }

    return static_cast<wl_proxy*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
}

// The callbacks of the compositor wake the main callbacks too, and their frames are due already.
bool WaylandFramePacer::receiveWake(const SDL_Event& event) {
    if (event.type != wakeType) {
        return false;
    }

    if (event.user.code != kTickCode) {
        return true;
    }

    tickPending.store(false, std::memory_order_relaxed);
    if (gate.tick(getSeconds())) {
        frameDue = true;
    }

    return true;
}

bool WaylandFramePacer::takeFrame() {
    return std::exchange(frameDue, false);
}

// The callbacks carry whole milliseconds of a clock that the compositor names nowhere, so the time that the frame starts is the more exact one.
std::uint64_t WaylandFramePacer::getFrameTime() const {
    return SDL_GetTicksNS();
}

// The callback goes with the next commit of the surface, the one that presents the frame.
bool WaylandFramePacer::beginFrame() {
    if (surface == nullptr || !gate.takePresent(getSeconds())) {
        return false;
    }

    pending = library.marshal(surface, WL_SURFACE_FRAME, library.callbackInterface, library.getVersion(surface), 0, nullptr);
    static constexpr wl_callback_listener kListener{.done = &WaylandFramePacer::receiveCallback};
    library.addListener(pending, reinterpret_cast<void (**)()>(const_cast<wl_callback_listener*>(&kListener)), this);
    return true;
}

// A frame whose window opened again while it played owes its callback to no surface.
void WaylandFramePacer::endFrame(bool presented) {
    if (!presented && pending != nullptr) {
        library.marshal(surface, WL_SURFACE_COMMIT, nullptr, library.getVersion(surface), 0);
    }
}

double WaylandFramePacer::getSeconds() noexcept {
    return static_cast<double>(SDL_GetTicksNS()) / static_cast<double>(SDL_NS_PER_SECOND);
}

void WaylandFramePacer::skipFrame() {
    if (beginFrame()) {
        endFrame(false);
    }
}

void WaylandFramePacer::stop() {}

void WaylandFramePacer::receiveCallback(void* data, wl_callback* callback, std::uint32_t) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& pacer = *static_cast<WaylandFramePacer*>(data);
        pacer.library.destroy(reinterpret_cast<wl_proxy*>(callback));
        pacer.pending = nullptr;
        pacer.gate.receiveCallback();
        pacer.frameDue = true;
        pacer.push(0);
    });
    // clang-format on
}

std::uint64_t WaylandFramePacer::tickTimer(void* data, SDL_TimerID, std::uint64_t interval) {
    // clang-format off
    return BoundaryGuard::run(__func__, interval, [&]() -> std::uint64_t {
        auto& pacer = *static_cast<WaylandFramePacer*>(data);
        if (!pacer.tickPending.exchange(true, std::memory_order_relaxed)) {
            pacer.push(kTickCode);
        }

        return interval;
    });
    // clang-format on
}

// An event that SDL cannot queue leaves the wake to the next callback or tick.
void WaylandFramePacer::push(std::int32_t code) noexcept {
    SDL_Event event{};
    event.type = wakeType;
    event.user.code = code;
    if (!SDL_PushEvent(&event) && code == kTickCode) {
        tickPending.store(false, std::memory_order_relaxed);
    }
}

} // namespace haylen::platform::sdl::linux
