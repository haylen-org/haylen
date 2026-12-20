#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/content/StoreFiles.hpp"

namespace haylen::platform {

// The files of the content store of an app on the test port, in a folder of the machine that builds it, as a port keeps them in the storage of its console. Every call takes one lock, which the store asks of no port, and each write goes through the streams of the standard library, which flush it before the call returns.
class TestPortStoreFiles final : public content::StoreFiles {
  public:
    explicit TestPortStoreFiles(std::filesystem::path storeFolder);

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
    [[nodiscard]] std::filesystem::path locate(const std::string& name) const;
    static void writeBytes(const std::filesystem::path& path, std::span<const std::uint8_t> bytes, bool appending);

    std::filesystem::path root;
    mutable std::mutex mutex;
};

} // namespace haylen::platform
