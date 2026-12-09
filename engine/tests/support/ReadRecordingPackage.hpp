#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::test {

// A package that reads the files of another one and keeps the path of every file that a reader opens with the thread that opened it, so a test sees where the engine reads a file, and can hold the readers of some files to see what the engine does while they read.
class ReadRecordingPackage final : public io::Package {
  public:
    using Read = std::pair<std::string, std::thread::id>;

    explicit ReadRecordingPackage(std::shared_ptr<io::Package> read) : inner(std::move(read)) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return inner->getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override {
        return inner->exists(path);
    }
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
        return inner->getFileSize(path);
    }
    [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
        return inner->list(directory);
    }
    [[nodiscard]] std::optional<std::filesystem::path> getDirectory() const override {
        return inner->getDirectory();
    }
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return inner->getLocation();
    }

    // The files that readers opened so far, in the order they opened them.
    [[nodiscard]] std::vector<Read> getReads() const;

    // Holds every reader of a file whose path starts with the prefix until `releaseReads`, or for at most `kHoldBound`, so a test that fails before it releases them still ends.
    void holdReads(std::string prefix);
    void releaseReads();

    static constexpr std::chrono::seconds kHoldBound{10};

  private:
    std::shared_ptr<io::Package> inner;
    mutable std::mutex mutex;
    mutable std::condition_variable released;
    mutable std::vector<Read> reads;
    std::string held;
    bool holding = false;
};

} // namespace haylen::test
