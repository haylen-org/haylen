#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace haylen::graphics {

class Device;

// A thing on the GPU whose larger levels load once the frames need them, such as a texture with its mip levels or a mesh with its levels of detail, which `Device::addStreamedResource` follows under the one budget of the device. The thing holds one of its starts at a time, a level with every smaller one, and always at least the smallest start, so it draws from its first frame on. Every call but those of `Load` comes on the frame thread.
class StreamedResource {
  public:
    // What `Device::getStreaming` counts the thing as.
    enum class Kind : std::uint8_t {
        Texture,
        Mesh,
    };

    // A level that the thing may start at, with the bytes that the GPU holds of it then.
    struct Start {
        int level = 0;
        std::size_t bytes = 0;
    };

    // The levels of a start on their way to the GPU, which hold on to everything that they read, since a load that nothing waits for anymore still ends its job.
    class Load {
      public:
        virtual ~Load() = default;

        // Reads the bytes on a worker of the I/O pool. Throws `io::PackageReader::Waiting` where the reads cannot wait, and runs again from the start once `isWaiting` tells that the bytes at its offset arrived.
        virtual void read() = 0;
        [[nodiscard]] virtual bool isWaiting(std::uint64_t offset) const noexcept = 0;

        // Turns the bytes into what the GPU takes, on a worker of the task pool.
        virtual void decode() = 0;
    };

    virtual ~StreamedResource() = default;

    [[nodiscard]] virtual Kind getKind() const noexcept = 0;

    // The file that messages name.
    [[nodiscard]] virtual std::string_view getFile() const noexcept = 0;

    // The starts from the whole thing down to the smallest one.
    [[nodiscard]] virtual std::span<const Start> getStarts() const noexcept = 0;

    // Keeps the thing alive while the device works on it, or returns null once nothing holds it, which ends its streaming.
    [[nodiscard]] virtual std::shared_ptr<const void> hold() const noexcept = 0;

    // Takes what the draws asked for since the last call, as a place among the starts, or nothing when no draw showed the thing. The place that it wanted before lets a thing at the edge between two starts keep the one it has.
    [[nodiscard]] virtual std::optional<std::size_t> takeRequest(std::size_t wanted) noexcept = 0;

    // Makes the load of a start.
    [[nodiscard]] virtual std::unique_ptr<Load> makeLoad(std::size_t start) const = 0;

    // Shows the start that a load of `makeLoad` brought, or the smallest one, which needs no load, in the place of the one that the thing holds.
    virtual void show(Device& device, std::size_t start, Load& load) = 0;
    virtual void showSmallest(Device& device) = 0;

    // Shows the smallest start again on a GPU device that replaced a lost one and holds nothing of the thing. Returns false when that start has to load first, which the streaming then does as it loads any other.
    [[nodiscard]] virtual bool restore(Device& device) = 0;
};

} // namespace haylen::graphics
