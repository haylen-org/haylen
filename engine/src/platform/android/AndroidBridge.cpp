#include "platform/android/AndroidBridge.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Json.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

AndroidBridge::AndroidBridge(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass bridge = jni->findClass("dev/haylen/HaylenBridge");
    dispatchMethod = jni->findMethod(bridge, "dispatch", "(J[B[B[[B[J)V");
    cancelMethod = jni->findMethod(bridge, "cancel", "(J)V");
    attachMethod = jni->findMethod(bridge, "attachNative", "()V");
}

void AndroidBridge::attach() {
    if (!jni->call(attachMethod)) {
        throw std::runtime_error("The bridge of the app could not hand over the events of its plugins, so the engine cannot start.");
    }
}

void AndroidBridge::dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    JNIEnv& env = jni->getEnv();
    bool taken = false;
    {
        const JavaLocalRef methodBytes = AndroidJni::toBytes(env, method);
        const JavaLocalRef paramsBytes = AndroidJni::toBytes(env, paramsJson);
        const JavaLocalRef arrays = jni->toByteArrays(env, buffers);
        const JavaLocalRef handles = AndroidJni::toViewHandles(env, views);
        taken = jni->call(dispatchMethod, {{.j = static_cast<jlong>(id)}, {.l = methodBytes.get()}, {.l = paramsBytes.get()}, {.l = arrays.get()}, {.l = handles.get()}});
    }

    if (!taken) {
        const std::string message = "The call \"" + std::string(method) + "\" failed, because its Android code threw an exception, whose stack logcat shows under the tag \"System.err\".";
        Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(id, false, core::Json{{"message", message}, {"code", "exception"}}.dump());
    }
}

void AndroidBridge::cancel(std::uint64_t id) {
    jni->call(cancelMethod, {{.j = static_cast<jlong>(id)}});
}

} // namespace haylen::platform
