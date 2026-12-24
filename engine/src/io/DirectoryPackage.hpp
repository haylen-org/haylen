#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include "haylen/io/Package.hpp"
#include "io/FolderBounds.hpp"

namespace haylen::io {

// Package that reads the files of a folder.
class DirectoryPackage final : public Package {
  public:
    // Where the links inside the folder may lead: anywhere, as in the folder of an app that its developer made, or only inside the folder, as in a mod that comes from someone else, whose links out of it name no files.
    enum class Links : std::uint8_t {
        Anywhere,
        Inside,
    };

    DirectoryPackage(std::filesystem::path folder, std::string packageLocation, Links allowedLinks = Links::Anywhere);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return name;
    }
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return location;
    }

  private:
    // Throws `std::runtime_error` for a file that a link leads out of a folder whose links stay inside.
    void requireInside(const std::filesystem::path& file, const std::string& entry) const;

    std::filesystem::path root;
    std::string name;
    std::string location;

    // The bounds of a folder whose links stay inside.
    std::optional<FolderBounds> bounds;
};

} // namespace haylen::io
