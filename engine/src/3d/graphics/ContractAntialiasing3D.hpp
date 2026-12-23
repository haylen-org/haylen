#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/Antialiasing3DClient.hpp"

namespace haylen::graphics3d {

// An antialiasing method of a plugin that `haylen.graphics3d.Antialiasings3D` added, which hands every call of the renderer to the client of its object with the images of the view as the ids of `haylen.gpu.NativeInterop`. A call that fails throws the error of the contract, which ends the frame as a draw that fails does.
class ContractAntialiasing3D final : public Antialiasing3D {
  public:
    // Asks the method once what it reads of a view.
    explicit ContractAntialiasing3D(Antialiasing3DClient value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    Antialiasing3DClient client;
    Needs needs;
};

} // namespace haylen::graphics3d
