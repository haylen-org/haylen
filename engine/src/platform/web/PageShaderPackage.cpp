#include "platform/web/PageShaderPackage.hpp"

#include <array>
#include <exception>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "platform/web/PageShaderFiles.hpp"
#include "platform/web/PageShaderReader.hpp"

namespace haylen::platform::web {

std::string PageShaderPackage::getIndexFile(std::string_view api) {
    return std::format("{}/{}.index", io::Path::kShadersDirectory, api);
}

bool PageShaderPackage::exists(std::string_view path) const {
    if (PageShaderFiles::request(indexFile, {}) != PageShaderFiles::State::Arrived) {
        return path.starts_with(io::Path::kShadersDirectory) && path.ends_with(".shader");
    }

    return getEntries().contains(path);
}

std::uint64_t PageShaderPackage::getFileSize(std::string_view path) const {
    return find(path).size;
}

std::unique_ptr<io::PackageReader> PageShaderPackage::openReader(std::string_view path) const {
    return std::make_unique<PageShaderReader>(indexFile, find(path));
}

std::vector<std::string> PageShaderPackage::list(std::string_view directory) const {
    std::vector<std::string> paths;
    if (PageShaderFiles::request(indexFile, {}) != PageShaderFiles::State::Arrived) {
        return paths;
    }

    for (const auto& [path, entry] : getEntries()) {
        if (directory.empty() || path.starts_with(std::string(directory) + "/")) {
            paths.push_back(path);
        }
    }

    return paths;
}

const std::map<std::string, PageShaderPackage::Entry, std::less<>>& PageShaderPackage::getEntries() const {
    if (entries) {
        return *entries;
    }

    switch (PageShaderFiles::request(indexFile, {})) {
    case PageShaderFiles::State::Waiting:
        throw io::PackageReader::Waiting("The index of the shaders of 3D is still on its way.", 0);
    case PageShaderFiles::State::Failed:
        throw std::runtime_error(PageShaderFiles::describeFailure(indexFile));
    case PageShaderFiles::State::Arrived:
        break;
    }

    try {
        entries = readIndex();
    } catch (const std::exception&) {
        throw std::runtime_error(std::format("The file \"{}\" next to the runtime script is damaged or was not made by this version of Haylen. Upload every file of the web SDK again.", indexFile));
    }

    return *entries;
}

const PageShaderPackage::Entry& PageShaderPackage::find(std::string_view path) const {
    const std::map<std::string, Entry, std::less<>>& known = getEntries();
    const auto found = known.find(path);
    if (found == known.end()) {
        throw std::runtime_error(std::format("The SDK of the web holds no \"{}\".", path));
    }

    return found->second;
}

// The index starts with the size of its JSON in four bytes, lowest first, and the headers follow the JSON. Every range is checked against the file before anything reads it.
std::map<std::string, PageShaderPackage::Entry, std::less<>> PageShaderPackage::readIndex() const {
    const std::uint64_t size = PageShaderFiles::getSize(indexFile);
    std::array<std::uint8_t, 4> length{};
    if (size < length.size()) {
        throw std::runtime_error("The index holds no size.");
    }

    PageShaderFiles::read(indexFile, 0, length);
    const std::uint64_t textSize = std::uint64_t{length[0]} | std::uint64_t{length[1]} << 8U | std::uint64_t{length[2]} << 16U | std::uint64_t{length[3]} << 24U;
    if (textSize > size - length.size()) {
        throw std::runtime_error("The index ends before its list.");
    }

    std::string text(static_cast<std::size_t>(textSize), '\0');
    PageShaderFiles::read(indexFile, length.size(), {reinterpret_cast<std::uint8_t*>(text.data()), text.size()});
    const std::uint64_t heads = length.size() + textSize;

    const core::Json index = core::Json::parse(text);
    std::map<std::string, Entry, std::less<>> read;
    for (const auto& [name, package] : index.at("packages").items()) {
        Entry entry{
            .file = package.at("file").get<std::string>(),
            .version = package.at("version").get<std::string>(),
            .offset = package.at("offset").get<std::uint64_t>(),
            .size = package.at("size").get<std::uint64_t>(),
            .ranges = {},
            .headOffset = package.at("headOffset").get<std::uint64_t>(),
            .headSize = package.at("headSize").get<std::uint64_t>(),
        };
        if (entry.headOffset > size - heads || entry.headSize > size - heads - entry.headOffset || entry.headSize > entry.size) {
            throw std::runtime_error("The index ends before a header.");
        }

        for (const core::Json& range : package.at("ranges")) {
            const Range bytes{.start = range.at(0).get<std::uint64_t>(), .size = range.at(1).get<std::uint64_t>()};
            if (bytes.start > entry.size || bytes.size > entry.size - bytes.start) {
                throw std::runtime_error("A range lies outside its package.");
            }

            entry.ranges.push_back(bytes);
        }

        entry.headOffset += heads;
        read.emplace(std::format("{}/{}.shader", io::Path::kShadersDirectory, name), std::move(entry));
    }

    return read;
}

} // namespace haylen::platform::web
