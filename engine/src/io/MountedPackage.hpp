#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::io {

// The package that an engine plays: the package of the app with the packages that plugins mount over it, whose files cover the files of the same paths in the package of the app and in the packages mounted before them, and the file systems that plugins mount by scheme, each of which reads the addresses of its scheme, such as `content://media/external/images/12`. Mounts change on the frame thread while every thread reads, and each read sees the mounts of the moment it began.
class MountedPackage final : public Package {
  public:
    explicit MountedPackage(std::shared_ptr<Package> appPackage);

    [[nodiscard]] const std::shared_ptr<Package>& getAppPackage() const noexcept {
        return app;
    }

    void mount(std::shared_ptr<const Package> layer);

    // Removes the mount of the layer, which goes once no read holds it anymore.
    void unmount(const Package& layer);

    // Whether a mounted package holds the file, whose bytes the package of the app then never gives. Mounts change on the frame thread, which alone asks.
    [[nodiscard]] bool isCovered(std::string_view path) const;

    // Throws `std::invalid_argument` for a text that is no scheme and for a scheme that a mounted file system reads, which the sentence names.
    void checkScheme(std::string_view scheme) const;

    // Mounts the file system of a scheme that `checkScheme` takes under the name of the file system, and throws as it does for any other.
    void mountFileSystem(std::string scheme, std::shared_ptr<const Package> fileSystem);

    // Removes the mount of the file system, which goes once no read holds it anymore.
    void unmountFileSystem(const Package& fileSystem);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return app->getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;
    [[nodiscard]] bool isModuleBytecode(std::string_view path) const override;
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return app->getLocation();
    }

  private:
    using FileSystems = std::map<std::string, std::shared_ptr<const Package>, std::less<>>;

    // What the reads of one moment see: the package of the app with its mounts, and the file systems by their schemes.
    struct View {
        std::shared_ptr<const Package> files;
        FileSystems fileSystems;
    };

    void publish();

    [[nodiscard]] std::shared_ptr<const View> getView() const;

    // Returns the package that reads a path: the file system of the scheme of an address, or the package of the app with its mounts for a package path, and null for an address whose scheme no file system reads.
    [[nodiscard]] static const Package* find(const View& current, std::string_view path);

    // Returns the package that reads a path like `find`, and throws for an address whose scheme no file system reads.
    [[nodiscard]] static const Package& require(const View& current, std::string_view path);

    std::shared_ptr<Package> app;
    std::vector<std::shared_ptr<const Package>> mounts;
    FileSystems fileSystems;
    mutable std::mutex mutex;
    std::shared_ptr<const View> view;
};

} // namespace haylen::io
