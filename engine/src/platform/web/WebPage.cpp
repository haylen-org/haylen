#include "platform/web/WebPage.hpp"

#include <emscripten/emscripten.h>

#include <cstdint>
#include <cstdlib>
#include <format>
#include <string>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"

// clang-format off
EM_JS(void, haylen_js_set_drawable_width, (int width), {
    Module.haylenRuntime.page.setDrawableWidth(width);
});

EM_JS(void, haylen_js_end_splash, (float fadeOut), {
    Module.haylenRuntime.page.reportSplashEnded(fadeOut);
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

EM_JS(void, haylen_js_await_pointer_lock, (double id, int value), {
    Module.haylenRuntime.page.awaitPointerLock(id, value !== 0);
});

EM_JS(void, haylen_js_lock_pointer, (double id, int value), {
    Module.haylenRuntime.page.lockPointer(id, value !== 0);
});

EM_JS(void, haylen_js_write_clipboard, (double id, const char* text), {
    Module.haylenRuntime.page.writeClipboard(id, UTF8ToString(text));
});

EM_JS(void, haylen_js_read_clipboard, (double id), {
    Module.haylenRuntime.page.readClipboard(id);
});

EM_JS(void, haylen_js_request_every_screen, (double id), {
    Module.haylenRuntime.page.requestEveryScreen(id);
});

EM_JS(void, haylen_js_lock_orientation, (double id, int value), {
    Module.haylenRuntime.page.lockOrientation(id, value);
});

EM_JS(char*, haylen_js_clipboard, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.clipboardText());
});

EM_JS(char*, haylen_js_canvas_selector, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.canvasSelector());
});
// clang-format on

namespace haylen::platform {

bool WebPage::isFullscreen() noexcept {
    return haylen_js_fullscreen() != 0;
}

void WebPage::setDrawableWidth(int width) {
    haylen_js_set_drawable_width(width);
}

void WebPage::setFullscreen(bool value, std::string_view display, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_set_fullscreen(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0, std::string(display).c_str());
}

void WebPage::setScreenKeptOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_keep_screen_on(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0);
}

void WebPage::awaitPointerLock(bool value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_await_pointer_lock(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0);
}

void WebPage::lockPointer(bool value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_lock_pointer(awaitGatedCall(withoutText(std::move(callback))), value ? 1 : 0);
}

std::optional<std::string> WebPage::refuseMouseMode(Window::MouseMode value) {
    if (value != Window::MouseMode::Confined && value != Window::MouseMode::ConfinedHidden) {
        return std::nullopt;
    }

    return std::format("A browser keeps no pointer inside a page, so the mouse cannot take the mode \"{}\".", Window::mouseModeName(value));
}

void WebPage::setClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_write_clipboard(awaitGatedCall(withoutText(std::move(callback))), std::string(text).c_str());
}

void WebPage::readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback) {
    haylen_js_read_clipboard(awaitGatedCall(std::move(callback)));
}

void WebPage::requestEveryScreen(std::function<void(SystemAnswer answer)> callback) {
    haylen_js_request_every_screen(awaitGatedCall(withoutText(std::move(callback))));
}

void WebPage::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    haylen_js_lock_orientation(awaitGatedCall(withoutText(std::move(callback))), static_cast<int>(value));
}

double WebPage::awaitGatedCall(GatedCallback callback) {
    const std::uint64_t id = nextGatedCall++;
    gatedCalls.emplace(id, std::move(callback));
    return static_cast<double>(id);
}

WebPage::GatedCallback WebPage::withoutText(std::function<void(SystemAnswer answer)> callback) {
    return [callback = std::move(callback)](SystemAnswer answer, std::string) { callback(std::move(answer)); };
}

void WebPage::answerGatedCall(double id, const char* json) {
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

std::string WebPage::getClipboard() {
    char* text = haylen_js_clipboard();
    std::string result(text);
    std::free(text);
    return result;
}

std::string WebPage::getCanvasSelector() {
    char* selector = haylen_js_canvas_selector();
    std::string result(selector);
    std::free(selector);
    return result;
}

void WebPage::endSplashScreen(float fadeOutSeconds) {
    haylen_js_end_splash(fadeOutSeconds);
}

void WebPage::setVisible(bool visible) {
    Player::handleEvent({.type = visible ? Event::Type::Resumed : Event::Type::Suspended});
}

// The page usually hides before it goes away, which already sent the app to the background, so its files are persisted once more in case anything changed since.
void WebPage::hide() {
    Player::handleEvent({.type = Event::Type::Suspended});
    RuntimeServices::find<UserDataClient>(Player::getKernel()).persist();
}

} // namespace haylen::platform
