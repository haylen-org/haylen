#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The values of a volume in a 3D texture, which every volume of the same data shares. Data that never changes takes a texture that keeps no copy, and the first change makes one whose slices change in place. `graphics::Device::follow` keeps it for as long as a volume does, so a GPU device that replaces a lost one takes the values again.
class VolumeImage3D final : public graphics::Device::Content {
  public:
    explicit VolumeImage3D(std::shared_ptr<const VolumeData3D> shown) noexcept;

    [[nodiscard]] const std::shared_ptr<const VolumeData3D>& getData() const noexcept {
        return data;
    }

    // Hands the slices that changed to the frame that draws next.
    void send(graphics::Device& device);

    // Lets go of the empty texture that a GPU device which replaced a lost one holds, so the next `send` makes another.
    void write(graphics::Device& device) override;

    // Another texture once the data changed for the first time or the device was replaced.
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }

  private:
    void make(graphics::Device& device, bool dynamic);

    std::shared_ptr<const VolumeData3D> data;
    graphics::Texture texture;
    bool changes = false;

    // The version of the values that the texture holds.
    std::uint64_t version = 0;
};

} // namespace haylen::graphics3d
