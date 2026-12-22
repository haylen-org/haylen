#include "runtime/android/MainThread.hpp"

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace haylen::platform::android {

MainThread::MainThread(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass mainThread = jni->findClass("dev/haylen/HaylenMainThread");
    postMethod = jni->findMethod(mainThread, "post", "(J)V");
}

// The address of the work crosses Java as a number, and the main thread takes the work back from it.
void MainThread::dispatch(std::function<void()> task) {
    auto work = std::make_unique<std::function<void()>>(std::move(task));
    const jvalue address{.j = static_cast<jlong>(reinterpret_cast<std::intptr_t>(work.get()))};
    if (!jni->call(postMethod, {address})) {
        throw std::runtime_error("The main thread of Android took no work, so the work of the plugin does not run.");
    }

    static_cast<void>(work.release());
}

void MainThread::run(jlong work) {
    const std::unique_ptr<std::function<void()>> task(reinterpret_cast<std::function<void()>*>(static_cast<std::intptr_t>(work)));
    (*task)();
}

} // namespace haylen::platform::android
