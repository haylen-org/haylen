#include "haylen/io/Path.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <vector>

namespace haylen::io {

std::string Path::normalize(std::string_view path) {
    if (path.starts_with('/') || path.starts_with('\\') || (path.size() > 1 && path[1] == ':')) {
        throw std::invalid_argument("The path \"" + std::string(path) + "\" must be relative.");
    }

    std::vector<std::string_view> segments;
    std::size_t start = 0;
    while (start <= path.size()) {
        std::size_t end = path.find_first_of("/\\", start);
        if (end == std::string_view::npos) {
            end = path.size();
        }

        const std::string_view segment = path.substr(start, end - start);
        if (segment == "..") {
            if (segments.empty()) {
                throw std::invalid_argument("The path \"" + std::string(path) + "\" must stay inside its root folder.");
            }

            segments.pop_back();
        } else if (!segment.empty() && segment != ".") {
            segments.push_back(segment);
        }

        start = end + 1;
    }

    std::string normalized;
    for (const std::string_view segment : segments) {
        if (!normalized.empty()) {
            normalized.push_back('/');
        }

        normalized.append(segment);
    }

    return normalized;
}

std::string Path::asset(std::string_view path) {
    if (!scheme(path).empty()) {
        return std::string(path);
    }

    const std::string relative = normalize(path);
    if (relative.empty()) {
        throw std::invalid_argument("An asset path cannot be empty.");
    }

    return std::string(kContentDirectory) + "/" + relative;
}

std::string Path::normalizeAsset(std::string_view path) {
    return scheme(path).empty() ? normalize(path) : std::string(path);
}

std::string_view Path::scheme(std::string_view path) noexcept {
    const std::size_t end = path.find("://");
    if (end == std::string_view::npos) {
        return {};
    }

    const std::string_view found = path.substr(0, end);
    return isScheme(found) ? found : std::string_view{};
}

bool Path::isScheme(std::string_view text) noexcept {
    if (text.empty() || text.front() < 'a' || text.front() > 'z') {
        return false;
    }

    return std::ranges::all_of(text, [](char character) { return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '+' || character == '-' || character == '.'; });
}

std::string Path::plugin(std::string_view id, std::string_view relative) {
    return join(join(kPluginsDirectory, id), relative);
}

std::string_view Path::extension(std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of('/');
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash)) {
        return {};
    }

    return path.substr(dot);
}

std::string Path::lowercaseExtension(std::string_view path) {
    std::string result(extension(path));
    std::ranges::transform(result, result.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return result;
}

std::string_view Path::directory(std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string_view::npos ? std::string_view{} : path.substr(0, slash);
}

std::string Path::join(std::string_view folder, std::string_view relative) {
    if (folder.empty()) {
        return normalize(relative);
    }

    return normalize(std::string(folder) + "/" + std::string(relative));
}

bool Path::isInside(std::string_view path, std::string_view folder) noexcept {
    return folder.empty() || (path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/');
}

bool Path::matches(std::string_view pattern, std::string_view path) noexcept {
    if (pattern.empty()) {
        return path.empty();
    }

    if (pattern.starts_with("**")) {
        // A `**/` also matches no folder at all, so `maps/**/a.tmj` matches `maps/a.tmj`.
        if (pattern.starts_with("**/") && matches(pattern.substr(3), path)) {
            return true;
        }

        for (std::size_t taken = 0; taken <= path.size(); ++taken) {
            if (matches(pattern.substr(2), path.substr(taken))) {
                return true;
            }
        }

        return false;
    }

    if (pattern.front() == '*') {
        for (std::size_t taken = 0; taken <= path.size(); ++taken) {
            if (matches(pattern.substr(1), path.substr(taken))) {
                return true;
            }

            if (taken < path.size() && path[taken] == '/') {
                return false;
            }
        }

        return false;
    }

    if (path.empty() || (pattern.front() != path.front() && (pattern.front() != '?' || path.front() == '/'))) {
        return false;
    }

    return matches(pattern.substr(1), path.substr(1));
}

} // namespace haylen::io
