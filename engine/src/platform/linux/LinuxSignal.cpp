#include "platform/linux/LinuxSignal.hpp"

#include <utility>

#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

bool LinuxSignal::load(void* library) {
    return LinuxGlib::find(library, connectData, "g_signal_connect_data") && LinuxGlib::find(library, disconnectHandler, "g_signal_handler_disconnect") && LinuxGlib::find(library, unrefObject, "g_object_unref");
}

void LinuxSignal::connect(void* value, Reference owner, const char* name, Callback callback, void* data) {
    object = value;
    reference = owner;
    handler = connectData(object, name, callback, data, nullptr, 0);
}

void LinuxSignal::disconnect() {
    void* connected = std::exchange(object, nullptr);
    if (connected == nullptr) {
        return;
    }

    disconnectHandler(connected, std::exchange(handler, 0));
    if (reference == Reference::Owned) {
        unrefObject(connected);
    }
}

} // namespace haylen::platform
