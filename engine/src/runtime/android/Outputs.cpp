#include "runtime/android/Outputs.hpp"

#include <android/native_window_jni.h>

#include <algorithm>
#include <exception>
#include <string>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::android {

Outputs::Outputs(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass outputs = jni->findClass("dev/haylen/HaylenOutputs");
    openMethod = jni->findMethod(outputs, "open", "(II[B)V");
    closeMethod = jni->findMethod(outputs, "close", "(I)V");
}

void Outputs::open(std::uint32_t number, std::string_view display, const Output::Options& options) {
    {
        const std::scoped_lock lock(mutex);
        entries[number] = {};
    }

    // The ids of the displays of Android are the numbers that the display manager gives them, and a presentation that Java never took ends its output.
    JNIEnv& env = jni->getEnv();
    const auto displayNumber = static_cast<jint>(std::stoi(std::string(display)));
    bool taken = false;
    {
        const JavaLocalRef title = Jni::toBytes(env, options.title);
        taken = jni->call(openMethod, {{.i = static_cast<jint>(number)}, {.i = displayNumber}, {.l = title.get()}});
    }

    if (!taken) {
        receiveEnding(number, Output::Ending::Unsupported, "The activity could not open the presentation of the output.");
    }
}

// The engine let go of the surface before it closes the output, so the window goes at the end of the frame, or at once between frames, such as when the app stops or goes to the background, where no frame may follow.
void Outputs::close(std::uint32_t number) {
    {
        const std::scoped_lock lock(mutex);
        const auto found = entries.find(number);
        if (found == entries.end()) {
            return;
        }

        Retired gone{.window = found->second.window, .drawable = std::move(found->second.drawable)};
        release(gone);
        entries.erase(found);
    }

    if (inFrame) {
        closing.push_back(number);
    } else {
        jni->call(closeMethod, {{.i = static_cast<jint>(number)}});
    }
}

// A window shows the output through the device that draws into it directly, or through a drawable of the EGL context that the report keeps while the window lasts.
OutputReport Outputs::getReport(std::uint32_t number, const Graphics& graphics) {
    const std::scoped_lock lock(mutex);
    const auto found = entries.find(number);
    if (found == entries.end()) {
        return {.ending = Output::Ending::App};
    }

    Entry& entry = found->second;
    if (entry.ending) {
        return {.ending = entry.ending, .reason = entry.reason};
    }

    if (entry.window == nullptr) {
        return {};
    }

    try {
        gpu::Surface surface = entry.drawable != nullptr ? gpu::Surface{.kind = gpu::SurfaceKind::Gl, .gl = entry.drawable.get()} : graphics.describeOutput(*entry.window, entry.width, entry.height, entry.drawable);
        surface.size = {.width = entry.width, .height = entry.height, .windowWidth = entry.width, .windowHeight = entry.height};
        return {.surface = surface, .pixelDensity = entry.scale};
    } catch (const std::exception& error) {
        entry.ending = Output::Ending::Unsupported;
        entry.reason = core::ExceptionText::describe(error);
        return {.ending = entry.ending, .reason = entry.reason};
    }
}

gpu::Surface Outputs::prepareProvided(std::uint32_t number, const gpu::Surface& native, const Graphics& graphics) {
    std::unique_ptr<gpu::GlContext> drawable;
    const gpu::Surface surface = graphics.describeOutput(*static_cast<ANativeWindow*>(native.window), native.size.width, native.size.height, drawable);
    if (drawable != nullptr) {
        providedDrawables[number] = std::move(drawable);
    }

    return surface;
}

void Outputs::releaseProvided(std::uint32_t number) noexcept {
    providedDrawables.erase(number);
}

void Outputs::beginFrame() noexcept {
    inFrame = true;
    const std::scoped_lock lock(mutex);
    frameSequence = retiredSequence;
}

// The frame read the end of every window that went before it began, and the device let go of their surfaces.
void Outputs::endFrame() noexcept {
    inFrame = false;
    {
        const std::scoped_lock lock(mutex);
        const auto settled = std::ranges::partition(retiring, [this](const Retired& retired) { return retired.sequence > frameSequence; });
        for (Retired& retired : settled) {
            release(retired);
        }

        retiring.erase(settled.begin(), settled.end());
        releasedSequence = frameSequence;
    }

    released.notify_all();

    for (const std::uint32_t number : closing) {
        jni->call(closeMethod, {{.i = static_cast<jint>(number)}});
    }

    closing.clear();
}

std::uint64_t Outputs::retireWindow(ANativeWindow* window) {
    const std::scoped_lock lock(mutex);
    if (!Player::isPlaying()) {
        ANativeWindow_release(window);
        return 0;
    }

    retiring.push_back({.sequence = ++retiredSequence, .window = window, .drawable = nullptr});
    return retiredSequence;
}

bool Outputs::waitReleased(std::uint64_t sequence) {
    std::unique_lock lock(mutex);
    return released.wait_for(lock, kReleaseTimeout, [this, sequence] { return releasedSequence >= sequence; });
}

// The window holds a reference of its own, which the entry keeps or lets go of.
void Outputs::receiveSurface(JNIEnv& env, std::uint32_t number, jobject surface, int width, int height, float scale) {
    ANativeWindow* window = surface != nullptr ? ANativeWindow_fromSurface(&env, surface) : nullptr;
    std::unique_lock lock(mutex);
    const auto found = entries.find(number);
    if (found == entries.end()) {
        if (window != nullptr) {
            ANativeWindow_release(window);
        }

        return;
    }

    Entry& entry = found->second;

    if (window == nullptr) {
        if (entry.window == nullptr) {
            return;
        }

        retire(entry);
        const std::uint64_t sequence = retiredSequence;
        Player::postEvent({.type = Event::Type::OutputChanged, .output = number});

        if (!released.wait_for(lock, kReleaseTimeout, [this, sequence] { return releasedSequence >= sequence; })) {
            core::Log::warning("The output {} lost its window before a frame let go of it.", number);
        }

        return;
    }

    if (entry.window == window) {
        ANativeWindow_release(window);
    } else if (entry.window != nullptr) {
        retire(entry);
    }

    entry.window = window;
    entry.width = width;
    entry.height = height;
    entry.scale = scale;
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

void Outputs::receiveEnding(std::uint32_t number, Output::Ending ending, std::string reason) {
    const std::scoped_lock lock(mutex);
    const auto found = entries.find(number);
    if (found == entries.end() || found->second.ending) {
        return;
    }

    found->second.ending = ending;
    found->second.reason = std::move(reason);
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

void Outputs::receiveTouch(JNIEnv& env, std::uint32_t number, jint type, jintArray ids, jfloatArray points, jint changed) {
    std::array<jint, Event::kMaxTouchPoints> touchIds{};
    std::array<jfloat, Event::kMaxTouchPoints * 2> touchPoints{};
    const jsize kept = std::min(env.GetArrayLength(ids), static_cast<jsize>(Event::kMaxTouchPoints));
    env.GetIntArrayRegion(ids, 0, kept, touchIds.data());
    env.GetFloatArrayRegion(points, 0, kept * 2, touchPoints.data());

    Event event{.type = kTouchTypes.at(static_cast<std::size_t>(type)), .output = number};
    event.touchCount = static_cast<std::size_t>(kept);
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        event.touches[index] = {.id = static_cast<std::uint64_t>(touchIds[index]), .position = {touchPoints[index * 2], touchPoints[index * 2 + 1]}, .changed = changed < 0 || static_cast<std::size_t>(changed) == index};
    }

    Player::postEvent(event);
}

void Outputs::retire(Entry& entry) {
    retiring.push_back({.sequence = ++retiredSequence, .window = entry.window, .drawable = std::move(entry.drawable)});
    entry.window = nullptr;
}

void Outputs::release(Retired& retired) noexcept {
    retired.drawable.reset();

    if (retired.window != nullptr) {
        ANativeWindow_release(retired.window);
        retired.window = nullptr;
    }
}

} // namespace haylen::platform::android
