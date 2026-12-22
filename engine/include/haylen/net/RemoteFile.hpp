#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::net {

class RemoteFiles;

// A file of the network that its readers read in ranges through HTTP, which `RemoteFiles` opens. It keeps the bytes it brought in a file of a bounded size on the disk of the app, so a file of any size streams in bounded memory and storage, and the cache goes with it. A server that answers ranges serves every offset: a read brings its bytes and the read-ahead after them and evicts the bytes read longest ago, and a fetch that fails is tried again with a growing pause while a reader waits for it. A server that refuses ranges sends the whole file from its start, which must fit the cache, and a source without a size, such as a radio station, reads only forward, its oldest bytes giving their place to new ones once a reader passed them. A read waits for its bytes up to the timeout of the options and throws `std::runtime_error` past it, a read on the frame thread throws at once, and `isWaiting` lets a reader that must never wait, such as the decoder of a voice, read only once the bytes are there. Every thread may read at once.
class RemoteFile final : public io::PackageReader {
  public:
    // The bytes of one block of the cache, the unit that the cache keeps and evicts.
    static constexpr std::uint64_t kBlockBytes = std::uint64_t{64} * 1024;

    // The bytes after an offset that must be there before `isWaiting` answers false, as many as a decoder reads at once.
    static constexpr std::uint64_t kReadyBytes = std::uint64_t{64} * 1024;

    // The bytes that the cache holds, the bytes that a read brings after its own, and how long a read waits for bytes that do not arrive. The cache holds at least twice the read-ahead and a block more, and the read-ahead at least `kReadyBytes`.
    struct Options {
        std::uint64_t cacheBytes = std::uint64_t{32} << 20;
        std::uint64_t readAheadBytes = std::uint64_t{1} << 20;
        std::chrono::milliseconds timeout = std::chrono::seconds(30);
    };

    // How the server serves the file: in ranges, whole from its start with a size, or as a live source without a size.
    enum class Kind : std::uint8_t {
        Ranges,
        Whole,
        Live,
    };

    ~RemoteFile() override;

    RemoteFile(const RemoteFile&) = delete;
    RemoteFile& operator=(const RemoteFile&) = delete;

    // The size of the file, or the largest offset for a live source until it ended.
    [[nodiscard]] std::uint64_t getSize() const noexcept override;
    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;

    [[nodiscard]] Kind getKind() const noexcept;
    [[nodiscard]] const std::string& getAddress() const noexcept;

    // Sets the bytes that a read brings after its own, such as the seconds of a sound that its bitrate turns into bytes. Throws `std::invalid_argument` for a read-ahead below `kReadyBytes` or above what the cache holds twice with a block more.
    void setReadAhead(std::uint64_t bytes);

    // Fails every read that waits and every later one with the sentence, such as when the app stops.
    void close(const std::string& reason);

  private:
    friend class RemoteFiles;
    struct State;

    explicit RemoteFile(std::shared_ptr<State> value) noexcept;

    // Makes the file and its cache, which `connect` then opens with a request for the start of the file.
    [[nodiscard]] static std::shared_ptr<RemoteFile> make(const RemoteFiles& files, std::string address, const Options& options, std::filesystem::path cache);

    // Asks the server for the start of the file and waits for its answer up to the timeout, and throws its failure.
    void connect();

    std::shared_ptr<State> state;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::RemoteFile::Kind> : EnumTable<haylen::net::RemoteFile::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"ranges", Value::Ranges}, {"whole", Value::Whole}, {"live", Value::Live}}};
};

} // namespace haylen::core
