#include "platform/linux/LinuxLanguagesReader.hpp"

#include <algorithm>
#include <utility>

namespace haylen::platform {

std::string LinuxLanguagesReader::toLanguageTag(std::string_view locale) {
    std::string tag(locale.substr(0, locale.find_first_of(".@")));
    if (tag == "C" || tag == "POSIX") {
        return {};
    }

    std::ranges::replace(tag, '_', '-');
    return tag;
}

std::vector<std::string> LinuxLanguagesReader::read(std::string_view language, std::string_view all, std::string_view messages, std::string_view lang) {
    std::string_view locale = lang;
    if (!all.empty()) {
        locale = all;
    } else if (!messages.empty()) {
        locale = messages;
    }

    std::vector<std::string> tags;
    if (toLanguageTag(locale).empty()) {
        return tags;
    }

    for (std::size_t start = 0; start <= language.size();) {
        const std::size_t end = std::min(language.find(':', start), language.size());
        addLanguage(tags, language.substr(start, end - start));
        start = end + 1;
    }

    addLanguage(tags, locale);
    return tags;
}

void LinuxLanguagesReader::addLanguage(std::vector<std::string>& tags, std::string_view locale) {
    std::string tag = toLanguageTag(locale);
    if (!tag.empty() && std::ranges::find(tags, tag) == tags.end()) {
        tags.push_back(std::move(tag));
    }
}

} // namespace haylen::platform
