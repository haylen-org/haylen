#include "runtime/linux/Signal.hpp"

#include <utility>

#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

bool Signal::load(void* library) {
    return Glib::find(library, connectData, "g_signal_connect_data") && Glib::find(library, disconnectHandler, "g_signal_handler_disconnect") && Glib::find(library, unrefObject, "g_object_unref");
}

void Signal::connect(void* value, Reference owner, const char* name, Callback callback, void* data) {
    object = value;
    reference = owner;
    handler = connectData(object, name, callback, data, nullptr, 0);
}

void Signal::disconnect() {
    void* connected = std::exchange(object, nullptr);
    if (connected == nullptr) {
        return;
    }

    disconnectHandler(connected, std::exchange(handler, 0));
    if (reference == Reference::Owned) {
        unrefObject(connected);
    }
}

} // namespace haylen::platform::linux
