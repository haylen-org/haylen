#include "runtime/web/PageFiles.hpp"

#include <algorithm>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "platform/FileUrl.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Bridge.hpp"

namespace haylen::platform::web {

void PageFiles::open(std::string_view name, const std::uint32_t* buffers, int count) {
    for (const std::vector<std::byte>& bytes : Bridge::readBuffers(buffers, count)) {
        if (const std::optional<std::filesystem::path> kept = keep(name, bytes)) {
            Process::getCurrent().getSystemState().reportLink(FileUrl::fromPath(*kept));
        }
    }
}

void PageFiles::drop(std::string_view names, const std::uint32_t* buffers, int count, math::Vec2 position) {
    const core::Json listed = core::Json::parse(names);
    const std::vector<std::vector<std::byte>> files = Bridge::readBuffers(buffers, count);
    std::vector<std::string> paths;
    for (std::size_t index = 0; index < files.size(); ++index) {
        if (const std::optional<std::filesystem::path> kept = keep(listed.at(index).get_ref<const std::string&>(), files[index])) {
            paths.push_back(kept->string());
        }
    }

    if (!paths.empty()) {
        Process::getCurrent().getSystemState().reportFileDrop({.paths = std::move(paths), .position = position});
    }
}

std::optional<std::filesystem::path> PageFiles::keep(std::string_view name, std::span<const std::byte> bytes) {
    std::string fileName(name);
    std::ranges::replace(fileName, '/', '-');
    if (fileName.empty() || fileName == "." || fileName == "..") {
        fileName = "file";
    }

    const std::filesystem::path target = makeFolder() / std::filesystem::path(std::u8string(fileName.begin(), fileName.end()));
    std::ofstream stream(target, std::ios::binary);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        core::Log::error("The page could not keep the file \"{}\", so the app does not receive it.", fileName);
        return std::nullopt;
    }

    return target;
}

// Each file takes a folder of its own, so two files of one name stay apart.
std::filesystem::path PageFiles::makeFolder() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "page-files";
    for (std::uint32_t index = 1;; ++index) {
        const std::filesystem::path folder = root / std::to_string(index);
        if (std::filesystem::create_directories(folder)) {
            return folder;
        }
    }
}

} // namespace haylen::platform::web
