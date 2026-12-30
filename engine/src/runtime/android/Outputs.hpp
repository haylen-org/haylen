#pragma once

#include <android/native_window.h>
#include <jni.h>

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "platform/OutputReport.hpp"
#include "runtime/android/Graphics.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The outputs of the app on the other displays of the device, which `dev.haylen.HaylenOutputs` shows in presentations of the display manager. The UI thread hands over the window of each presentation as it comes, changes and goes, and the frame thread reads it into the report of the output, with another drawable of the EGL context under OpenGL ES. A window that goes waits on the UI thread, within a bound, until the frame that read its end lets go of it, since Android destroys it once the callback returns.
class Outputs final {
  public:
    explicit Outputs(std::shared_ptr<Jni> value);

    // How long the UI thread waits for the frame thread to let go of a window that goes.
    static constexpr std::chrono::seconds kReleaseTimeout{1};

    // Open and close the presentation of an output, from the frame thread. A presentation closes at the end of the frame that closes its output, or at once between frames, so an output that opens on its display in the same frame takes it over, since Android shows one presentation on a display at a time and refuses another one while the one before it leaves.
    void open(std::uint32_t number, std::string_view display, const Output::Options& options);
    void close(std::uint32_t number);

    // The report of an output on the frame thread, which makes the drawable of a new window for the graphics of the activity.
    [[nodiscard]] OutputReport getReport(std::uint32_t number, const Graphics& graphics);

    // Prepares the window of a display of a plugin for the graphics of the activity, through another drawable of the context of OpenGL ES that the output keeps until `releaseProvided`, while a device of Vulkan draws into the window itself. Both run on the frame thread.
    [[nodiscard]] gpu::Surface prepareProvided(std::uint32_t number, const gpu::Surface& native, const Graphics& graphics);
    void releaseProvided(std::uint32_t number) noexcept;

    // Mark the frames of the frame thread, so the windows that went before a frame began are let go of once the frame read their end, and the presentations of the outputs that closed in it leave.
    void beginFrame() noexcept;
    void endFrame() noexcept;

    // Takes a window of a display of a plugin that went, on the frame thread, which the frame after it lets go of once the output on it let go of its surface, and returns the sequence that `waitReleased` waits for on another thread. A window that goes while no app plays is let go of at once, with 0.
    [[nodiscard]] std::uint64_t retireWindow(ANativeWindow* window);
    [[nodiscard]] bool waitReleased(std::uint64_t sequence);

    // Takes the window of the surface of an output, or its end when `surface` is null, from the UI thread.
    void receiveSurface(JNIEnv& env, std::uint32_t number, jobject surface, int width, int height, float scale);
    void receiveEnding(std::uint32_t number, Output::Ending ending, std::string reason);

    // Takes the fingers over an output, with the kind of touch of `kTouchTypes`, the ids of the fingers and their positions in pairs, and the index of the finger that changed or a negative one when all did.
    void receiveTouch(JNIEnv& env, std::uint32_t number, jint type, jintArray ids, jfloatArray points, jint changed);

  private:
    // The kinds of touch that `HaylenOutputs` numbers.
    static constexpr std::array<Event::Type, 4> kTouchTypes{Event::Type::TouchBegan, Event::Type::TouchMoved, Event::Type::TouchEnded, Event::Type::TouchCancelled};

    struct Entry {
        ANativeWindow* window = nullptr;
        int width = 0;
        int height = 0;
        float scale = 1.0F;
        std::unique_ptr<gpu::GlContext> drawable;
        std::optional<Output::Ending> ending;
        std::string reason;
    };

    // A window that went, which the frame thread lets go of once a frame that began after it ended.
    struct Retired {
        std::uint64_t sequence = 0;
        ANativeWindow* window = nullptr;
        std::unique_ptr<gpu::GlContext> drawable;
    };

    void retire(Entry& entry);
    static void release(Retired& retired) noexcept;

    std::shared_ptr<Jni> jni;
    Jni::Method openMethod;
    Jni::Method closeMethod;
    std::mutex mutex;
    std::condition_variable released;
    std::unordered_map<std::uint32_t, Entry> entries;
    std::vector<Retired> retiring;

    // The outputs that closed in the frame that runs, which only the frame thread reads.
    std::vector<std::uint32_t> closing;
    bool inFrame = false;
    std::uint64_t retiredSequence = 0;
    std::uint64_t frameSequence = 0;
    std::uint64_t releasedSequence = 0;
    std::unordered_map<std::uint32_t, std::unique_ptr<gpu::GlContext>> providedDrawables;
};

} // namespace haylen::platform::android
