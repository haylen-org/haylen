#include "runtime/web/OpenedFiles.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

#include "haylen/core/Log.hpp"
#include "platform/FileUrl.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Bridge.hpp"

namespace haylen::platform::web {

void OpenedFiles::open(std::string_view name, const std::uint32_t* buffers, int count) {
    std::string fileName(name);
    std::ranges::replace(fileName, '/', '-');
    if (fileName.empty() || fileName == "." || fileName == "..") {
        fileName = "file";
    }

    const std::filesystem::path target = makeFolder() / std::filesystem::path(std::u8string(fileName.begin(), fileName.end()));
    std::ofstream stream(target, std::ios::binary);
    for (const std::vector<std::byte>& buffer : Bridge::readBuffers(buffers, count)) {
        stream.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
    }

    stream.close();
    if (!stream) {
        core::Log::error("The file \"{}\" that opened the app could not be kept, so the app does not receive it.", fileName);
        return;
    }

    Process::getCurrent().getSystemState().reportLink(FileUrl::fromPath(target));
}

// Each file takes a folder of its own, so two files of one name stay apart.
std::filesystem::path OpenedFiles::makeFolder() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "opened";
    for (std::uint32_t index = 1;; ++index) {
        const std::filesystem::path folder = root / std::to_string(index);
        if (std::filesystem::create_directories(folder)) {
            return folder;
        }
    }
}

} // namespace haylen::platform::web
