#include "platform/web/WebSystemObserver.hpp"

#include <emscripten/emscripten.h>

#include <utility>

// clang-format off
EM_JS(void, haylen_js_follow_system, (const char* report), {
    Module.haylenRuntime.page.device.follow(UTF8ToString(report));
});

EM_JS(void, haylen_js_stop_system, (const char* report), {
    Module.haylenRuntime.page.device.stop(UTF8ToString(report));
});
// clang-format on

namespace haylen::platform {

WebSystemObserver::WebSystemObserver(std::string value) : name(std::move(value)) {}

void WebSystemObserver::observe() {
    haylen_js_follow_system(name.c_str());
}

void WebSystemObserver::stop() {
    haylen_js_stop_system(name.c_str());
}

} // namespace haylen::platform
