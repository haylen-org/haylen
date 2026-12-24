#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <system_error>

namespace haylen::content {

// One open file of a local content store, through the files of the system of the build, read at any offset by several threads at once without a lock, appended to, and made durable with the call of the system that flushes it to the disk.
class StoreFile final {
  public:
    enum class Mode : std::uint8_t {
        Read,
        Append,
        Replace,
    };

    // Opens a file to read, creates it or opens it to append, or creates it empty to write it whole. Throws `content::Error` with the code of the failure: `PermissionDenied`, `DiskFull` or `CacheCorrupt`.
    StoreFile(const std::filesystem::path& file, Mode mode);
    ~StoreFile();

    StoreFile(const StoreFile&) = delete;
    StoreFile& operator=(const StoreFile&) = delete;

    // Fills the whole target from an offset, and throws `CacheCorrupt` when the file ends first.
    void readAt(std::uint64_t offset, std::span<std::uint8_t> target) const;

    // Writes the bytes at the end of the file and returns the offset where they start.
    std::uint64_t append(std::span<const std::uint8_t> bytes);

    void sync();

    // Closes the file and throws like a write when the system reports only now that it could not keep the bytes, as a folder on a network drive does. A file that a write did not sync closes this way before anything trusts it, since the destructor reports nothing. No other call follows it.
    void close();
    void truncate(std::uint64_t size);
    [[nodiscard]] std::uint64_t getSize() const;

    // Whether the platform removed the file from its folder while it was open, which keeps its bytes for this process alone until it closes.
    [[nodiscard]] bool isRemoved() const;

    // Moves a file into the place of another one, or to a free place, in one step, and returns the error of the system, which is empty once it did. Whoever has the replaced file open goes on reading its bytes.
    [[nodiscard]] static std::error_code replace(const std::filesystem::path& source, const std::filesystem::path& target);

    // Whether the system refused a file because the device is full or the person used up their share of it.
    [[nodiscard]] static bool isFull(const std::error_code& error) noexcept;

    // Makes the entries of a folder durable, so a file created in it survives a loss of power. Windows keeps them with the files.
    static void syncFolder(const std::filesystem::path& folder);

  private:
    [[noreturn]] void fail(const char* action) const;

    // The open file as the system of the build holds it, which `posix/StoreFile.cpp` and `windows/StoreFile.cpp` define.
    struct Native;

    std::filesystem::path path;
    std::unique_ptr<Native> native;
};

} // namespace haylen::content
