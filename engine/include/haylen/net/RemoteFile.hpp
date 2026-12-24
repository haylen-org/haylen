#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::net {

class RemoteFiles;

// A file of the network that its readers read in ranges through HTTP, which `RemoteFiles` opens. It keeps the bytes it brought in a file of a bounded size in the storage of the app, so a file of any size streams in bounded memory and storage, and the cache goes with it. A server that answers ranges serves every offset: a read brings its bytes and the read-ahead after them and evicts the bytes read longest ago, and a fetch that fails is tried again with a growing pause while a reader waits for it. A server that refuses ranges sends the whole file from its start, which must fit the cache, and a source without a size, such as a radio station, reads only forward, its oldest bytes giving their place to new ones once a reader passed them. Where the platform has threads besides the frame thread, a read waits for its next bytes up to the timeout of the options and throws `Error` past it, and a read on the frame thread throws at once. Where it has none, such as on a page, nothing waits: a read whose bytes have not arrived throws `Waiting`, and `run` repeats the work that read once they arrived. In both, `isWaiting` lets a reader that must never wait, such as the decoder of a voice, read only once the bytes are there. Every thread may read at once.
class RemoteFile final : public io::PackageReader {
  public:
    // The bytes of one block of the cache, the unit that the cache keeps and evicts.
    static constexpr std::uint64_t kBlockBytes = std::uint64_t{64} * 1024;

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

    // The code of a server that did not answer, or of bytes that did not arrive, within the timeout of the options.
    static constexpr std::string_view kTimeout = "timeout";

    // Why a file brought no bytes: the code `kTimeout`, the name of the code of `Http::Failure` for a connection that failed, `core::Failure::kCancelled` for a file that closed and `core::Failure::kFailed` for every other reason, such as a status that refuses the file.
    class Error final : public std::runtime_error, public core::FailureSource {
      public:
        explicit Error(core::Failure reason);

        [[nodiscard]] core::Failure getFailure() const override;

      private:
        core::Failure failure;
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

    // Waits for the answer of the server to the request for the start of the file, which tells its kind and its size, up to the timeout, and throws `Error` with its failure. Where reads cannot wait, it throws `Waiting` at the offset 0 until the answer arrived.
    void awaitAnswer();

    // Calls `done` on the frame thread once the bytes after the offset that `isWaiting` asks for arrived, with the failure of the file instead when it failed or nothing arrived for the timeout, unless the owner ended first. The calls come in the frame after the bytes, from `RemoteFiles::update`.
    void whenReady(std::uint64_t offset, std::function<void(core::Result<void>)> done, core::Lifetime owner);

    // Runs work that reads the file on the I/O pool and hands its value to `done` on the frame thread, unless the owner ended first. Where reads cannot wait, the work stops with `Waiting` and runs again once the bytes that it stopped at arrived, so it must be work that runs again from its start, such as reading the header of a sound.
    template <typename T> static void run(std::shared_ptr<RemoteFile> file, std::function<T()> work, std::function<void(core::Result<T>)> done, core::Lifetime owner) {
        core::JobSystem& jobs = file->getJobs();

        // clang-format off
        jobs.run([work]() -> Step<T> {
            try {
                return Step<T>{.value = work(), .waitAt = std::nullopt};
            } catch (const Waiting& waiting) {
                return Step<T>{.value = std::nullopt, .waitAt = waiting.getOffset()};
            }
        }, [file, work, done, owner](core::Result<Step<T>> step) {
            if (!step.isOk()) {
                done(std::move(step).getFailure());
                return;
            }

            Step<T> made = std::move(step).getValue();
            if (made.value) {
                done(std::move(*made.value));
                return;
            }

            file->whenReady(*made.waitAt, [file, work, done, owner](core::Result<void> ready) {
                if (!ready.isOk()) {
                    done(std::move(ready).getFailure());
                    return;
                }

                run<T>(file, work, done, owner);
            }, owner);
        }, {.owner = owner, .pool = core::JobSystem::Pool::Io});
        // clang-format on
    }

  private:
    friend class RemoteFiles;
    struct State;

    // What one run of the work of `run` gave: its value, or the offset whose bytes it waits for.
    template <typename T> struct Step {
        std::optional<T> value;
        std::optional<std::uint64_t> waitAt;
    };

    explicit RemoteFile(std::shared_ptr<State> value) noexcept;

    // Makes the file and its cache, which `start` then opens with a request for the start of the file.
    [[nodiscard]] static std::shared_ptr<RemoteFile> make(const RemoteFiles& files, std::string address, const Options& options, std::filesystem::path cache);

    // Asks the server for the start of the file, whose answer `awaitAnswer` waits for.
    void start();

    // Calls the callbacks of `whenReady` whose bytes arrived, whose file failed or whose time ran out, on the frame thread.
    void serve();

    [[nodiscard]] core::JobSystem& getJobs() const noexcept;

    std::shared_ptr<State> state;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::RemoteFile::Kind> : EnumTable<haylen::net::RemoteFile::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"ranges", Value::Ranges}, {"whole", Value::Whole}, {"live", Value::Live}}};
};

} // namespace haylen::core
