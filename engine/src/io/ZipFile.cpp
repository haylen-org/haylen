#include "haylen/io/ZipFile.hpp"

#include <format>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "varn/zip/ZipArchive.h"
#include "varn/zip/ZipPath.h"

namespace haylen::io {

std::vector<ZipFile::Entry> ZipFile::list(const std::filesystem::path& file) {
    std::vector<Entry> entries;
    // clang-format off
    attempt(file, "could not be read", [&entries](const std::string& path) {
        std::vector<varn::zip::ZipArchive::Entry> found = varn::zip::ZipArchive::list(path);
        entries.reserve(found.size());
        for (varn::zip::ZipArchive::Entry& entry : found) {
            entries.push_back({.name = std::move(entry.name), .size = entry.size, .compressedSize = entry.compressedSize, .safe = !entry.unsafe});
        }
    });
    // clang-format on
    return entries;
}

void ZipFile::extract(const std::filesystem::path& file, const std::filesystem::path& folder) {
    attempt(file, "could not be extracted", [&folder](const std::string& path) { varn::zip::ZipArchive::extract(path, varn::zip::ZipPath::fromPath(folder)); });
}

void ZipFile::create(const std::filesystem::path& file, const std::vector<Source>& sources) {
    std::vector<varn::zip::ZipArchive::Source> files;
    files.reserve(sources.size());
    for (const Source& source : sources) {
        if (!varn::zip::ZipPath::entryPathSafe(source.name)) {
            throw std::invalid_argument(std::format("The name \"{}\" does not fit a zip file. A name is a relative path with forward slashes, such as \"maps/harbor.json\".", varn::zip::ZipPath::printable(source.name)));
        }

        const std::string path = varn::zip::ZipPath::fromPath(source.file);
        std::error_code failure;
        if (!std::filesystem::is_regular_file(source.file, failure)) {
            throw std::runtime_error(std::format("The zip file \"{}\" could not be written. The file \"{}\" does not exist.", varn::zip::ZipPath::fromPath(file), path));
        }

        files.push_back({.file = path, .entry = source.name});
    }

    attempt(file, "could not be written", [&files](const std::string& path) { varn::zip::ZipArchive::create(path, files); });
}

core::TaskHandle ZipFile::listAsync(core::JobSystem& jobs, std::filesystem::path file, Done<std::vector<Entry>> done, core::Lifetime owner) {
    return jobs.run([file = std::move(file)] { return list(file); }, std::move(done), {.owner = std::move(owner), .pool = core::JobSystem::Pool::Io});
}

core::TaskHandle ZipFile::extractAsync(core::JobSystem& jobs, std::filesystem::path file, std::filesystem::path folder, Done<std::monostate> done, core::Lifetime owner) {
    // clang-format off
    return jobs.run([file = std::move(file), folder = std::move(folder)] {
        extract(file, folder);
        return std::monostate();
    }, std::move(done), {.owner = std::move(owner), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

core::TaskHandle ZipFile::createAsync(core::JobSystem& jobs, std::filesystem::path file, std::vector<Source> sources, Done<std::monostate> done, core::Lifetime owner) {
    // clang-format off
    return jobs.run([file = std::move(file), sources = std::move(sources)] {
        create(file, sources);
        return std::monostate();
    }, std::move(done), {.owner = std::move(owner), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void ZipFile::attempt(const std::filesystem::path& file, std::string_view failure, const std::function<void(const std::string& path)>& work) {
    const std::string path = varn::zip::ZipPath::fromPath(file);
    try {
        work(path);
    } catch (const std::runtime_error& reason) {
        throw std::runtime_error(std::format("The zip file \"{}\" {}. {}", path, failure, reason.what()));
    }
}

} // namespace haylen::io
