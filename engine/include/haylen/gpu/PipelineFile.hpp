#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/gpu/Api.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu {

// The file where a GPU device keeps the pipelines that its driver compiled between the runs of an app, so the next start takes them from there instead of compiling them again. A device opens one from `DeviceOptions::pipelineCache` with the driver it draws with, reads what an earlier run kept, and writes what it compiled since on a queue. A record beside the file names the graphics API, the adapter, the driver, the build of the app and the size and the checksum of the bytes, and a file whose record says anything else, such as one that a run was writing as it ended or one of a driver that was updated, reads as none and is written again. The record finds damage and age, and the driver still checks the bytes that it takes.
class PipelineFile final {
  public:
    // Where the files of an app lie, and the build of the app, which holds the engine it was linked with, so an app that was updated starts new files.
    struct Location {
        std::filesystem::path folder{};
        std::string build{};
    };

    // What compiles the pipelines: the graphics API, the adapter and the version of its driver, in the words of the graphics API.
    struct Driver {
        Api api = Api::None;
        std::string adapter{};
        std::string version{};
    };

    // What a file holds: the pipelines of the driver, or the code that a compiler of shaders made for the device, which Direct3D 12 keeps apart.
    enum class Content { Pipelines, Code };

    // The largest file that a device reads or writes. A device whose pipelines outgrow it starts over in the next run, so the pipelines that an app left behind never fill the storage.
    static constexpr std::size_t kMaxSize = 128ULL * 1024 * 1024;

    // A file without a location reads as none and writes nothing, as on a page, whose browser keeps the pipelines itself.
    PipelineFile(const std::optional<Location>& location, const Driver& driver, Content content = Content::Pipelines);
    ~PipelineFile();

    PipelineFile(const PipelineFile&) = delete;
    PipelineFile& operator=(const PipelineFile&) = delete;

    [[nodiscard]] bool isEnabled() const noexcept;

    // The bytes that an earlier run of the same build kept through the same driver, or none.
    [[nodiscard]] std::vector<std::byte> read() const;

    // Writes what the function gives on the queue, unless it gives no bytes or the bytes that the file already holds. The function runs on a worker, so it touches only what the device shares with other threads.
    void write(core::SerialQueue& queue, std::function<std::vector<std::byte>()> make);

    // Starts no further write and returns once the one that runs ended, so no write reaches a device that ended.
    void close() noexcept;

  private:
    struct State;

    std::shared_ptr<State> state;
};

} // namespace haylen::gpu
