#pragma once

#include <span>

#include "3d/graphics/VolumeSpaces3D.hpp"
#include "3d/graphics/VolumeTransfer3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The transfer function and the empty space of one volume, with the small textures that its shader reads them from. They change while a person drags a control, so a change writes into the same textures. `graphics::Device::follow` keeps them for as long as the volume does.
class VolumeTables3D final : public graphics::Device::Content {
  public:
    void buildTransfer(std::span<const Volume3D::TransferPoint> points);
    void buildSpaces(const VolumeData3D& data, const VolumeSpaces3D::Reach& reach);

    [[nodiscard]] const VolumeTransfer3D& getTransfer() const noexcept {
        return transfer;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return spaces.isEmpty();
    }

    // Hands what changed to the frame that draws next.
    void send(graphics::Device& device);

    // Hands everything to a GPU device that replaced a lost one.
    void write(graphics::Device& device) override;

    [[nodiscard]] const graphics::Texture& getTransferTexture() const noexcept {
        return transferTexture;
    }

    // Another texture once data with other counts of blocks takes the place of the one before.
    [[nodiscard]] const graphics::Texture& getSpacesTexture() const noexcept {
        return spacesTexture;
    }

  private:
    void sendTransfer(graphics::Device& device);
    void sendSpaces(graphics::Device& device);

    VolumeTransfer3D transfer;
    VolumeSpaces3D spaces;
    VolumeData3D::Size counts;
    VolumeData3D::Size sentCounts;
    graphics::Texture transferTexture;
    graphics::Texture spacesTexture;
    bool transferChanged = false;
    bool spacesChanged = false;
};

} // namespace haylen::graphics3d
