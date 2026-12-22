#pragma once

#include <android/hardware_buffer.h>
#include <jni.h>

#include <memory>

#include "haylen/core/InplaceFunction.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The runnables through which Android plugins hear that the engine let go of the hardware buffer of a video frame, which `HaylenRuntimeVideoStream.released` runs on the thread that lets go of it, once the GPU read the buffer last.
class FrameReleases final {
  public:
    explicit FrameReleases(std::shared_ptr<Jni> value);

    // The release of a frame of the buffer, which runs the runnable once and then lets go of the reference of the buffer that the engine took. Throws `std::runtime_error` when Java refuses a reference of the runnable.
    [[nodiscard]] core::InplaceFunction<void()> makeRelease(JNIEnv& env, jobject released, AHardwareBuffer* buffer);

  private:
    void run(jobject released, AHardwareBuffer* buffer) noexcept;

    std::shared_ptr<Jni> jni;
    Jni::Method releasedMethod;
};

} // namespace haylen::platform::android
