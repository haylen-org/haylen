#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "platform/android/AndroidJni.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// The platform bridge of Android, `dev.haylen.HaylenBridge`, which hands the calls of the app to the handlers that the app and its plugins registered in Java and hears their answers and events through the bridge relay. Java keeps the handlers and the events that come before the native library loads, since an app registers its handlers when its process starts.
class AndroidBridge final {
  public:
    explicit AndroidBridge(std::shared_ptr<AndroidJni> value);

    // Hands the bridge relay the events that Java kept until the library loaded, once the process started. Throws `std::runtime_error` when Java fails.
    void attach();

    // Hands a call to the Java handler registry with the byte buffers of its parameters as byte arrays, and the registry answers through the bridge relay. A call that the registry never took fails at once.
    void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    // Tells the Java handler of a call that the app gave it up.
    void cancel(std::uint64_t id);

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method dispatchMethod;
    AndroidJni::Method cancelMethod;
    AndroidJni::Method attachMethod;
};

} // namespace haylen::platform
