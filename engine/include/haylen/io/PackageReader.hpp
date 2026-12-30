#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace haylen::io {

// Random access to one file of a package, which reads only the bytes it is asked for, so files of any size stream in bounded memory. Several threads may read through one reader at once.
class PackageReader {
  public:
    // The bytes after an offset that `isWaiting` asks about.
    static constexpr std::uint64_t kReadyBytes = std::uint64_t{64} * 1024;

    // The failure of a read whose bytes have not arrived, from a reader on a platform where reads cannot wait, such as a file of the network on a page, with the offset that the read stopped at. A reader that meets it stops its work and does it again once `isWaiting` answers false for the offset. An open of a file whose source has not answered yet fails the same way at the offset 0, and the caller opens the file again in a later frame.
    class Waiting final : public std::runtime_error {
      public:
        Waiting(const std::string& message, std::uint64_t at) : std::runtime_error(message), offset(at) {}

        [[nodiscard]] std::uint64_t getOffset() const noexcept {
            return offset;
        }

      private:
        std::uint64_t offset;
    };

    virtual ~PackageReader() = default;

    [[nodiscard]] virtual std::uint64_t getSize() const noexcept = 0;

    // Reads the bytes at an offset into the target and returns how many it read, which is fewer than the target holds only at the end of the file. A reader that cannot wait throws `Waiting` for bytes that have not arrived.
    [[nodiscard]] virtual std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) = 0;

    // Tells whether some of the `kReadyBytes` after the offset, up to the end of the file, have not arrived yet, such as those of a file of the network, and starts bringing them, so a reader that must never wait, such as the decoder of a voice, reads at most that much at once and only once it is there. A file whose bytes are always there answers false.
    [[nodiscard]] virtual bool isWaiting(std::uint64_t offset) noexcept;

    // Tells the same of a whole range of the file, up to the end of the file, and starts bringing all of it. A reader that brings a range with one request answers it itself, and any other asks `isWaiting` along the range.
    [[nodiscard]] virtual bool isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept;

    // Fills the whole target from an offset, and throws `std::runtime_error` when the file ends first.
    void readExactly(std::uint64_t offset, std::span<std::uint8_t> target);

    // Fills the whole target like `readExactly` for a load that comes back later: a failure that passes, such as that of a server that did not send its bytes in time, throws `Waiting` while `isWaiting` tells that some of them are still on their way.
    void readOrWait(std::uint64_t offset, std::span<std::uint8_t> target);

    // Returns a range of the file, or the whole file. Throws `std::runtime_error` for a range that the file does not hold or that is larger than `Package::kMaxReadSize`.
    [[nodiscard]] std::vector<std::uint8_t> readRange(std::uint64_t offset, std::uint64_t length);
    [[nodiscard]] std::vector<std::uint8_t> readWhole() {
        return readRange(0, getSize());
    }
};

} // namespace haylen::io
