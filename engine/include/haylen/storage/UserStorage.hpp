#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/storage/FileCodecClient.hpp"
#include "haylen/storage/NotFoundError.hpp"
#include "haylen/storage/WriteError.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::storage {

class FileLocks;

// Private, writable files of the current user and app. Writes are atomic, and `flush` makes them durable on platforms that buffer storage, such as the browser. A durable write also flushes the file and its folder to the disk before and after it replaces the file, so a loss of power leaves the old file or the new one, never an empty one. Temporary files that a crash left behind go when the storage opens, once they are old enough that no other process still writes them. Every call may run on any thread, and two writes of the same file never mix, also from another process, such as another app of an app group. A storage whose platform keeps the user data from the app, such as a web page whose user data another tab of the site holds, holds no file, so `exists` and `list` find none and the app goes on as in its first run, while every read, write, removal and flush throws `UnavailableError` with the sentence of the platform, so no save that is lost looks kept. Each operation has an asynchronous form, which runs on the I/O pool one at a time in the order it was queued and answers on the frame thread, so the frame thread never waits for the disk.
class UserStorage final {
  public:
    enum class Durability : std::uint8_t {
        Atomic,
        Durable,
    };

    // The answer of an asynchronous operation on the frame thread, with its value or its failure.
    template <typename T> using Done = std::function<void(core::Result<T>)>;

    UserStorage(core::JobSystem& owningJobs, std::filesystem::path folder, std::function<void()> onFlush = {}, std::string refusal = {});
    ~UserStorage();

    UserStorage(const UserStorage&) = delete;
    UserStorage& operator=(const UserStorage&) = delete;

    // Whether the app may use the user data, which the storage of an app whose platform keeps it answers with false.
    [[nodiscard]] bool isAvailable() const noexcept {
        return refusalReason.empty();
    }

    // The sentence of the platform that says why the app cannot use its user data, or an empty text while it can.
    [[nodiscard]] std::string_view getRefusal() const noexcept {
        return refusalReason;
    }

    // Encodes every file that the storage writes and decodes every file that it reads from now on, or keeps their bytes as they are for a client without an object. It changes only while no operation runs, as the storage plugin starts and once it stopped.
    void setCodec(FileCodecClient value) noexcept {
        codec = value;
    }

    // The folder of the files, where Lua writes through the `fs` module of Varn too, so a storage without the user data refuses to name it.
    [[nodiscard]] const std::filesystem::path& getRoot() const;
    [[nodiscard]] bool exists(std::string_view path) const;

    // The reads throw `NotFoundError` for a file that does not exist.
    [[nodiscard]] std::vector<std::uint8_t> read(std::string_view path) const;
    [[nodiscard]] std::string readText(std::string_view path) const;

    // Opens a file to read it in ranges, so a file of any size streams in bounded memory. The reader goes on with the bytes that the file had when it opened, also once a write replaced it or it was removed. A storage with a codec decodes the whole file first and reads it from memory.
    [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const;

    // Throws `WriteError` with the reason of the system for a file that was not written, which keeps its previous content.
    void write(std::string_view path, std::span<const std::uint8_t> bytes, Durability durability = Durability::Atomic);
    void writeText(std::string_view path, std::string_view text, Durability durability = Durability::Atomic);

    // Removes a file or an empty folder, and returns whether it removed something. Throws `std::runtime_error` for a file that the system keeps, such as one that another program holds on Windows.
    bool remove(std::string_view path);
    [[nodiscard]] std::vector<std::string> list(std::string_view folder) const;
    void flush();

    core::TaskHandle readAsync(std::string path, Done<std::vector<std::uint8_t>> done, core::Lifetime owner = {});
    core::TaskHandle readTextAsync(std::string path, Done<std::string> done, core::Lifetime owner = {});

    // Parses the file on the I/O pool, and a failure names the file with the line and the column of the mistake.
    core::TaskHandle readJsonAsync(std::string path, Done<core::Json> done, core::Lifetime owner = {});
    core::TaskHandle writeAsync(std::string path, std::vector<std::uint8_t> bytes, Done<void> done, core::Lifetime owner = {});
    core::TaskHandle writeTextAsync(std::string path, std::string text, Done<void> done, core::Lifetime owner = {});

    // Throws `std::invalid_argument` at once for a string or key that is not valid UTF-8 and a number that is not finite, which JSON cannot hold.
    core::TaskHandle writeJsonAsync(std::string path, core::Json value, Done<void> done, core::Lifetime owner = {});
    core::TaskHandle removeAsync(std::string path, Done<bool> done, core::Lifetime owner = {});
    core::TaskHandle listAsync(std::string folder, Done<std::vector<std::string>> done, core::Lifetime owner = {});

    // Runs the work on the I/O pool once every operation queued before it finished, and hands its value or its failure to the answer on the frame thread, unless the owner ended first. The end of the owner drops the answer alone, so a save that a scene asks for as it leaves still reaches the disk. A durable operation commits the user storage with `flush` on the I/O pool before it answers, and a failure of the commit is its answer. Other storage classes, such as the save slots, queue their operations here.
    template <typename Work> core::TaskHandle queue(Work&& work, Done<std::invoke_result_t<Work&>> done, Durability durability, core::Lifetime owner) {
        using Value = std::invoke_result_t<Work&>;
        // clang-format off
        return operations.post([this, work = std::forward<Work>(work), done = std::move(done), durability, owner]() mutable {
            auto result = std::make_shared<core::Result<Value>>(core::Result<Value>::attempt(work));
            if (result->isOk() && durability == Durability::Durable) {
                if (core::Result<void> committed = core::Result<void>::attempt([this] { flush(); }); !committed.isOk()) {
                    *result = std::move(committed).getFailure();
                }
            }

            jobs.postToFrame([done = std::move(done), result] { done(std::move(*result)); }, owner);
        });
        // clang-format on
    }

    // Returns once every queued operation finished, running the ones that no worker started on the calling thread, and returns the first failure that escaped an operation.
    [[nodiscard]] std::exception_ptr drain();

  private:
    // How old a temporary file is before the storage takes it for one that a crash left behind, since another process may still write a younger one.
    static constexpr std::chrono::hours kStaleAge{1};

    [[nodiscard]] static std::string makeWriter();
    [[nodiscard]] std::filesystem::path resolve(std::string_view path) const;

    // Throws `UnavailableError` with the sentence of the platform while it keeps the user data from the app.
    void requireAvailable() const;

    // Writes the bytes to the temporary sibling and moves it over the file, and returns why a step failed, or nothing once the file holds the bytes.
    [[nodiscard]] std::optional<WriteError::Reason> replace(const std::filesystem::path& file, const std::filesystem::path& temporary, std::span<const std::uint8_t> bytes, Durability durability);
    [[nodiscard]] static std::optional<WriteError::Reason> writeWhole(const std::filesystem::path& file, std::span<const std::uint8_t> bytes, Durability durability);
    [[nodiscard]] static WriteError::Reason reasonOf(const std::error_code& error);
    void removeTemporaryFiles() noexcept;

    // Returns every byte that a call of the codec writes into the sink that it receives.
    template <typename Convert> [[nodiscard]] static std::vector<std::uint8_t> convert(const Convert& call);

    FileCodecClient codec;
    core::JobSystem& jobs;
    std::filesystem::path root;
    std::function<void()> persist;
    std::string refusalReason;

    // Names the temporary files of this storage apart from those of another process that writes the same folder.
    std::string writer = makeWriter();
    std::atomic<std::uint64_t> writeCount = 0;
    std::unique_ptr<FileLocks> locks;
    core::SerialQueue operations;
};

} // namespace haylen::storage
