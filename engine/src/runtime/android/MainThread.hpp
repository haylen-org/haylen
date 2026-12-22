#pragma once

#include <jni.h>

#include <functional>
#include <memory>

#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The main thread of Android, which owns the views of the activity, as `dev.haylen.HaylenMainThread` posts works to its looper for `haylen.platform.MainThread`.
class MainThread final {
  public:
    explicit MainThread(std::shared_ptr<Jni> value);

    // Runs the task on the main thread after the call, in the order of the calls. Throws `std::runtime_error` when Java refuses the work.
    void dispatch(std::function<void()> task);

    // Runs the work whose address the main thread hands back, once.
    static void run(jlong work);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method postMethod;
};

} // namespace haylen::platform::android
