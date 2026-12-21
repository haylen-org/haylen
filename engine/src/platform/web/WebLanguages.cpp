#include "platform/web/WebLanguages.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "platform/Process.hpp"

// clang-format off
EM_JS(char*, haylen_js_languages, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.languages());
});
// clang-format on

namespace haylen::platform {

WebLanguages::WebLanguages() : WebSystemObserver("languages") {}

void WebLanguages::observe() {
    char* text = haylen_js_languages();
    const std::string languages(text);
    std::free(text);
    report(languages);
    WebSystemObserver::observe();
}

void WebLanguages::report(std::string_view json) {
    std::vector<std::string> languages;
    try {
        languages = core::Json::parse(json).get<std::vector<std::string>>();
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, json, "The list of languages that the page reported"));
    }

    Process::getCurrent().getSystemState().reportLanguages(languages);
}

} // namespace haylen::platform
