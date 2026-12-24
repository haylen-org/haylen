#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/storage/FilesProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::storage {

class UserStorage;

// The provider of `haylen.storage.Files`, which hands plugins of every language the files of the user storage of the app, whose operations it queues with those of the scripts.
class FilesService final : public FilesProvider {
  public:
    void start(UserStorage& files, const core::LifetimesService& owners) noexcept;

    // Releases the callbacks that wait, once the storage finished its operations.
    void stop();

    void read(std::string_view path, HaylenOwner owner, HaylenCallback answer) override;
    void write(std::string_view path, std::span<const std::byte> bytes, const FilesClient::WriteOptions& options, HaylenCallback answer) override;
    void remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) override;
    void list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) override;

  private:
    // Returns the path in its normal form, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one that leaves the storage folder or that names no file.
    [[nodiscard]] static std::string readPath(std::string_view path);
    [[nodiscard]] static std::string readFolder(std::string_view folder);

    UserStorage* storage = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;
};

} // namespace haylen::storage
