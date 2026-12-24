#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::io {

// Shows one folder of another package at the path it has there, and no other file of that package, so an app takes the folder of an app around it without reaching anything else of it.
class FolderPackage final : public Package {
  public:
    // Takes the folder by its normalized package path, such as `haylen-shaders`.
    FolderPackage(std::shared_ptr<const Package> source, std::string shownFolder);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return package->getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;

  private:
    // The normalized path of a file of the folder. Throws `std::runtime_error` for any other path, as for a file that the package lacks.
    [[nodiscard]] std::string locate(std::string_view path) const;

    std::shared_ptr<const Package> package;
    std::string folder;
};

} // namespace haylen::io
