#include "runtime/android/FrameTransactions.hpp"

#include <android/data_space.h>
#include <android/hardware_buffer.h>
#include <android/native_window.h>
#include <android/surface_control_jni.h>
#include <unistd.h>

#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::android {

FrameTransactions::FrameTransactions(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass transactions = jni->findClass("dev/haylen/HaylenFrameTransactions");
    availableMethod = jni->findMethod(transactions, "isAvailable", "()Z");
    beginMethod = jni->findMethod(transactions, "begin", "(IIIIZ)Landroid/view/SurfaceControl$Transaction;");
    childMethod = jni->findMethod(transactions, "child", "()Landroid/view/SurfaceControl;");
    hideMethod = jni->findMethod(transactions, "hide", "()V");
}

// The transactions of a `SurfaceControl` that Java hands over came with Android 14, after the oldest version the engine runs on, so the engine links them weakly and presents through the swapchain alone before it.
bool FrameTransactions::isAvailable() const {
    if (__builtin_available(android 34, *)) {
        return jni->callBoolean(availableMethod).value_or(false);
    }

    return false;
}

// A new listener holds buffers of its own, so the buffer that the child shows and the transactions on their way belong to none of them.
void FrameTransactions::listen(Listener* value) noexcept {
    const std::scoped_lock guard(lock);
    listener = value;
    ++listening;
    shownId.reset();
    committed = true;
}

void FrameTransactions::present(const Frame& frame) {
    if (__builtin_available(android 34, *)) {
        JNIEnv& env = jni->getEnv();
        const bool turned = (frame.turns & 1) != 0;
        const int windowWidth = turned ? frame.height : frame.width;
        const int windowHeight = turned ? frame.width : frame.height;
        const JavaLocalRef<jobject> transaction = jni->callObject(beginMethod, {{.i = windowWidth}, {.i = windowHeight}, {.i = toTransform(frame.turns)}, {.i = toDataSpace(frame.colorSpace)}, {.z = Jni::toBoolean(frame.opaque)}});
        const JavaLocalRef<jobject> child = jni->callObject(childMethod);

        // A window without a surface shows nothing, so the buffer is free once the GPU drew it.
        if (transaction.get() == nullptr || child.get() == nullptr) {
            const std::scoped_lock guard(lock);
            if (listener != nullptr) {
                listener->released(frame.id, frame.fence);
            } else if (frame.fence >= 0) {
                close(frame.fence);
            }

            return;
        }

        ASurfaceTransaction* native = ASurfaceTransaction_fromJava(&env, transaction.get());
        ASurfaceControl* control = ASurfaceControl_fromJava(&env, child.get());
        ASurfaceTransaction_setBuffer(native, control, static_cast<AHardwareBuffer*>(frame.buffer), frame.fence);

        Record* record = nullptr;
        {
            const std::scoped_lock guard(lock);
            record = &records[nextRecord];
            nextRecord = (nextRecord + 1) % records.size();

            // A transaction that the compositor never finished, such as one of a window that went, keeps its child until its record comes round again.
            if (record->child != nullptr) {
                ASurfaceControl_release(record->child);
            }

            *record = {.owner = this, .child = control, .replaced = shownId, .listening = listening};
            committed = false;
        }

        ASurfaceTransaction_setOnCommit(native, record, &FrameTransactions::onCommit);
        ASurfaceTransaction_setOnComplete(native, record, &FrameTransactions::onComplete);
        shown = true;
        shownId = frame.id;
        return;
    }

    if (frame.fence >= 0) {
        close(frame.fence);
    }
}

// The hide joins the next frame of the surface once the compositor showed the child, and a child that the compositor has not shown yet keeps the frames on the transactions, so no hide ever comes before its show.
bool FrameTransactions::preparePlainPresent() {
    if (!shown) {
        return true;
    }

    if (!committed.load()) {
        return false;
    }

    jni->call(hideMethod);
    shown = false;
    return true;
}

void FrameTransactions::onCommit(void* context, ASurfaceTransactionStats*) {
    BoundaryGuard::run(__func__, [&] { static_cast<Record*>(context)->owner->hearCommit(); });
}

void FrameTransactions::onComplete(void* context, ASurfaceTransactionStats* stats) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto* record = static_cast<Record*>(context);
        record->owner->hearComplete(*record, *stats);
    });
    // clang-format on
}

void FrameTransactions::hearCommit() noexcept {
    const std::scoped_lock guard(lock);
    committed = true;
    if (listener != nullptr) {
        listener->committed();
    }
}

// The compositor reports the fence of the buffer that the transaction replaced on the child, which it shows no longer once the fence signals.
void FrameTransactions::hearComplete(Record& record, ASurfaceTransactionStats& stats) {
    if (__builtin_available(android 34, *)) {
        const std::scoped_lock guard(lock);
        if (record.child == nullptr) {
            return;
        }

        ASurfaceControl** controls = nullptr;
        std::size_t count = 0;
        ASurfaceTransactionStats_getASurfaceControls(&stats, &controls, &count);
        int fence = -1;
        for (std::size_t index = 0; index < count; ++index) {
            if (controls[index] == record.child) {
                fence = ASurfaceTransactionStats_getPreviousReleaseFenceFd(&stats, record.child);
            }
        }

        ASurfaceTransactionStats_releaseASurfaceControls(controls);
        ASurfaceControl_release(std::exchange(record.child, nullptr));
        release(record, fence);
    }
}

// The buffer goes back to the listener that handed it over, and a fence that no listener takes closes.
void FrameTransactions::release(const Record& record, int fence) noexcept {
    if (record.replaced && record.listening == listening && listener != nullptr) {
        listener->released(*record.replaced, fence);
        return;
    }

    if (fence >= 0) {
        close(fence);
    }
}

// The window shows the buffer with the inverse of the turn that the device drew it with, as the swapchain of Vulkan does with its images, while the device of OpenGL ES draws it unturned.
std::int32_t FrameTransactions::toTransform(int turns) noexcept {
    switch (turns & 3) {
    case 1:
        return ANATIVEWINDOW_TRANSFORM_ROTATE_270;
    case 2:
        return ANATIVEWINDOW_TRANSFORM_ROTATE_180;
    case 3:
        return ANATIVEWINDOW_TRANSFORM_ROTATE_90;
    default:
        return ANATIVEWINDOW_TRANSFORM_IDENTITY;
    }
}

std::int32_t FrameTransactions::toDataSpace(ColorSpace space) noexcept {
    switch (space) {
    case ColorSpace::DisplayP3:
        return ADATASPACE_DISPLAY_P3;
    case ColorSpace::ExtendedLinearSrgb:
        return ADATASPACE_SCRGB_LINEAR;
    case ColorSpace::Srgb:
        break;
    }

    return ADATASPACE_SRGB;
}

} // namespace haylen::platform::android
