#include "haylen/io/Path.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <vector>

#include "haylen/core/Utf8.hpp"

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

    std::string located = assetFolder(path);
    if (!findAsset(located).empty()) {
        return located;
    }

    const std::string_view id = getAssetPlugin(path);
    if (id.empty()) {
        throw std::invalid_argument("An asset path cannot be empty.");
    }

    throw std::invalid_argument("The asset path \"" + std::string(path) + "\" names the plugin \"" + std::string(id) + "\" and no file of its content, such as \"@" + std::string(id) + "/models/buoy.glb\".");
}

std::string Path::assetFolder(std::string_view path) {
    if (!path.starts_with(kPluginAssetPrefix)) {
        return join(kContentDirectory, normalize(path));
    }

    const std::string_view id = readAssetPlugin(path);
    return join(plugin(id, kContentDirectory), normalize(getPluginRelative(path, id)));
}

// The path of an asset of a plugin normalizes after its prefix, so `..` never climbs out of the content of the plugin.
std::string Path::normalizeAsset(std::string_view path) {
    if (!scheme(path).empty()) {
        return std::string(path);
    }

    if (!path.starts_with(kPluginAssetPrefix)) {
        return normalize(path);
    }

    const std::string_view id = readAssetPlugin(path);
    return std::string(1, kPluginAssetPrefix) + std::string(id) + "/" + normalize(getPluginRelative(path, id));
}

std::string Path::findAsset(std::string_view path) {
    if (isInside(path, kContentDirectory)) {
        return std::string(path.substr(kContentDirectory.size() + 1));
    }

    const std::string_view id = getContentPlugin(path);
    const std::string_view folder = path.substr(0, kPluginsDirectory.size() + id.size() + kContentDirectory.size() + 2);
    if (id.empty() || !isInside(path, folder)) {
        return {};
    }

    return std::string(1, kPluginAssetPrefix) + std::string(id) + "/" + std::string(path.substr(folder.size() + 1));
}

bool Path::isContent(std::string_view path) noexcept {
    return path == kContentDirectory || isInside(path, kContentDirectory) || !getContentPlugin(path).empty();
}

// The content folder of a plugin is `plugins/<id>/content`, and the id is empty for a path that is neither that folder nor under it.
std::string_view Path::getContentPlugin(std::string_view path) noexcept {
    if (!isInside(path, kPluginsDirectory)) {
        return {};
    }

    const std::string_view inside = path.substr(kPluginsDirectory.size() + 1);
    const std::size_t slash = inside.find('/');
    if (slash == std::string_view::npos) {
        return {};
    }

    const std::string_view relative = inside.substr(slash + 1);
    return relative == kContentDirectory || isInside(relative, kContentDirectory) ? inside.substr(0, slash) : std::string_view{};
}

std::string_view Path::readAssetPlugin(std::string_view path) {
    const std::string_view id = getAssetPlugin(path);
    if (!isPluginId(id)) {
        throw std::invalid_argument("The asset path \"" + std::string(path) + "\" names no plugin after \"@\", such as \"@ocean-kit/models/buoy.glb\".");
    }

    return id;
}

std::string_view Path::getPluginRelative(std::string_view path, std::string_view id) noexcept {
    const std::size_t start = id.size() + 2;
    return start < path.size() ? path.substr(start) : std::string_view{};
}

// The id runs from the prefix to the first slash, which the path of a file of the plugin always has.
std::string_view Path::getAssetPlugin(std::string_view path) noexcept {
    if (!path.starts_with(kPluginAssetPrefix)) {
        return {};
    }

    const std::size_t slash = path.find_first_of("/\\");
    return slash == std::string_view::npos ? path.substr(1) : path.substr(1, slash - 1);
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

// Plugin ids are `dash-case`, like the folders of the plugins: lowercase words of letters and digits joined by single dashes, starting with a letter.
bool Path::isPluginId(std::string_view text) noexcept {
    if (text.empty() || text.front() < 'a' || text.front() > 'z' || text.back() == '-') {
        return false;
    }

    char previous = '\0';
    for (const char character : text) {
        const bool word = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
        if (!word && (character != '-' || previous == '-')) {
            return false;
        }

        previous = character;
    }

    return true;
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

bool Path::isSuffix(std::string_view text) noexcept {
    return text.size() > 1 && text.front() == '.' && std::ranges::all_of(text.substr(1), [](unsigned char letter) { return std::isalnum(letter) != 0; });
}

std::string Path::lowercaseExtension(std::string_view path) {
    std::string result(extension(path));
    std::ranges::transform(result, result.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return result;
}

std::string_view Path::directory(std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of('/');
    return slash == std::string_view::npos ? std::string_view{} : path.substr(0, std::max(slash, addressRoot(path).size()));
}

std::string Path::join(std::string_view folder, std::string_view relative) {
    const std::string_view root = addressRoot(folder);
    if (!root.empty()) {
        std::string_view inside = folder.substr(root.size());
        inside.remove_prefix(inside.starts_with('/') ? 1 : 0);
        return std::string(root) + (root.ends_with('/') ? "" : "/") + join(inside, relative);
    }

    if (folder.empty()) {
        return normalize(relative);
    }

    return normalizeAsset(std::string(folder) + "/" + std::string(relative));
}

// The address of a file of a server names the server before the first folder.
std::string_view Path::addressRoot(std::string_view path) noexcept {
    const std::string_view name = scheme(path);
    if (name.empty()) {
        return {};
    }

    const std::size_t start = name.size() + std::string_view("://").size();
    if (name != "http" && name != "https") {
        return path.substr(0, start);
    }

    return path.substr(0, path.find('/', start));
}

bool Path::isInside(std::string_view path, std::string_view folder) noexcept {
    return folder.empty() || (path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/');
}

bool Path::matches(std::string_view pattern, std::string_view path) noexcept {
    return matchesRest(pattern, extension(pattern).size(), path, extension(path).size());
}

// The rest of a text is within its suffix once it is no longer than the suffix.
char Path::frontOf(std::string_view rest, std::size_t suffix) noexcept {
    const char letter = rest.front();
    return rest.size() <= suffix ? static_cast<char>(std::tolower(static_cast<unsigned char>(letter))) : letter;
}

bool Path::matchesRest(std::string_view pattern, std::size_t patternSuffix, std::string_view path, std::size_t pathSuffix) noexcept {
    if (pattern.empty()) {
        return path.empty();
    }

    if (pattern.starts_with("**")) {
        // A `**/` also matches no folder at all, so `maps/**/a.tmj` matches `maps/a.tmj`.
        if (pattern.starts_with("**/") && matchesRest(pattern.substr(3), patternSuffix, path, pathSuffix)) {
            return true;
        }

        std::size_t taken = 0;
        while (!matchesRest(pattern.substr(2), patternSuffix, path.substr(taken), pathSuffix)) {
            if (taken == path.size()) {
                return false;
            }

            static_cast<void>(core::Utf8::decode(path, taken));
        }

        return true;
    }

    if (pattern.front() == '*') {
        std::size_t taken = 0;
        while (!matchesRest(pattern.substr(1), patternSuffix, path.substr(taken), pathSuffix)) {
            if (taken == path.size() || path[taken] == '/') {
                return false;
            }

            static_cast<void>(core::Utf8::decode(path, taken));
        }

        return true;
    }

    if (path.empty()) {
        return false;
    }

    if (pattern.front() == '?' && path.front() != '/') {
        std::size_t taken = 0;
        static_cast<void>(core::Utf8::decode(path, taken));
        return matchesRest(pattern.substr(1), patternSuffix, path.substr(taken), pathSuffix);
    }

    if (frontOf(pattern, patternSuffix) != frontOf(path, pathSuffix)) {
        return false;
    }

    return matchesRest(pattern.substr(1), patternSuffix, path.substr(1), pathSuffix);
}

} // namespace haylen::io
