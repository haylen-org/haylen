#include "platform/linux/LinuxSystemReader.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>

namespace haylen::platform {

// Files of `/proc` report no size, so the text is read until the stream ends.
std::string LinuxSystemReader::readText(const std::filesystem::path& file) {
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

std::string LinuxSystemReader::readValue(const std::filesystem::path& file) {
    const std::string text = readText(file);
    return std::string(trim(std::string_view(text).substr(0, text.find('\n'))));
}

std::string LinuxSystemReader::readVariable(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

std::string LinuxSystemReader::readOsVersion(std::string_view osRelease, std::string_view kernel) {
    std::string prettyName;
    std::string versionId;
    for (const std::string_view line : splitLines(osRelease)) {
        const std::size_t equals = line.find('=');
        if (line.starts_with('#') || equals == std::string_view::npos) {
            continue;
        }

        const std::string_view key = line.substr(0, equals);
        if (key == "PRETTY_NAME") {
            prettyName = unquote(line.substr(equals + 1));
        } else if (key == "VERSION_ID") {
            versionId = unquote(line.substr(equals + 1));
        }
    }

    const std::string distribution = prettyName.empty() ? versionId : prettyName;
    if (kernel.empty()) {
        return distribution;
    }

    const std::string release = "Linux " + std::string(kernel);
    return distribution.empty() ? release : distribution + " (" + release + ")";
}

std::string LinuxSystemReader::readCpuName(std::string_view cpuInfo) {
    for (const std::string_view line : splitLines(cpuInfo)) {
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos && trim(line.substr(0, colon)) == "model name") {
            return std::string(trim(line.substr(colon + 1)));
        }
    }

    return {};
}

std::vector<std::string_view> LinuxSystemReader::splitLines(std::string_view text) {
    std::vector<std::string_view> lines;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        lines.push_back(trim(text.substr(start, end - start)));
        start = end + 1;
    }

    return lines;
}

std::string_view LinuxSystemReader::trim(std::string_view text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }

    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// Values may be quoted, and double quotes escape their special characters with a backslash.
std::string LinuxSystemReader::unquote(std::string_view value) {
    if (value.size() < 2 || (value.front() != '"' && value.front() != '\'') || value.back() != value.front()) {
        return std::string(value);
    }

    const char quote = value.front();
    value = value.substr(1, value.size() - 2);
    std::string text;
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (quote == '"' && value[index] == '\\' && index + 1 < value.size()) {
            ++index;
        }

        text += value[index];
    }

    return text;
}

} // namespace haylen::platform
