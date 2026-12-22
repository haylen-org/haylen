#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/content/StoreClient.hpp"
#include "haylen/content/StoreFiles.hpp"
#include "haylen/content/StoreFilesClient.hpp"

namespace haylen::content {

// The files of a local content store that a plugin of any language opens through a store of `haylen.content.Stores`. Every refusal of the plugin becomes the failure of the content that the local store expects: `denied` is `PermissionDenied`, `outOfMemory` is `DiskFull` and any other is `CacheCorrupt`. It releases the files of the plugin as it ends.
class ContractStoreFiles final : public StoreFiles {
  public:
    explicit ContractStoreFiles(StoreFilesClient files) noexcept : client(files) {}
    ~ContractStoreFiles() override;

    ContractStoreFiles(const ContractStoreFiles&) = delete;
    ContractStoreFiles& operator=(const ContractStoreFiles&) = delete;

    // Opens the content store of the app with the identifier through the store of a plugin.
    [[nodiscard]] static std::unique_ptr<StoreFiles> open(const StoreClient& store, std::string_view identifier);

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(const std::string& name) const override;
    void write(const std::string& name, std::span<const std::uint8_t> bytes) override;
    std::uint64_t append(const std::string& name, std::span<const std::uint8_t> bytes) override;
    void sync(const std::string& name) override;
    void truncate(const std::string& name, std::uint64_t size) override;
    void remove(const std::string& name) override;
    [[nodiscard]] std::uint64_t getSize(const std::string& name) const override;
    [[nodiscard]] std::vector<std::string> list(const std::string& folder) const override;
    void readRange(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target) const override;
    [[nodiscard]] std::uint64_t getAvailableSpace() const override;

  private:
    // Runs a call of the plugin and throws its refusal as the failure of the content, which names the file.
    template <typename Call> static auto guard(std::string_view name, Call&& call) -> decltype(call());

    static void collect(void* user, const void* item);

    StoreFilesClient client;
};

} // namespace haylen::content
