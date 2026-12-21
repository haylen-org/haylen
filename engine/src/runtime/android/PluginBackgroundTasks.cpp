#include "runtime/android/PluginBackgroundTasks.hpp"

#include <utility>

#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Kernel.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::android {

PluginBackgroundTasks::PluginBackgroundTasks(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass backgroundTask = jni->findClass("dev/haylen/HaylenRuntimeBackgroundTask");
    finishedMethod = jni->findMethod(backgroundTask, "finished", "(JZ)V");
}

// The handle names the task to the Java side, which keeps it until the task ends.
jlong PluginBackgroundTasks::start(std::string name, float seconds) {
    Player::launchProcess(core::Kernel::Phase::Platform);
    auto started = std::make_unique<Started>();
    const auto handle = reinterpret_cast<jlong>(started.get());
    // clang-format off
    core::BackgroundTasks::Task task{.name = std::move(name), .seconds = seconds, .finish = [this, handle](bool succeeded) {
        jni->call(finishedMethod, {jvalue{.j = handle}, jvalue{.z = Jni::toBoolean(succeeded)}});
    }};
    // clang-format on
    started->task = Player::getKernel().getBackgroundTasks().start(std::move(task), started->owner.getLifetime());
    return reinterpret_cast<jlong>(started.release());
}

// A task that the app finished already stays finished, since the system may take the time back while the app finishes it.
void PluginBackgroundTasks::end(jlong handle) {
    const std::unique_ptr<Started> started(reinterpret_cast<Started*>(handle));
    Player::getKernel().getBackgroundTasks().expire(started->task);
}

} // namespace haylen::platform::android
