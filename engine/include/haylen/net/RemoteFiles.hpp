#pragma once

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

class HttpClient;

// Opens files of the network by their `http` and `https` addresses as `RemoteFile` readers, whose requests go to one HTTP client on the frame thread while its owner lasts and whose caches live in one folder. The `RemoteFilesPlugin` keeps the files of the app, which it serves as the file systems of the schemes `http` and `https`. A platform without threads besides the frame thread, such as the page of a browser, cannot wait for the network while a decoder reads, so its files refuse to open with the reason, and the app plays such sources through the media player of the platform.
class RemoteFiles final {
  public:
    // The jobs and the client of the requests, the owner whose end drops every request that waits to start, the folder of the caches and the reason why the platform cannot open files of the network, empty where it can.
    struct Setup {
        core::JobSystem& jobs;
        HttpClient& client;
        core::Lifetime owner;
        std::filesystem::path folder;
        std::string refusal;
    };

    // The thread that made the job system is the frame thread, whose opens and reads would stall the frames, so they throw.
    explicit RemoteFiles(Setup value);

    RemoteFiles(const RemoteFiles&) = delete;
    RemoteFiles& operator=(const RemoteFiles&) = delete;

    // Asks the server for the start of the file and opens it once the answer arrives, which takes up to the timeout of the options, so it runs off the frame thread, such as on the I/O pool. Throws `std::invalid_argument` for an address that is not `http` or `https` and for options out of their bounds, `core::ContractError` with `unsupported` on a platform that refuses files of the network, and `std::runtime_error` on the frame thread, after `close`, for a server that answers with an error, a whole file larger than the cache or no answer in time.
    [[nodiscard]] std::shared_ptr<RemoteFile> open(const std::string& address, const RemoteFile::Options& options);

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

    Setup setup;
    std::mutex mutex;
    std::string closedReason;
    std::uint64_t opened = 0;
    std::vector<std::weak_ptr<RemoteFile>> files;
};

} // namespace haylen::net
