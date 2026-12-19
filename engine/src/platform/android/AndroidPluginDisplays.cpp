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
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

std::mutex& AndroidPluginDisplays::mutex = *new std::mutex();
std::unordered_map<std::string, AndroidPluginDisplays::Entry>& AndroidPluginDisplays::entries = *new std::unordered_map<std::string, Entry>();

// The window holds a reference of its own to the surface, which the display keeps until it goes.
void AndroidPluginDisplays::add(JNIEnv& env, std::string id, std::string plugin, std::string title, jobject surface, int width, int height, float density) {
    const std::scoped_lock lock(mutex);
    if (entries.contains(id)) {
        throw std::invalid_argument("The display \"" + id + "\" exists already, so the plugin adds it once.");
    }

    const math::Rect bounds{0.0F, 0.0F, static_cast<float>(width) / density, static_cast<float>(height) / density};
    Entry entry{.window = ANativeWindow_fromSurface(&env, surface), .display = {.id = id, .name = std::move(title), .bounds = bounds, .workArea = bounds, .scale = density}, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}};
    entry.display.plugin = std::move(plugin);
    gpu::Surface native{.kind = gpu::Surface::Kind::Android, .window = entry.window, .size = entry.size};

    // clang-format off
    AndroidRuntime::get().runOnFrameThread([display = entry.display, native] {
        Displays::add(display, native);
        Displays::setForeground(display.id, true);
    });
    // clang-format on
    entries.emplace(std::move(id), std::move(entry));
}

void AndroidPluginDisplays::setWorkArea(std::string_view id, const math::Rect& pixels) {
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
    AndroidRuntime::get().runOnFrameThread([kept = entry.display.id, value] { Displays::setForeground(kept, value); });
}

void AndroidPluginDisplays::postScroll(std::string_view id, float x, float y, int phase) {
    const std::scoped_lock lock(mutex);
    const Entry& entry = find(id);
    const Event event{.type = Event::Type::MouseScroll, .scroll = {x, y}, .preciseScroll = true, .scrollPhase = static_cast<Event::ScrollPhase>(phase)};
    AndroidRuntime::get().runOnFrameThread([kept = entry.display.id, event] { Displays::postInput(kept, event); });
}

void AndroidPluginDisplays::postKey(std::string_view id, std::string_view key, bool pressed) {
    const std::optional<input::Key> found = core::EnumNames<input::Key>::fromName(key);
    if (!found) {
        throw std::invalid_argument("The key \"" + std::string(key) + "\" of the display \"" + std::string(id) + "\" is no key of the engine. Name a key as the scripts name it, such as \"up\" or \"enter\".");
    }

    const std::scoped_lock lock(mutex);
    const Entry& entry = find(id);
    const Event event{.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = *found};
    AndroidRuntime::get().runOnFrameThread([kept = entry.display.id, event] { Displays::postInput(kept, event); });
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
    const std::uint64_t sequence = AndroidRuntime::get().runOnFrameThread([kept = std::string(id), window = gone.window, retired] {
        Displays::remove(kept);
        *retired = AndroidOutputs::retireWindow(window);
    });
    // clang-format on
    if (sequence == 0) {
        return;
    }

    AndroidRuntime::get().waitHandled(sequence);
    if (*retired != 0 && !AndroidOutputs::waitReleased(*retired)) {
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

void AndroidPluginDisplays::update(const Entry& entry) {
    AndroidRuntime::get().runOnFrameThread([display = entry.display, size = entry.size] { Displays::update(display, size); });
}

} // namespace haylen::platform
