#include "platform/FileUrl.hpp"

#include <algorithm>
#include <cctype>

namespace haylen::platform {

// A path that names a drive, such as `C:/Levels`, takes a slash in front of it, so the URL has an empty host.
std::string FileUrl::fromPath(const std::filesystem::path& path) {
    const std::u8string generic = std::filesystem::absolute(path).generic_u8string();
    std::string url(kScheme);
    if (!generic.starts_with(u8'/')) {
        url += '/';
    }

    for (const char8_t unit : generic) {
        const auto character = static_cast<unsigned char>(unit);
        if (isKept(character)) {
            url += static_cast<char>(character);
            continue;
        }

        url += '%';
        url += kHex[character >> 4U];
        url += kHex[character & 0x0FU];
    }

    return url;
}

// The host `localhost` and an empty host name this machine, any other host a share of the network, and a path that starts with a drive, such as `/C:/Levels`, loses the slash in front of it.
std::optional<std::string> FileUrl::toPath(std::string_view url) {
    if (url.size() < kScheme.size() || !std::equal(kScheme.begin(), kScheme.end(), url.begin(), [](char expected, char given) { return expected == std::tolower(static_cast<unsigned char>(given)); })) {
        return std::nullopt;
    }

    std::string_view rest = url.substr(kScheme.size());
    rest = rest.substr(0, rest.find_first_of("?#"));
    const std::size_t slash = rest.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }

    const std::string_view host = rest.substr(0, slash);
    std::optional<std::string> path = decode(rest.substr(slash));
    if (!path.has_value()) {
        return std::nullopt;
    }

    if (!host.empty() && host != "localhost") {
        return "//" + std::string(host) + *path;
    }

    const bool drive = path->size() >= 3 && std::isalpha(static_cast<unsigned char>((*path)[1])) != 0 && (*path)[2] == ':';
    return drive ? path->substr(1) : path;
}

// The unreserved characters of RFC 3986 and the separators of a path stay as they are.
bool FileUrl::isKept(unsigned char character) noexcept {
    return std::isalnum(character) != 0 || character == '-' || character == '.' || character == '_' || character == '~' || character == '/' || character == ':';
}

std::optional<std::string> FileUrl::decode(std::string_view text) {
    std::string decoded;
    decoded.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '%') {
            decoded += text[index];
            continue;
        }

        if (index + 2 >= text.size()) {
            return std::nullopt;
        }

        const int high = readHex(text[index + 1]);
        const int low = readHex(text[index + 2]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }

        decoded += static_cast<char>((high << 4) | low);
        index += 2;
    }

    return decoded;
}

int FileUrl::readHex(char character) noexcept {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    const int lower = std::tolower(static_cast<unsigned char>(character));
    return lower >= 'a' && lower <= 'f' ? lower - 'a' + 10 : -1;
}

} // namespace haylen::platform
