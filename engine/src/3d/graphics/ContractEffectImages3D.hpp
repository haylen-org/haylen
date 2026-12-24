#pragma once

#include <string_view>

#include "haylen/3d/graphics/EffectImages3D.hpp"
#include "haylen/3d/graphics/EffectImages3DClient.hpp"
#include "haylen/3d/graphics/EffectImages3DProvider.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// Hands an effect or an antialiasing of a plugin the images that a view keeps for it, as ids of the contract, while it draws one frame. It checks each request, since a plugin of any language may ask for any size and format.
class ContractEffectImages3D final : public EffectImages3DProvider {
  public:
    ContractEffectImages3D(const EffectImages3D& kept, const gpu::Device::Capabilities& device) noexcept : images(kept), capabilities(device) {}

    [[nodiscard]] EffectImages3DClient::Image get(std::string_view name, const EffectImages3DClient::Shape& shape) override;
    [[nodiscard]] EffectImages3DClient::Turns getTurns(std::string_view name, const EffectImages3DClient::Shape& shape) override;
    [[nodiscard]] EffectImages3DClient::Image getLast(std::string_view name, const EffectImages3DClient::Shape& shape) override;

  private:
    // The shape of a request in the form of the renderer. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a request that no image of the device meets.
    [[nodiscard]] EffectImages3D::Shape check(std::string_view name, const EffectImages3DClient::Shape& shape) const;

    const EffectImages3D& images;
    const gpu::Device::Capabilities& capabilities;
};

} // namespace haylen::graphics3d
