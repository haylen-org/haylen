#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "content/LostChunks.hpp"
#include "content/ShardSet.hpp"
#include "content/format/Catalog.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::content {

// Reads one file of an HPAK package in ranges. It finds the chunks that cover a range in the catalog, decrypts only those, and keeps the last chunk it decrypted, so sequential reads decrypt each chunk once. The kept chunk is wiped when the reader ends. A chunk that left the device after the file loaded comes back while the reader answers as one whose bytes have not arrived.
class HpakFileReader final : public io::PackageReader {
  public:
    HpakFileReader(std::shared_ptr<const Catalog> fileCatalog, std::shared_ptr<const ShardSet> fileShards, std::shared_ptr<LostChunks> lostChunks, const Catalog::File& catalogFile);
    ~HpakFileReader() override;

    HpakFileReader(const HpakFileReader&) = delete;
    HpakFileReader& operator=(const HpakFileReader&) = delete;

    [[nodiscard]] std::uint64_t getSize() const noexcept override {
        return file.size;
    }
    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;
    [[nodiscard]] bool isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept override;

  private:
    // Asks for the chunks from the offset to the end that the device lacks, and returns whether any of them is on its way.
    [[nodiscard]] bool bringBack(std::uint64_t offset, std::uint64_t end) const;

    std::shared_ptr<const Catalog> catalog;
    std::shared_ptr<const ShardSet> shards;
    std::shared_ptr<LostChunks> lost;
    Catalog::File file;
    std::mutex mutex;
    std::vector<std::uint8_t> scratch;
    std::vector<std::uint8_t> plain;
    std::optional<std::uint64_t> cachedPart;
};

} // namespace haylen::content
