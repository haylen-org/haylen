#include "TestPortStoreFiles.hpp"

#include <cstddef>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "haylen/content/Error.hpp"

namespace haylen::platform {

TestPortStoreFiles::TestPortStoreFiles(std::filesystem::path storeFolder) : root(std::move(storeFolder)) {
    std::filesystem::create_directories(root);
}

std::optional<std::vector<std::uint8_t>> TestPortStoreFiles::read(const std::string& name) const {
    const std::scoped_lock lock(mutex);
    std::ifstream file(locate(name), std::ios::binary);
    if (!file) {
        return std::nullopt;
    }

    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void TestPortStoreFiles::write(const std::string& name, std::span<const std::uint8_t> bytes) {
    const std::scoped_lock lock(mutex);
    // The bytes land beside the file and replace it in one rename, so a crash leaves the old file or the new one.
    const std::filesystem::path path = locate(name);
    std::filesystem::path written = path;
    written += ".new";
    writeBytes(written, bytes, false);
    std::filesystem::rename(written, path);
}

std::uint64_t TestPortStoreFiles::append(const std::string& name, std::span<const std::uint8_t> bytes) {
    const std::scoped_lock lock(mutex);
    const std::filesystem::path path = locate(name);
    std::error_code missing;
    const std::uint64_t size = std::filesystem::file_size(path, missing);
    writeBytes(path, bytes, true);
    return missing ? 0 : size;
}

void TestPortStoreFiles::sync(const std::string&) {}

void TestPortStoreFiles::truncate(const std::string& name, std::uint64_t size) {
    const std::scoped_lock lock(mutex);
    std::filesystem::resize_file(locate(name), size);
}

void TestPortStoreFiles::remove(const std::string& name) {
    const std::scoped_lock lock(mutex);
    std::filesystem::remove(locate(name));
}

std::uint64_t TestPortStoreFiles::getSize(const std::string& name) const {
    const std::scoped_lock lock(mutex);
    std::error_code missing;
    const std::uint64_t size = std::filesystem::file_size(locate(name), missing);
    return missing ? 0 : size;
}

std::vector<std::string> TestPortStoreFiles::list(const std::string& folder) const {
    const std::scoped_lock lock(mutex);
    std::vector<std::string> names;
    std::error_code missing;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(locate(folder), missing)) {
        if (entry.is_regular_file()) {
            names.push_back(entry.path().filename().string());
        }
    }

    return names;
}

void TestPortStoreFiles::readRange(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target) const {
    const std::scoped_lock lock(mutex);
    std::ifstream file(locate(name), std::ios::binary);
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(reinterpret_cast<char*>(target.data()), static_cast<std::streamsize>(target.size()));
    if (!file || static_cast<std::size_t>(file.gcount()) != target.size()) {
        throw content::Error(content::Error::Code::CacheCorrupt, "The file \"" + name + "\" of the content store ends before the bytes that the store asked for. The store downloads them again.");
    }
}

std::uint64_t TestPortStoreFiles::getAvailableSpace() const {
    return std::filesystem::space(root).available;
}

std::filesystem::path TestPortStoreFiles::locate(const std::string& name) const {
    return root / name;
}

void TestPortStoreFiles::writeBytes(const std::filesystem::path& path, std::span<const std::uint8_t> bytes, bool appending) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | (appending ? std::ios::app : std::ios::trunc));
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    file.flush();
    if (!file) {
        throw content::Error(content::Error::Code::PermissionDenied, "The content store could not write the file \"" + path.filename().string() + "\".");
    }
}

} // namespace haylen::platform
