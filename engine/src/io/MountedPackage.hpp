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

// The package that an engine plays: the package of the app with the packages that plugins mount over it, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. Mounts change on the frame thread while every thread reads, and each read sees the mounts of the moment it began.
class MountedPackage final : public Package {
  public:
    explicit MountedPackage(std::shared_ptr<Package> appPackage);

    [[nodiscard]] const std::shared_ptr<Package>& getAppPackage() const noexcept {
        return app;
    }

    void mount(std::shared_ptr<const Package> layer);

    // Removes the mount of the layer, which goes once no read holds it anymore.
    void unmount(const Package& layer);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return app->getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;
    [[nodiscard]] bool isLuaBytecode(std::string_view path) const override;
    [[nodiscard]] std::optional<std::filesystem::path> getDirectory() const override {
        return app->getDirectory();
    }
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return app->getLocation();
    }

  private:
    // Makes the view that reads see from the package of the app and the mounts, the package of the app alone while nothing is mounted.
    void publish();

    [[nodiscard]] std::shared_ptr<const Package> getView() const;

    std::shared_ptr<Package> app;
    std::vector<std::shared_ptr<const Package>> mounts;
    mutable std::mutex mutex;
    std::shared_ptr<const Package> view;
};

} // namespace haylen::io
