#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/net/RemoteFile.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class Http;

// Opens files of the network by their `http` and `https` addresses as `RemoteFile` readers, whose requests go to one HTTP client on the frame thread while its owner lasts and whose caches live in one folder. The `RemoteFilesPlugin` keeps the files of the app, which it serves as the file systems of the schemes `http` and `https`. Where the platform has no threads besides the frame thread, such as on a page, no read waits for its bytes: an open returns a file only once its server answered, and work that reads it runs again once its bytes arrived, through `RemoteFile::run` or the asynchronous loads of `assets::Manager`.
class RemoteFiles final {
  public:
    // The jobs and the client of the requests, the owner whose end drops every request that waits to start, the folder of the caches, the reason why the app cannot open files of the network, empty where it can, and whether a read may wait for its bytes, which only a platform with threads besides the frame thread allows.
    struct Setup {
        core::JobSystem& jobs;
        Http& client;
        core::Lifetime owner;
        std::filesystem::path folder;
        std::string refusal;
        bool waits = true;
    };

    // The thread that made the job system is the frame thread, whose opens and reads would stall the frames, so they throw where reads wait.
    explicit RemoteFiles(Setup value);

    RemoteFiles(const RemoteFiles&) = delete;
    RemoteFiles& operator=(const RemoteFiles&) = delete;

    // Makes the file and asks the server for its start without waiting for the answer, from any thread. Throws `std::invalid_argument` for an address that is not `http` or `https` and for options out of their bounds, `core::ContractError` with `unsupported` where the app cannot open files of the network, and `std::runtime_error` after `close` and for a cache that the storage cannot hold.
    [[nodiscard]] std::shared_ptr<RemoteFile> start(const std::string& address, const RemoteFile::Options& options);

    // Starts the file and waits for the answer of the server, which takes up to the timeout of the options, so it runs off the frame thread, such as on the I/O pool. Where reads cannot wait, it returns the file once its server answered and throws `io::PackageReader::Waiting` until then, so the caller opens it again in a later frame, such as an asynchronous load of an asset on a page. Throws what `start` and `RemoteFile::awaitAnswer` throw, and `std::runtime_error` on the frame thread where reads wait.
    [[nodiscard]] std::shared_ptr<RemoteFile> open(const std::string& address, const RemoteFile::Options& options);

    // Answers the callbacks of `RemoteFile::whenReady` of every file, once in each frame on the frame thread.
    void update();

    // Fails every file that it opened and every later open with the sentence, which the plugin does when the app stops.
    void close(const std::string& reason);

    // Throws `std::invalid_argument` for options out of their bounds.
    static void requireOptions(const RemoteFile::Options& options);

    [[nodiscard]] static bool isRemote(std::string_view address) noexcept;

    // The reason why the platform cannot open files of the network, or an empty string where it can.
    [[nodiscard]] const std::string& getRefusal() const noexcept {
        return setup.refusal;
    }

  private:
    friend class RemoteFile;

    // How long a file whose timeout passed waits for the open that hears so, which never comes once the work that asked for it ended.
    static constexpr std::chrono::seconds kForgotten{5};

    // A file that an open started where reads cannot wait, until its server answered or an open heard that its timeout passed.
    struct Arriving {
        std::string address;
        std::shared_ptr<RemoteFile> file{};
        std::chrono::steady_clock::time_point deadline;
    };

    [[nodiscard]] std::shared_ptr<RemoteFile> openArrived(const std::string& address, const RemoteFile::Options& options);

    Setup setup;
    std::mutex mutex;
    std::string closedReason;
    std::uint64_t opened = 0;
    std::vector<std::weak_ptr<RemoteFile>> files;
    std::vector<Arriving> arriving;

    // The files that one `update` serves, which only the frame thread touches.
    std::vector<std::shared_ptr<RemoteFile>> serving;
};

} // namespace haylen::net
