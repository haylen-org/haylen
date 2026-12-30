#include "runtime/web/Page.hpp"

#include <emscripten/emscripten.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/Player.hpp"

// clang-format off
EM_JS(double, haylen_js_frame_age, (), {
    return Module.haylenRuntime.frameTimes.takeAge();
});

EM_JS(void, haylen_js_hold_frame_times, (int held), {
    Module.haylenRuntime.frameTimes.hold(held !== 0);
});

EM_JS(void, haylen_js_canvas_pixels, (float* pixels), {
    const values = Module.haylenRuntime.page.canvasPixels();
    for (let index = 0; index < 3; ++index) {
        HEAPF32[(pixels >> 2) + index] = values[index];
    }
});

EM_JS(void, haylen_js_resize_canvas, (int width, int height, int drawableWidth), {
    if (width > 0 && height > 0 && (Module.canvas.width !== width || Module.canvas.height !== height)) {
        Module.canvas.width = width;
        Module.canvas.height = height;
    }

    Module.haylenRuntime.page.setDrawableWidth(drawableWidth);
});

EM_JS(void, haylen_js_end_splash, (float fadeOut), {
    Module.haylenRuntime.endSplash(fadeOut);
});

EM_JS(void, haylen_js_set_fullscreen, (double id, int value, const char* display), {
    Module.haylenRuntime.page.setFullscreen(id, value !== 0, UTF8ToString(display));
});

EM_JS(int, haylen_js_fullscreen, (), {
    return Module.haylenRuntime.page.isFullscreen() ? 1 : 0;
});

EM_JS(void, haylen_js_keep_screen_on, (double id, int value), {
    Module.haylenRuntime.page.keepScreenOn(id, value !== 0);
});

EM_JS(void, haylen_js_lock_pointer, (double id, int value, int raw), {
    Module.haylenRuntime.page.lockPointer(id, value !== 0, raw !== 0);
});

EM_JS(void, haylen_js_write_clipboard, (double id, const char* text), {
    Module.haylenRuntime.page.writeClipboard(id, UTF8ToString(text));
});

EM_JS(void, haylen_js_read_clipboard, (double id), {
    Module.haylenRuntime.page.readClipboard(id);
});

EM_JS(void, haylen_js_read_notice, (double id, const char* file), {
    Module.haylenRuntime.page.readNotice(id, UTF8ToString(file));
});

EM_JS(void, haylen_js_request_every_screen, (double id), {
    Module.haylenRuntime.page.requestEveryScreen(id);
});

EM_JS(void, haylen_js_lock_orientation, (double id, int value), {
    Module.haylenRuntime.page.lockOrientation(id, value);
});

EM_JS(void, haylen_js_end_audio_interruption, (double id), {
    Module.haylenRuntime.page.audio.endInterruption(id);
});

EM_JS(char*, haylen_js_clipboard, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.clipboardText());
});

EM_JS(int, haylen_js_ready_canvas, (const char* api), {
    return Module.haylenRuntime.page.readyCanvas(UTF8ToString(api)) ? 1 : 0;
});

EM_JS(char*, haylen_js_canvas_selector, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.canvasSelector());
});
// clang-format on

namespace haylen::platform::web {

Page::Page(std::function<void(bool raw)> listener) : rawMouseListener(std::move(listener)) {}

bool Page::isFullscreen() noexcept {
    return haylen_js_fullscreen() != 0;
}

bool Page::readyCanvas(gpu::Api api) {
    return haylen_js_ready_canvas(std::string(core::EnumNames<gpu::Api>::name(api)).c_str()) != 0;
}

std::uint64_t Page::takeFrameAge() noexcept {
    return static_cast<std::uint64_t>(haylen_js_frame_age() * 1.0e6);
}

void Page::holdFrameTimes(bool held) noexcept {
    haylen_js_hold_frame_times(held ? 1 : 0);
}

CanvasPixels::Count Page::getCanvasPixels() {
    std::array<float, 3> values{};
    haylen_js_canvas_pixels(values.data());
    return {.width = static_cast<int>(values[0]), .height = static_cast<int>(values[1]), .density = values[2]};
}

void Page::resizeCanvas(const gpu::Surface::Size& size) {
    haylen_js_resize_canvas(size.windowWidth, size.windowHeight, size.width);
}

void Page::setFullscreen(bool value, std::string_view display, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_set_fullscreen(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0, std::string(display).c_str());
}

void Page::setScreenKeptOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_keep_screen_on(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0);
}

void Page::lockPointer(bool value, bool raw, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_lock_pointer(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0, raw ? 1 : 0);
}

void Page::setRawMouse(bool value) const {
    rawMouseListener(value);
}

std::optional<std::string> Page::refuseMouseMode(Window::MouseMode value) {
    if (value != Window::MouseMode::Confined && value != Window::MouseMode::ConfinedHidden) {
        return std::nullopt;
    }

    return std::format("A browser keeps no pointer inside a page, so the mouse cannot take the mode \"{}\".", Window::mouseModeName(value));
}

void Page::writeClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_write_clipboard(awaitGatedCall(withoutText(std::move(callback))), std::string(text).c_str());
}

void Page::readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback) {
    haylen_js_read_clipboard(awaitGatedCall(std::move(callback)));
}

void Page::readNotice(std::string_view file, std::function<void(SystemAnswer answer, std::string text)> callback) {
    haylen_js_read_notice(awaitGatedCall(std::move(callback)), std::string(file).c_str());
}

void Page::requestEveryScreen(std::function<void(SystemAnswer answer)> callback) {
    haylen_js_request_every_screen(awaitGatedCall(withoutText(std::move(callback))));
}

void Page::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_lock_orientation(awaitGatedCall(withoutText(std::move(callback))), static_cast<int>(value));
}

void Page::endAudioInterruption(std::function<void(SystemAnswer answer)> callback) {
    haylen_js_end_audio_interruption(awaitGatedCall(withoutText(std::move(callback))));
}

double Page::awaitGatedCall(GatedCallback callback) {
    const std::uint64_t id = nextGatedCall++;
    gatedCalls.emplace(id, std::move(callback));
    return static_cast<double>(id);
}

Page::GatedCallback Page::withoutText(std::function<void(SystemAnswer answer)> callback) {
    return [callback = std::move(callback)](SystemAnswer answer, std::string) { callback(std::move(answer)); };
}

void Page::answerGatedCall(double id, const char* json) {
    const auto found = gatedCalls.find(static_cast<std::uint64_t>(id));
    if (found == gatedCalls.end()) {
        return;
    }

    const GatedCallback callback = std::move(found->second);
    gatedCalls.erase(found);
    const core::Json value = core::Json::parse(json, nullptr, false);
    const auto text = value.is_object() ? value.find("text") : value.end();
    callback(SystemAnswer::fromJson(value), text != value.end() && text->is_string() ? text->get<std::string>() : std::string());
}

std::string Page::getClipboard() {
    char* text = haylen_js_clipboard();
    std::string result(text);
    std::free(text);
    return result;
}

std::string Page::getCanvasSelector() {
    char* selector = haylen_js_canvas_selector();
    std::string result(selector);
    std::free(selector);
    return result;
}

void Page::endSplashScreen(float fadeOutSeconds) {
    haylen_js_end_splash(fadeOutSeconds);
}

void Page::setVisible(bool visible) {
    Player::handleEvent({.type = visible ? Event::Type::Resumed : Event::Type::Suspended});
}

// The page usually hides before it goes away, which already sent the app to the background, so its files are persisted once more in case anything changed since.
void Page::hide() {
    Player::handleEvent({.type = Event::Type::Suspended});
    RuntimeServices::find<UserDataClient>(Player::getKernel()).persist();
}

} // namespace haylen::platform::web
