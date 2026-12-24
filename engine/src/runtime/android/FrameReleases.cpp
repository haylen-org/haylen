#include "runtime/android/FrameReleases.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::android {

FrameReleases::FrameReleases(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass stream = jni->findClass("dev/haylen/HaylenRuntimeVideoStream");
    releasedMethod = jni->findMethod(stream, "released", "(Ljava/lang/Runnable;)V");
}

core::InplaceFunction<void()> FrameReleases::makeRelease(JNIEnv& env, jobject released, AHardwareBuffer* buffer) {
    const jobject kept = env.NewGlobalRef(released);
    if (kept == nullptr) {
        throw std::runtime_error("Java refused to keep the release of a video frame.");
    }

    return [this, kept, buffer]() { run(kept, buffer); };
}

// The release runs where the engine lets go of the buffer, so a failure of Java reaches the log of the engine and never the code that let go of it.
void FrameReleases::run(jobject released, AHardwareBuffer* buffer) noexcept {
    // clang-format off
    BoundaryGuard::run("HaylenVideoStream.released", [&] {
        static_cast<void>(jni->call(releasedMethod, {{.l = released}}));
        jni->getEnv().DeleteGlobalRef(released);
    });
    // clang-format on
    AHardwareBuffer_release(buffer);
}

} // namespace haylen::platform::android
