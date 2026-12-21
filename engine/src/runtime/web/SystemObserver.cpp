#include "runtime/web/SystemObserver.hpp"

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

namespace haylen::platform::web {

SystemObserver::SystemObserver(std::string value) : name(std::move(value)) {}

void SystemObserver::observe() {
    haylen_js_follow_system(name.c_str());
}

void SystemObserver::stop() {
    haylen_js_stop_system(name.c_str());
}

} // namespace haylen::platform::web
