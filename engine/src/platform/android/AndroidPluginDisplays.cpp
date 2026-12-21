#include "platform/android/AndroidPluginDisplays.hpp"

#include <android/native_window_jni.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/Displays.hpp"
#include "platform/Process.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

AndroidPluginDisplays::AndroidPluginDisplays(std::shared_ptr<AndroidRuntime> frames, std::shared_ptr<AndroidOutputs> windows) : runtime(std::move(frames)), outputs(std::move(windows)) {}

// The window holds a reference of its own to the surface, which the display keeps until it goes.
void AndroidPluginDisplays::add(JNIEnv& env, std::string id, std::string plugin, std::string title, jobject surface, int width, int height, float density) {
    const std::scoped_lock lock(mutex);
    if (entries.contains(id)) {
        throw std::invalid_argument("The display \"" + id + "\" exists already, so the plugin adds it once.");
    }

    const math::Rect2D bounds{0.0F, 0.0F, static_cast<float>(width) / density, static_cast<float>(height) / density};
    Entry entry{.window = ANativeWindow_fromSurface(&env, surface), .display = {.id = id, .name = std::move(title), .bounds = bounds, .workArea = bounds, .scale = density}, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}};
    entry.display.plugin = std::move(plugin);
    gpu::Surface native{.kind = gpu::Surface::Kind::Android, .window = entry.window, .size = entry.size};

    // clang-format off
    runtime->runOnFrameThread([display = entry.display, native] {
        Process::getCurrent().getProvidedDisplays().add(display, native);
        Process::getCurrent().getProvidedDisplays().setForeground(display.id, true);
    });
    // clang-format on
    entries.emplace(std::move(id), std::move(entry));
}

void AndroidPluginDisplays::setWorkArea(std::string_view id, const math::Rect2D& pixels) {
    const std::scoped_lock lock(mutex);
    Entry& entry = find(id);
    const float density = entry.display.scale;
    entry.display.workArea = {pixels.x / density, pixels.y / density, pixels.width / density, pixels.height / density};
    update(entry);
}

void AndroidPluginDisplays::setAppearance(std::string_view id, int appearance) {
    const std::scoped_lock lock(mutex);
    Entry& entry = find(id);
    entry.display.appearance = appearance == 0 ? std::nullopt : std::optional(appearance == 2 ? Theme::Dark : Theme::Light);
    update(entry);
}

void AndroidPluginDisplays::setForeground(std::string_view id, bool value) {
    const std::scoped_lock lock(mutex);
    const Entry& entry = find(id);
    runtime->runOnFrameThread([kept = entry.display.id, value] { Process::getCurrent().getProvidedDisplays().setForeground(kept, value); });
}

void AndroidPluginDisplays::postScroll(std::string_view id, float x, float y, int phase) {
    const std::scoped_lock lock(mutex);
    const Entry& entry = find(id);
    const Event event{.type = Event::Type::MouseScroll, .scroll = {x, y}, .preciseScroll = true, .scrollPhase = static_cast<Event::ScrollPhase>(phase)};
    runtime->runOnFrameThread([kept = entry.display.id, event] { Process::getCurrent().getProvidedDisplays().postInput(kept, event); });
}

void AndroidPluginDisplays::postKey(std::string_view id, std::string_view key, bool pressed) {
    const std::optional<input::Key> found = core::EnumNames<input::Key>::fromName(key);
    if (!found) {
        throw std::invalid_argument("The key \"" + std::string(key) + "\" of the display \"" + std::string(id) + "\" is no key of the engine. Name a key as the scripts name it, such as \"up\" or \"enter\".");
    }

    const std::scoped_lock lock(mutex);
    const Entry& entry = find(id);
    const Event event{.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = *found};
    runtime->runOnFrameThread([kept = entry.display.id, event] { Process::getCurrent().getProvidedDisplays().postInput(kept, event); });
}

// The frame thread removes the display and retires its window, which the frame after it lets go of once the output let go of its surface, and the caller waits for it.
void AndroidPluginDisplays::remove(std::string_view id) {
    Entry gone;
    {
        const std::scoped_lock lock(mutex);
        const auto found = entries.find(std::string(id));
        if (found == entries.end()) {
            return;
        }

        gone = std::move(found->second);
        entries.erase(found);
    }

    auto retired = std::make_shared<std::uint64_t>(0);
    // clang-format off
    const std::uint64_t sequence = runtime->runOnFrameThread([windows = outputs, kept = std::string(id), window = gone.window, retired] {
        Process::getCurrent().getProvidedDisplays().remove(kept);
        *retired = windows->retireWindow(window);
    });
    // clang-format on
    if (sequence == 0) {
        return;
    }

    runtime->waitHandled(sequence);
    if (*retired != 0 && !outputs->waitReleased(*retired)) {
        core::Log::warning("The display \"{}\" lost its surface before a frame let go of it.", id);
    }
}

AndroidPluginDisplays::Entry& AndroidPluginDisplays::find(std::string_view id) {
    const auto found = entries.find(std::string(id));
    if (found == entries.end()) {
        throw std::invalid_argument("The plugin has no display \"" + std::string(id) + "\". It changes only the displays it added and did not remove.");
    }

    return found->second;
}

void AndroidPluginDisplays::update(const Entry& entry) const {
    runtime->runOnFrameThread([display = entry.display, size = entry.size] { Process::getCurrent().getProvidedDisplays().update(display, size); });
}

} // namespace haylen::platform
