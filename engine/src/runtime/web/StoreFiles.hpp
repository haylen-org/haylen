#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content/FolderStoreFiles.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/StoreFiles.hpp"

namespace haylen::platform::web {

// The local content store of a web page, which the page keeps in the private file system of its origin through a worker, so downloads survive the next visit while the browser keeps the storage of the site. The small files, the state, the journal, manifests, shard indexes and staged records, also live in the memory file system, where the page restored them before the runtime started. Segments stay in the browser, and only the ranges that `load` reads in, the records that downloads append and the content an app needs to start live in memory, within a budget that drops the ranges read least recently. A record that a download appends holds no claim to stay, so a large download never holds more than the budget, and a download that something waits for reads its records in again before it ends. Every change reaches the worker in order, and a segment reaches the disk when the store syncs it, before the state that names its records.
class StoreFiles final : public content::StoreFiles {
  public:
    static constexpr std::string_view kRoot = "/content-store";

    // The ranges of segments in memory beyond the pinned ones stay within this budget, past which the least recently used go.
    static constexpr std::uint64_t kResidentBudget = std::uint64_t{64} << 20;

    // A page whose browser keeps no files for it, or whose files another tab of the app holds, keeps the records it downloads in memory for the visit, within this room.
    static constexpr std::uint64_t kMemoryRoom = std::uint64_t{256} << 20;

    // A range used this recently stays even past the budget, so a range that a load just read in is there for the read that follows.
    static constexpr double kRecentMilliseconds = 5000.0;

    StoreFiles();
    ~StoreFiles() override;

    StoreFiles(const StoreFiles&) = delete;
    StoreFiles& operator=(const StoreFiles&) = delete;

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
    [[nodiscard]] bool isPersistent() const override;
    [[nodiscard]] bool isResident(const std::string& name, std::uint64_t offset, std::uint64_t size) const override;
    void load(std::vector<Range> ranges, std::function<void(bool)> done) override;
    void pin(const std::vector<Range>& ranges) override;
    [[nodiscard]] std::uint64_t getUnwrittenBytes() const override;

    // Receives a range that the page read from the browser, or none when the read failed.
    static void receive(std::uint32_t request, std::span<const std::uint8_t> bytes, bool ok);

    // Receives the first change that the browser refused, after which the worker keeps no later change, so the files of the browser stay at the last state they hold whole. Every later change of the store throws `QuotaExceeded` when the browser ran out of quota and `PermissionDenied` otherwise.
    static void refuse(bool quota, std::string message);

  private:
    static constexpr std::string_view kSegmentFolder = "segments";
    static constexpr std::string_view kSizesFile = ".segments";

    struct Resident {
        std::vector<std::uint8_t> bytes;
        double lastUse = 0.0;
        bool pinned = false;
        bool appended = false;
        bool only = false;
    };

    struct Load {
        std::size_t remaining = 0;
        bool ok = true;
        std::function<void(bool)> done;
    };

    struct Request {
        std::uint32_t load = 0;
        Range range;
    };

    [[nodiscard]] static bool isSegment(std::string_view name) noexcept;
    void requireKept() const;
    // Keeps a range in memory as used now. A record that a download appended holds no claim to stay until something reads it.
    void keep(const std::string& name, std::uint64_t offset, std::vector<std::uint8_t> bytes, bool appended);
    void evict();
    void finishRequest(std::uint32_t request, std::span<const std::uint8_t> bytes, bool ok);

    content::FolderStoreFiles metadata;
    std::optional<content::Error> refused;
    std::map<std::string, std::uint64_t> segmentSizes;
    mutable std::map<std::pair<std::string, std::uint64_t>, Resident> resident;

    // The bytes in memory that no pin holds, which the budget bounds.
    std::uint64_t looseBytes = 0;
    std::uint64_t onlyBytes = 0;
    bool persistent = false;
    std::map<std::uint32_t, Load> loads;
    std::map<std::uint32_t, Request> requests;
    std::uint32_t nextId = 1;
};

} // namespace haylen::platform::web
