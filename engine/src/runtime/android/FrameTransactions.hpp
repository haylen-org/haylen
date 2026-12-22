#pragma once

#include <android/surface_control.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

#include "haylen/gpu/WindowTransactions.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The transactions of the window of the activity from Android 14 on, through which the devices of Vulkan and OpenGL ES show the frames that move native views in the frame that moves them. Each such frame is the buffer of a child of the `SurfaceControl` of the surface of the app, which `dev.haylen.HaylenFrameTransactions` keeps, and its transaction reaches the main thread with the calls of the native views of the frame, which apply it with the draw that moves the views. The next frame of the surface hides the child again in the frame that it shows. The compositor tells from its own threads when it showed a transaction and let go of the buffer before it.
class FrameTransactions final : public gpu::WindowTransactions {
  public:
    explicit FrameTransactions(std::shared_ptr<Jni> value);

    [[nodiscard]] bool isAvailable() const override;
    void listen(Listener* value) noexcept override;

    [[nodiscard]] bool isCommitted() const noexcept override {
        return committed.load();
    }

    void present(const Frame& frame) override;
    [[nodiscard]] bool preparePlainPresent() override;

  private:
    // The transactions that the compositor has not finished, each with the child it shows, the id of the buffer that it replaces, which the compositor lets go of once it finished, and the listener it belongs to, by the count of listeners.
    static constexpr std::size_t kRecords = 4;

    struct Record {
        FrameTransactions* owner = nullptr;
        ASurfaceControl* child = nullptr;
        std::optional<std::uint32_t> replaced;
        std::uint64_t listening = 0;
    };

    static void onCommit(void* context, ASurfaceTransactionStats* stats);
    static void onComplete(void* context, ASurfaceTransactionStats* stats);
    void hearCommit() noexcept;
    void hearComplete(Record& record, ASurfaceTransactionStats& stats);
    void release(const Record& record, int fence) noexcept;

    [[nodiscard]] static std::int32_t toTransform(int turns) noexcept;
    [[nodiscard]] static std::int32_t toDataSpace(ColorSpace space) noexcept;

    std::shared_ptr<Jni> jni;
    Jni::Method availableMethod;
    Jni::Method beginMethod;
    Jni::Method childMethod;
    Jni::Method hideMethod;

    // What the frame thread and the threads of the compositor share.
    mutable std::mutex lock;
    Listener* listener = nullptr;
    std::uint64_t listening = 0;
    std::array<Record, kRecords> records{};
    std::size_t nextRecord = 0;
    std::atomic<bool> committed{true};

    // Whether the child shows a buffer, and the id of the buffer that it shows or takes last, which only the frame thread reaches.
    bool shown = false;
    std::optional<std::uint32_t> shownId;
};

} // namespace haylen::platform::android
