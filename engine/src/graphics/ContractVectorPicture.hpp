#pragma once

#include <vector>

#include "haylen/graphics/VectorPicture.hpp"
#include "haylen/graphics/VectorPictureClient.hpp"

namespace haylen::graphics {

// A picture that a format of a plugin opened through `haylen.graphics.VectorFormat`, which it releases as it ends.
class ContractVectorPicture final : public VectorPicture {
  public:
    explicit ContractVectorPicture(VectorPictureClient picture) : client(picture) {}
    ~ContractVectorPicture() override;

    ContractVectorPicture(const ContractVectorPicture&) = delete;
    ContractVectorPicture& operator=(const ContractVectorPicture&) = delete;

    [[nodiscard]] math::Vec2 getSize() const noexcept override;

    // Rasterizes into memory of exactly the pixels of the raster, which the image keeps without a copy.
    [[nodiscard]] Image rasterize(float scale) const override;
    [[nodiscard]] std::vector<VectorImage::Area> getAreas(float tolerance) const override;

  private:
    static void collect(void* user, const void* item);

    VectorPictureClient client;
};

} // namespace haylen::graphics
