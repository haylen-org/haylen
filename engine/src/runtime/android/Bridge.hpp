#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "runtime/android/Jni.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform::android {

// The platform bridge of Android, `dev.haylen.HaylenBridge`, which hands the calls of the app to the handlers that the plugins added in Java, hands the events of the engine to their listeners and hears their answers and events through the bridge relay. Java keeps the handlers, the listeners and the events that come before the native library loads, since the plugins add their handlers and listeners when the process starts.
class Bridge final {
  public:
    explicit Bridge(std::shared_ptr<Jni> value);

    // Hands the bridge relay the events that Java kept until the library loaded, once the process started. Throws `std::runtime_error` when Java fails.
    void attach();

    // Hands a call to the Java handler registry with the byte buffers of its parameters as byte arrays, and the registry answers through the bridge relay. A call that the registry never took fails at once.
    void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    // Tells the Java handler of a call that the app gave it up.
    void cancel(std::uint64_t id);

    // Hands an event of the engine that a plugin listens to, with its fields as JSON, to the Java listeners of the event.
    void deliver(std::string_view event, std::string_view payloadJson);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method dispatchMethod;
    Jni::Method cancelMethod;
    Jni::Method attachMethod;
    Jni::Method deliverMethod;
};

} // namespace haylen::platform::android
