#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The readback of every device: a copy that the device made into a staging object of its graphics API, which `poll` maps once the GPU finished it, without waiting for it. The pixels of a render target come in the layout of the read, red, green, blue and alpha from the top row, and the bytes of a buffer come as they are. A copy that the GPU could not finish, as on a lost device, fails with one sentence.
class MappedReadback final : public Device::Readback {
  public:
    // The bytes of a finished copy that a staging object mapped, whose rows lie `rowPitch` bytes apart.
    struct Mapping {
        std::span<const std::byte> bytes;
        std::size_t rowPitch = 0;
    };

    // The staging object of one graphics API that holds a copy.
    class Staging {
      public:
        enum class Status : std::uint8_t {
            Copying,
            Mapped,
            Failed,
        };

        Staging() = default;
        Staging(const Staging&) = delete;
        Staging& operator=(const Staging&) = delete;
        virtual ~Staging() = default;

        // Maps the copy once the GPU finished it and fills the mapping, answers `Copying` while the GPU works on it, and `Failed` when the GPU never finishes it.
        [[nodiscard]] virtual Status map(Mapping& mapping) = 0;

        // Lets go of the mapping once its bytes were handed over.
        virtual void unmap() noexcept = 0;
    };

    // The pixels that the copy of a render target holds.
    struct Pixels {
        Device::PixelFormat format = Device::PixelFormat::Rgba8;
        Device::ReadbackLayout layout = Device::ReadbackLayout::Rgba8;
        int width = 0;
        int height = 0;
    };

    // The copy of a range of a buffer of the size.
    MappedReadback(std::unique_ptr<Staging> copy, std::size_t bytes) noexcept;

    // The copy of the top left pixels of a render target.
    MappedReadback(std::unique_ptr<Staging> copy, const Pixels& image) noexcept;

    // The readbacks of a device that was lost before the copy, which hold no staging object and fail as a copy that the GPU never finishes.
    [[nodiscard]] static std::unique_ptr<MappedReadback> lostImage();
    [[nodiscard]] static std::unique_ptr<MappedReadback> lostBuffer();

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

  private:
    static constexpr std::string_view kFailure = "The GPU could not hand over {}, as when its device is lost. Read again once the app has its new graphics device.";

    [[nodiscard]] std::vector<std::uint8_t> convert(const Mapping& mapping) const;

    std::unique_ptr<Staging> staging;
    std::optional<Pixels> pixels;
    std::size_t size = 0;
    bool delivered = false;
};

} // namespace haylen::gpu
