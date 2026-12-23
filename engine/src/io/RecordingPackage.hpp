#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::io {

// Reads another package and keeps the paths of the files that opened through it and of the files that its reader expects to open, so a load knows every file that its asset comes from. The readers that it opens belong to the other package and may outlive it.
class RecordingPackage final : public Package {
  public:
    explicit RecordingPackage(const Package& value) noexcept : source(value) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return source.getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override {
        return source.exists(path);
    }
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
        return source.getFileSize(path);
    }
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
        return source.list(directory);
    }
    [[nodiscard]] std::optional<std::filesystem::path> getDirectory() const override {
        return source.getDirectory();
    }
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return source.getLocation();
    }
    [[nodiscard]] bool isLuaBytecode(std::string_view path) const override {
        return source.isLuaBytecode(path);
    }

    // Adds a file that the reader opens later, by its package path.
    void expect(std::string_view path) const;

    // The package paths of the files that opened, that the package failed to open or that the reader expects, each once, in the order in which they came up.
    [[nodiscard]] std::vector<std::string> getFiles() const;

  private:
    const Package& source;
    mutable std::mutex mutex;
    mutable std::vector<std::string> files;
};

} // namespace haylen::io
