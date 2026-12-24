#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// An effect of the screen of a plugin that `haylen.graphics3d.ViewEffects3D` added, which hands every call of the renderer to the client of its object with the images of the view as the ids of `haylen.gpu.NativeInterop`. A call that fails throws the error of the contract, which ends the frame as a draw that fails does.
class ContractViewEffect3D final : public ViewEffect3D {
  public:
    explicit ContractViewEffect3D(ViewEffect3DClient value) noexcept : client(value) {}

    // Lets go of the object of the plugin once the effect leaves the renderer. A view that took the effect earlier in the frame then clears the images that it counts on, since the frame ends after the plugin may be gone.
    void close() noexcept {
        client = {};
    }

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Outputs getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    bool render(const Surfaces& surfaces) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    using Eyes = std::array<HaylenGraphics3DViewEffect3DEye, gpu::Device::kMultiviewViews>;

    static constexpr std::uint32_t kChannels = 0xFU;
    static constexpr std::size_t kMaxContactLights = 3;

    [[nodiscard]] static math::Vec4 toRow(const std::array<float, 4>& numbers) noexcept;

    // Fills the eyes that the contract hands over and returns those that the view has.
    static std::span<const HaylenGraphics3DViewEffect3DEye> writeEyes(std::span<const Eye> eyes, Eyes& written);
    static void clear(const Surfaces& surfaces, gpu::Device::Image image, math::Color color);
    void clearOutputs(const Surfaces& surfaces) const;
    static void collect(void* user, const void* item);

    ViewEffect3DClient client;

    // What the plugin last said that it writes, which the frame still reads after the plugin left.
    mutable Outputs outputs;
};

} // namespace haylen::graphics3d
