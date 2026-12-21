#include "runtime/android/Screens.hpp"

#include <utility>

#include "haylen/core/Json.hpp"
#include "platform/ScreenRelay.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::android {

Screens::Screens(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass screens = jni->findClass("dev/haylen/HaylenScreens");
    openMethod = jni->findMethod(screens, "open", "(J[B[B[B[[B[J[BZ)V");
    cancelMethod = jni->findMethod(screens, "cancel", "(J)V");
}

void Screens::open(const ScreenRequest& request) {
    JNIEnv& env = jni->getEnv();
    bool taken = false;
    {
        const JavaLocalRef plugin = Jni::toBytes(env, request.plugin);
        const JavaLocalRef screen = Jni::toBytes(env, request.screen);
        const JavaLocalRef params = Jni::toBytes(env, request.params.json.dump());
        const JavaLocalRef buffers = jni->toByteArrays(env, request.params.buffers);
        const JavaLocalRef handles = Jni::toViewHandles(env, request.params.views);
        const JavaLocalRef state = Jni::toBytes(env, request.state.dump());
        taken = jni->call(openMethod, {{.j = static_cast<jlong>(request.id)}, {.l = plugin.get()}, {.l = screen.get()}, {.l = params.get()}, {.l = buffers.get()}, {.l = handles.get()}, {.l = state.get()}, {.z = Jni::toBoolean(request.opaque)}});
    }

    if (!taken) {
        Process::getCurrent().getNativeReplies().getScreenRelay().finish(request.id, false, core::Json{{"message", "The screen \"" + request.plugin + "." + request.screen + "\" failed, because its Android code threw an exception, whose stack logcat shows under the tag \"System.err\"."}, {"code", "exception"}}.dump());
    }
}

void Screens::cancel(std::uint64_t id) {
    jni->call(cancelMethod, {{.j = static_cast<jlong>(id)}});
}

} // namespace haylen::platform::android
