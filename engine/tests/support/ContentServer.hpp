#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "support/LoopbackPeer.hpp"
#include "support/LoopbackServer.hpp"

namespace haylen::test {

// A local HTTP server that serves the files of a folder the way a content delivery network serves protected content: whole or by a single byte range, with a strong validator per file and `If-Range`. It can also misbehave on purpose, ignoring ranges, sending files without their sizes, answering with another status, marking its validators as weak, dropping the connection part way, stalling or answering another range, and it records every request so tests see what a client asked for.
class ContentServer final {
  public:
    struct Exchange {
        std::string path;
        std::optional<std::uint64_t> first{};
        std::optional<std::uint64_t> last{};
        int status = 0;
        std::uint64_t bytes = 0;
    };

    explicit ContentServer(std::filesystem::path servedFolder);
    ~ContentServer();

    ContentServer(const ContentServer&) = delete;
    ContentServer& operator=(const ContentServer&) = delete;

    // The address of the folder, ending with a slash.
    [[nodiscard]] std::string getUrl() const;
    [[nodiscard]] const std::filesystem::path& getFolder() const noexcept {
        return folder;
    }

    // Gives the file a new validator, as a server does when a file changes.
    void touch(const std::string& path);

    // Answers every range with the whole file, as a server without ranges does.
    void setIgnoresRanges(bool value) noexcept {
        ignoresRanges = value;
    }

    // Answers every request with the whole file without its size, ending the body by closing the connection, as a live source such as a radio station does.
    void setLive(bool value) noexcept {
        live = value;
    }

    // Answers the requests of a path with a status and no body, and a status of 0 answers them with the file again.
    void setStatus(const std::string& path, int status);

    // Closes the connection of the next responses longer than this many bytes once they sent that many.
    void dropAfter(std::uint64_t bytes, int times = 1) noexcept;

    // Waits before every body, longer than any test lets a request take.
    void setStalls(bool value) noexcept {
        stalls = value;
    }

    // Waits this many milliseconds before every body, so requests that a client makes at once overlap.
    void setDelay(int milliseconds) noexcept {
        delay = milliseconds;
    }

    // The requests that the server answers now.
    [[nodiscard]] int getAnswering() const noexcept {
        return concurrent;
    }

    // The most requests that the server answered at once.
    [[nodiscard]] int getMostConcurrent() const noexcept {
        return mostConcurrent;
    }

    // Marks the validators as weak, which `If-Range` never matches.
    void setWeakValidators(bool value) noexcept {
        weak = value;
    }

    // Answers ranges one byte later than asked.
    void setShiftsRanges(bool value) noexcept {
        shiftsRanges = value;
    }

    [[nodiscard]] std::vector<Exchange> getExchanges() const;
    [[nodiscard]] std::uint64_t getSentBytes() const;
    void clearExchanges();

  private:
    static constexpr int kStallMilliseconds = 3000;
    static constexpr std::size_t kBodyChunk = 64U * 1024U;

    // What an answer sends: its status, its header fields after the status line and the part of the file of its body.
    struct Answer {
        int status = 0;
        std::string fields{};
        std::uint64_t offset = 0;
        std::uint64_t length = 0;
    };

    [[nodiscard]] static bool readRange(std::string_view spec, std::uint64_t& first, std::uint64_t& last);
    [[nodiscard]] static std::string_view getReason(int status);

    // Answers the requests of one connection in order, until the client hangs up or an answer ends the connection.
    void serveConnection(LoopbackPeer& peer);

    // Answers one request, and answers whether the connection may carry the next one.
    bool serve(LoopbackPeer& peer, const std::string& head);
    bool respond(LoopbackPeer& peer, const std::string& head);

    // Sends the head and the body of a file answer, which a drop ends early, and answers whether the whole body went out.
    bool sendFile(LoopbackPeer& peer, const std::filesystem::path& file, const Answer& answer, std::uint64_t limit, Exchange& exchange);

    [[nodiscard]] std::string getValidator(const std::string& path);
    std::shared_ptr<Exchange> record(Exchange exchange);
    void addBytes(Exchange& exchange, std::uint64_t bytes);

    std::filesystem::path folder;
    std::atomic<bool> ignoresRanges = false;
    std::atomic<bool> live = false;
    std::atomic<bool> stalls = false;
    std::atomic<int> delay = 0;
    std::atomic<int> concurrent = 0;
    std::atomic<int> mostConcurrent = 0;
    std::atomic<bool> shiftsRanges = false;
    std::atomic<bool> weak = false;
    std::atomic<std::uint64_t> dropBytes = 0;
    std::atomic<int> drops = 0;
    std::atomic<bool> stopping = false;
    mutable std::mutex mutex;
    std::map<std::string, int> versions;
    std::map<std::string, int> statuses;
    std::vector<std::shared_ptr<Exchange>> exchanges;

    // Declared last, so its handlers end before what they touch goes.
    LoopbackServer server;
};

} // namespace haylen::test
