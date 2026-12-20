#include "support/HttpHead.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace haylen::test {

std::string HttpHead::getMethod(std::string_view head) {
    return std::string(head.substr(0, head.find(' ')));
}

std::string HttpHead::getTarget(std::string_view head) {
    const std::size_t start = head.find(' ') + 1;
    return std::string(head.substr(start, head.find(' ', start) - start));
}

std::optional<std::string> HttpHead::findField(std::string_view head, std::string_view name) {
    const auto lower = [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); };
    std::size_t lineStart = head.find("\r\n");
    while (lineStart != std::string_view::npos) {
        lineStart += 2;
        const std::size_t lineEnd = head.find("\r\n", lineStart);
        const std::string_view line = head.substr(lineStart, lineEnd == std::string_view::npos ? std::string_view::npos : lineEnd - lineStart);
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos && std::ranges::equal(line.substr(0, colon), name, {}, lower, lower)) {
            const std::size_t valueStart = line.find_first_not_of(' ', colon + 1);
            const std::size_t valueEnd = line.find_last_not_of(' ');
            return valueStart == std::string_view::npos ? std::string() : std::string(line.substr(valueStart, valueEnd - valueStart + 1));
        }

        lineStart = lineEnd;
    }

    return std::nullopt;
}

} // namespace haylen::test
