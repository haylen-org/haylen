#include "text/SpanDiff.hpp"

#include <algorithm>
#include <string>

namespace haylen::text {

ChangeSet::Change SpanDiff::find(const Document& document, std::size_t begin, std::size_t end, std::string_view edited) {
    const std::string current = document.getText(begin, end);
    const std::size_t shorter = std::min(current.size(), edited.size());

    std::size_t prefix = 0;
    while (prefix < shorter && current[prefix] == edited[prefix]) {
        ++prefix;
    }

    prefix = toBoundary(document, begin + prefix) - begin;

    std::size_t suffix = 0;
    while (suffix < shorter - prefix && current[current.size() - 1 - suffix] == edited[edited.size() - 1 - suffix]) {
        ++suffix;
    }

    // The common end starts on a character of the document, which starts the same character of the edited text, since their bytes are the same from there.
    while (suffix > 0 && !document.isBoundary(end - suffix)) {
        --suffix;
    }

    const std::string_view inserted = edited.substr(prefix, edited.size() - suffix - prefix);
    return {.from = begin + prefix, .to = end - suffix, .text = std::string(inserted)};
}

std::size_t SpanDiff::toBoundary(const Document& document, std::size_t offset) {
    std::size_t at = offset;
    while (at > 0 && !document.isBoundary(at)) {
        --at;
    }

    return at;
}

} // namespace haylen::text
