#include "haylen/io/Package.hpp"

#include <zip.h>

#include <algorithm>
#include <format>
#include <stdexcept>
#include <system_error>

#include "haylen/debug/TraceSpan.hpp"
#include "haylen/io/Path.hpp"
#include "io/Address.hpp"
#include "io/DirectoryPackage.hpp"
#include "io/ZipArchive.hpp"
#include "io/ZipPackage.hpp"

namespace haylen::io {

std::unique_ptr<Package> Package::openDirectory(const std::filesystem::path& root, std::optional<std::string> location) {
    std::error_code error;
    if (!std::filesystem::is_directory(root, error)) {
        throw std::runtime_error("The package folder \"" + root.generic_string() + "\" was not found.");
    }

    std::filesystem::path resolved = std::filesystem::canonical(root);
    std::string named = location.has_value() ? std::move(*location) : resolvedText(resolved);
    return std::make_unique<DirectoryPackage>(std::move(resolved), std::move(named));
}

std::unique_ptr<Package> Package::openZip(const std::filesystem::path& file, std::optional<std::string> location) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        throw std::runtime_error("The package file \"" + file.generic_string() + "\" was not found.");
    }

    // The archive stays open on disk, and libzip reads the central directory now and each entry when it is asked for. It takes UTF-8 file names on every platform.
    const std::u8string path = file.u8string();
    int code = ZIP_ER_OK;
    zip_t* archive = zip_open(reinterpret_cast<const char*>(path.c_str()), ZIP_RDONLY, &code);
    if (archive == nullptr) {
        throw std::runtime_error(describeRefusal(file.filename().generic_string(), location, code));
    }

    std::string named = location.has_value() ? std::move(*location) : resolvedText(std::filesystem::canonical(file));
    return std::make_unique<ZipPackage>(std::make_shared<ZipArchive>(archive, std::vector<std::uint8_t>{}, file.filename().generic_string()), std::move(named));
}

std::unique_ptr<Package> Package::openZip(std::vector<std::uint8_t> bytes, std::string name, std::optional<std::string> location) {
    zip_error_t error;
    zip_error_init(&error);

    // The source reads straight from the vector that the archive keeps alive for its whole lifetime.
    zip_source_t* source = zip_source_buffer_create(bytes.data(), bytes.size(), 0, &error);
    if (source == nullptr) {
        zip_error_fini(&error);
        throw std::runtime_error("The package archive \"" + name + "\" could not be read.");
    }

    zip_t* archive = zip_open_from_source(source, ZIP_RDONLY, &error);
    if (archive == nullptr) {
        const int code = zip_error_code_zip(&error);
        zip_source_free(source);
        zip_error_fini(&error);
        throw std::runtime_error(describeRefusal(name, location, code));
    }

    zip_error_fini(&error);
    return std::make_unique<ZipPackage>(std::make_shared<ZipArchive>(archive, std::move(bytes), std::move(name)), std::move(location));
}

std::unique_ptr<Package> Package::open(const std::filesystem::path& path, std::optional<std::string> location) {
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) {
        return openDirectory(path, std::move(location));
    }

    return openZip(path, std::move(location));
}

std::unique_ptr<Package> Package::openForeign(const std::filesystem::path& path) {
    std::error_code error;
    if (!std::filesystem::is_directory(path, error)) {
        return openZip(path);
    }

    std::filesystem::path resolved = std::filesystem::canonical(path);
    std::string named = resolvedText(resolved);
    return std::make_unique<DirectoryPackage>(std::move(resolved), std::move(named), DirectoryPackage::Links::Inside);
}

std::string Package::resolvedText(const std::filesystem::path& resolved) {
    const std::u8string text = resolved.u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::string Package::describeRefusal(const std::string& name, const std::optional<std::string>& location, int code) {
    const std::string archive = "\"" + name + "\"" + (location.has_value() ? " from \"" + Address::describe(*location) + "\"" : "");

    // A file that the system does not hand over says nothing about the archive in it.
    if (code == ZIP_ER_OPEN || code == ZIP_ER_READ) {
        return "The package archive " + archive + " could not be read. Check that the app may read the file.";
    }

    return "The package archive " + archive + " is damaged or is not a zip file. Make it again, such as with \"haylen app zip\".";
}

bool Package::isModuleBytecode(std::string_view) const {
    return false;
}

std::vector<std::uint8_t> Package::read(std::string_view path) const {
    const debug::TraceSpan span("read", path);
    const std::unique_ptr<PackageReader> reader = openReader(path);
    const std::uint64_t size = reader->getSize();
    if (size > kMaxReadSize) {
        throw std::runtime_error(std::format("The package file \"{}/{}\" holds {} bytes, more than a whole read allows. Read it in ranges instead.", getName(), Path::normalize(path), size));
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    reader->readExactly(0, bytes);
    return bytes;
}

std::vector<std::uint8_t> Package::readRange(std::string_view path, std::uint64_t offset, std::size_t size) const {
    const debug::TraceSpan span("read", path);
    const std::unique_ptr<PackageReader> reader = openReader(path);
    const std::uint64_t available = offset < reader->getSize() ? reader->getSize() - offset : 0;
    const std::uint64_t count = std::min<std::uint64_t>(size, available);
    if (count > kMaxReadSize) {
        throw std::runtime_error(std::format("The range of {} bytes of the package file \"{}/{}\" is more than one read allows. Read it in smaller ranges instead.", count, getName(), Path::normalize(path)));
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(count));
    reader->readExactly(offset, bytes);
    return bytes;
}

std::string Package::readText(std::string_view path) const {
    const std::vector<std::uint8_t> bytes = read(path);
    return std::string(bytes.begin(), bytes.end());
}

bool Package::assetExists(std::string_view path) const {
    return exists(Path::asset(path));
}

std::uint64_t Package::getAssetSize(std::string_view path) const {
    return getFileSize(locateAsset(path));
}

std::unique_ptr<PackageReader> Package::openAssetReader(std::string_view path) const {
    return openReader(locateAsset(path));
}

std::vector<std::uint8_t> Package::readAsset(std::string_view path) const {
    return read(locateAsset(path));
}

std::vector<std::uint8_t> Package::readAssetRange(std::string_view path, std::uint64_t offset, std::size_t size) const {
    return readRange(locateAsset(path), offset, size);
}

std::string Package::readAssetText(std::string_view path) const {
    return readText(locateAsset(path));
}

// The folder is normalized on its own like every asset path, so `..` never climbs out of the content folder, and the files of the content of a plugin keep the prefix of the plugin.
std::vector<std::string> Package::listAssets(std::string_view directory) const {
    // The file system of an address writes the addresses of its files.
    if (!Path::scheme(directory).empty()) {
        return list(directory);
    }

    const std::string folder = Path::assetFolder(directory);
    checkPlugin(directory);
    std::vector<std::string> assets = list(folder);
    for (std::string& asset : assets) {
        asset = Path::findAsset(asset);
    }

    return assets;
}

std::string Package::locateAsset(std::string_view path) const {
    std::string located = Path::asset(path);
    checkPlugin(path);
    return located;
}

void Package::checkPlugin(std::string_view path) const {
    const std::string_view id = Path::getAssetPlugin(path);
    if (!id.empty() && !exists(Path::plugin(id, Path::kPluginManifestFile))) {
        throw std::invalid_argument(std::format("The asset \"{}\" is in the content of the plugin \"{}\", which the app does not list. Add the plugin to \"plugins\" of \"haylen.json\".", path, id));
    }
}

} // namespace haylen::io
