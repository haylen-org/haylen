#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/io/PackageProvider.hpp"
#include "io/FolderBounds.hpp"

namespace haylen::storage {

class UserStorage;

// The file system of the scheme `storage`, whose addresses name the files that the app keeps in its user storage, such as `storage://podcasts/12.mp3`, so every asset load and every read in ranges takes them. It lives until the engine releases it, which may come after the storage plugin stopped, while the last loads end, and the user storage outlives them.
class StorageFileSystem final : public io::PackageProvider {
  public:
    static constexpr std::string_view kScheme = "storage";

    // Makes the file system and returns its client, which the receiver releases once.
    [[nodiscard]] static io::PackageClient lend(const UserStorage& storage);

    void list(std::string_view directory, HaylenSink sink) override;
    [[nodiscard]] bool exists(std::string_view path) override;
    [[nodiscard]] std::uint64_t getSize(std::string_view path) override;
    [[nodiscard]] io::PackageReaderClient open(std::string_view path) override;
    void release() noexcept override;

  private:
    static constexpr std::string_view kPrefix = "storage://";
    static constexpr std::array<std::string_view, 2> kEscapedSlashes{"%2f", "%5c"};

    explicit StorageFileSystem(const UserStorage& value) noexcept : files(value) {}

    // Returns the path in the storage that an address names, or an empty path for the whole storage. Throws the result `invalid` for an address that leaves the storage, through `..`, an absolute path or an escaped slash.
    [[nodiscard]] static std::string locate(std::string_view address);
    [[nodiscard]] static bool holdsEscapedSlash(std::string_view path);

    // Returns the path in the storage of a file that is there. Throws the result `notFound` for an address without a file and `invalid` for one that a link leads out of the storage.
    [[nodiscard]] std::string requireFile(std::string_view address) const;

    // The bounds of the folder of the storage, which hold a file once every link of its path is followed.
    [[nodiscard]] io::FolderBounds getBounds() const;

    const UserStorage& files;
};

} // namespace haylen::storage
