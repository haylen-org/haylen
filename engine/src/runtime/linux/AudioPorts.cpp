#include "runtime/linux/AudioPorts.hpp"

#include <dlfcn.h>

#include <charconv>
#include <cstring>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

AudioPorts::AudioPorts(std::shared_ptr<AudioRoute> value) : route(std::move(value)) {}

// The main loop of the client runs on the main context of GLib, which GIO must have loaded for the frames to run it.
void AudioPorts::observe() {
    if (Process::getCurrent().getCapabilities().get<Glib>().open() == nullptr || !load()) {
        return;
    }

    loop = library.newMainLoop(nullptr);
    if (loop == nullptr) {
        return;
    }

    context = library.newContext(library.getMainLoopApi(loop), "haylen");
    if (context == nullptr) {
        release();
        return;
    }

    library.setStateCallback(context, &AudioPorts::stateChanged, this);
    if (library.connect(context, nullptr, kNoAutospawn, nullptr) < 0) {
        release();
    }
}

void AudioPorts::stop() {
    release();
}

// The libraries stay loaded for the process, since PulseAudio keeps state of the process that only its own end frees.
bool AudioPorts::load() {
    void* client = dlopen("libpulse.so.0", RTLD_NOW | RTLD_LOCAL);
    void* glibLoop = dlopen("libpulse-mainloop-glib.so.0", RTLD_NOW | RTLD_LOCAL);
    if (client == nullptr || glibLoop == nullptr) {
        return false;
    }

    const bool found = Glib::find(client, library.getVersion, "pa_get_library_version") && Glib::find(glibLoop, library.newMainLoop, "pa_glib_mainloop_new") && Glib::find(glibLoop, library.getMainLoopApi, "pa_glib_mainloop_get_api") && Glib::find(glibLoop, library.freeMainLoop, "pa_glib_mainloop_free") && Glib::find(client, library.newContext, "pa_context_new") && Glib::find(client, library.unrefContext, "pa_context_unref") && Glib::find(client, library.connect, "pa_context_connect") && Glib::find(client, library.disconnect, "pa_context_disconnect") && Glib::find(client, library.getState, "pa_context_get_state") && Glib::find(client, library.setStateCallback, "pa_context_set_state_callback") && Glib::find(client, library.setSubscribeCallback, "pa_context_set_subscribe_callback") && Glib::find(client, library.subscribe, "pa_context_subscribe") && Glib::find(client, library.getSinkByName, "pa_context_get_sink_info_by_name") && Glib::find(client, library.unrefOperation, "pa_operation_unref");
    return found && getMajorVersion(library.getVersion()) >= kFirstVersionWithPortKinds;
}

int AudioPorts::getMajorVersion(const char* version) noexcept {
    if (version == nullptr) {
        return 0;
    }

    int major = 0;
    const char* end = version + std::strlen(version);
    std::from_chars(version, end, major);
    return major;
}

// The kind of a Bluetooth port comes from the class that the device announces, so a Bluetooth speaker names itself as one.
AudioRouteClient::Headphones AudioPorts::toHeadphones(std::uint32_t kind) noexcept {
    switch (static_cast<PortKind>(kind)) {
    case PortKind::Headphones:
    case PortKind::Headset:
        return AudioRouteClient::Headphones::Connected;
    case PortKind::Speaker:
    case PortKind::Line:
    case PortKind::Handset:
    case PortKind::Earpiece:
    case PortKind::Spdif:
    case PortKind::Hdmi:
    case PortKind::Tv:
    case PortKind::Portable:
    case PortKind::Handsfree:
    case PortKind::Car:
    case PortKind::Hifi:
        return AudioRouteClient::Headphones::Disconnected;
    }

    return AudioRouteClient::Headphones::Unknown;
}

void AudioPorts::query() {
    finish(library.getSinkByName(context, kDefaultSink, &AudioPorts::sinkFound, this));
}

// An operation that the client could not send is null, and one that it sent answers its callback whether or not the client still holds it.
void AudioPorts::finish(void* operation) noexcept {
    if (operation != nullptr) {
        library.unrefOperation(operation);
    }
}

// A port that changes on the same sink is a move that the audio library does not hear, while a new sink moves the stream of the audio library, which hears it.
void AudioPorts::hear(const Sink& sink) {
    const Port* port = sink.activePort;
    std::string name = sink.name != nullptr ? sink.name : "";
    std::string active = port != nullptr && port->name != nullptr ? port->name : "";
    const bool moved = !sinkName.empty() && name == sinkName && active != portName;
    sinkIndex = sink.index;
    sinkName = std::move(name);
    portName = std::move(active);
    route->report(port != nullptr ? toHeadphones(port->type) : AudioRouteClient::Headphones::Unknown, moved);
}

// A server without a default sink, or that went away, plays nothing that the route can name.
void AudioPorts::forget() {
    sinkName.clear();
    portName.clear();
    route->report(AudioRouteClient::Headphones::Unknown, false);
}

void AudioPorts::release() noexcept {
    if (context != nullptr) {
        library.setStateCallback(context, nullptr, nullptr);
        library.setSubscribeCallback(context, nullptr, nullptr);
        library.disconnect(context);
        library.unrefContext(context);
        context = nullptr;
    }

    if (loop != nullptr) {
        library.freeMainLoop(loop);
        loop = nullptr;
    }
}

void AudioPorts::changeState(void* client) {
    const int state = library.getState(client);
    if (state == kReady) {
        library.setSubscribeCallback(client, &AudioPorts::eventArrived, this);
        finish(library.subscribe(client, kSinkMask | kServerMask, nullptr, nullptr));
        query();
        return;
    }

    if (state == kFailed || state == kTerminated) {
        forget();
    }
}

// The server announces a change of the default sink and every change of a sink, such as its active port, its volume or a new sink, of which only those of the default sink matter.
void AudioPorts::hearEvent(int event, std::uint32_t index) {
    if ((event & kFacilityMask) == kSinkFacility && index != sinkIndex) {
        return;
    }

    query();
}

// The answer ends with a call whose `last` is 1, or negative when the server has no such sink.
void AudioPorts::takeSink(const void* sink, int last) {
    if (last < 0) {
        forget();
        return;
    }

    if (last == 0 && sink != nullptr) {
        hear(*static_cast<const Sink*>(sink));
    }
}

void AudioPorts::stateChanged(void* client, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<AudioPorts*>(data)->changeState(client); });
}

void AudioPorts::eventArrived(void*, int event, std::uint32_t index, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<AudioPorts*>(data)->hearEvent(event, index); });
}

void AudioPorts::sinkFound(void*, const void* sink, int last, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<AudioPorts*>(data)->takeSink(sink, last); });
}

} // namespace haylen::platform::linux
