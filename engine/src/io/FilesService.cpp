#include "io/FilesService.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::io {

FilesService::FilesService(const Package& files) noexcept : package(files), root(files) {}

template <typename Read> auto FilesService::answer(const Read& read) {
    try {
        return read();
    } catch (const PackageReader::Waiting& waiting) {
        throw core::ContractError(HAYLEN_RESULT_WAITING, waiting.what());
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FilesService::write(const std::vector<std::string>& paths, HaylenSink files) {
    for (const std::string& path : paths) {
        const HaylenIoPackageFile item = PackageClient::File::toC({.path = path});
        files.write(files.user, &item);
    }
}

void FilesService::requireFile(const Package& package, std::string_view located) {
    if (Path::scheme(located).empty() && !package.exists(located)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The app holds no file \"{}\".", located));
    }
}

bool FilesService::exists(std::string_view path) {
    return answer([&] { return package.assetExists(path); });
}

std::uint64_t FilesService::getSize(std::string_view path) {
    // clang-format off
    return answer([&] {
        requireFile(package, Path::asset(path));
        return package.getAssetSize(path);
    });
    // clang-format on
}

PackageReaderClient FilesService::open(std::string_view path) {
    // clang-format off
    return answer([&] {
        requireFile(package, Path::asset(path));
        return LentPackageReader::lend(package.openAssetReader(path));
    });
    // clang-format on
}

void FilesService::list(std::string_view folder, HaylenSink files) {
    write(answer([&] { return package.listAssets(folder); }), files);
}

PackageClient FilesService::getPackage() {
    return root.getClient();
}

void FilesService::Root::list(std::string_view directory, HaylenSink files) {
    write(answer([&] { return package.list(directory); }), files);
}

bool FilesService::Root::exists(std::string_view path) {
    return answer([&] { return package.exists(path); });
}

std::uint64_t FilesService::Root::getSize(std::string_view path) {
    // clang-format off
    return answer([&] {
        requireFile(package, path);
        return package.getFileSize(path);
    });
    // clang-format on
}

PackageReaderClient FilesService::Root::open(std::string_view path) {
    // clang-format off
    return answer([&] {
        requireFile(package, path);
        return LentPackageReader::lend(package.openReader(path));
    });
    // clang-format on
}

} // namespace haylen::io
