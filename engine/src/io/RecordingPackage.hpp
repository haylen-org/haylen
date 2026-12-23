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

// Reads another package and keeps the paths of the files that opened through it, so a load knows every file that its asset came from. The readers that it opens belong to the other package and may outlive it.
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

    // The package paths of the files that opened or that the package failed to open, each once, in the order of their first read.
    [[nodiscard]] std::vector<std::string> getFiles() const;

  private:
    const Package& source;
    mutable std::mutex mutex;
    mutable std::vector<std::string> files;
};

} // namespace haylen::io
