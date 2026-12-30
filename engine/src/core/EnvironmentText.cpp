#include "core/EnvironmentText.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>

namespace haylen::core {

void EnvironmentText::settle(Json& document, std::string_view file) {
    if (document.is_string()) {
        settle(document.get_ref<std::string&>(), file);
        return;
    }

    if (document.is_structured()) {
        for (Json& item : document) {
            settle(item, file);
        }
    }
}

void EnvironmentText::settle(std::string& text, std::string_view file) {
    std::size_t place = text.find(kMark);
    while (place != std::string::npos) {
        if (place == 0 || text[place - 1] != '$') {
            const std::size_t end = text.find('}', place);
            throw std::invalid_argument(std::format("The file \"{}\" reads \"{}\" from the environment of the machine that builds the app, which only the tooling does. Run the app with \"haylen app run\", or build it with \"haylen app build\".", file, text.substr(place, end == std::string::npos ? end : end - place + 1)));
        }

        text.erase(place - 1, 1);
        place = text.find(kMark, place - 1 + kMark.size());
    }
}

} // namespace haylen::core
