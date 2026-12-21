#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/io/Package.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageProvider.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::test {

// A plugin that hands the files of a package to the engine through `haylen.io.Package`, counting how often the engine lets it go.
class PluginPackage final : public io::PackageProvider {
  public:
    explicit PluginPackage(const io::Package& served) noexcept : package(served) {}

    void list(std::string_view directory, HaylenSink sink) override {
        for (const std::string& path : package.list(directory)) {
            const HaylenIoPackageFile file = io::PackageClient::File::toC({.path = path});
            sink.write(sink.user, &file);
        }
    }
    [[nodiscard]] bool exists(std::string_view path) override {
        return package.exists(path);
    }
    [[nodiscard]] std::uint64_t getSize(std::string_view path) override {
        return package.getFileSize(path);
    }
    [[nodiscard]] io::PackageReaderClient open(std::string_view path) override {
        return io::LentPackageReader::lend(package.openReader(path));
    }
    void release() noexcept override {
        releases.fetch_add(1);
    }

    [[nodiscard]] int getReleases() const noexcept {
        return releases.load();
    }

  private:
    const io::Package& package;
    std::atomic<int> releases{0};
};

} // namespace haylen::test
