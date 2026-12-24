#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The effect that lays a `Water3D` between a camera under its surface and what the view shows, on the light of the scene. The water gives it to the views whose camera stands under it or close over it, and the effect reads the waves and the color of the material of the water.
class Underwater3D final : public ShaderEffect3D {
  public:
    // The distance at which water keeps the share of its color when its material gives 0 for it, in meters.
    static constexpr float kClearDistance = 10.0F;

    // The lens of a camera is its near plane, whose corners lie up to this many near distances from the eye.
    static constexpr float kLensReach = 4.0F;

    explicit Underwater3D(graphics::Device& device);

    // Sets the water with the height of its surface at rest and the meters that its waves reach above and below it.
    void setWater(const Material3D& value, float height, float waves);

    // A number that changes with what a view under the water shows of it: its color, its clearness and its height, and for a view whose lens the waves may cross, everything that its material holds.
    [[nodiscard]] std::uint64_t getRevision(bool sunk) const;

    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;

  private:
    // The light of the sky and that of the suns of the world on the water, as the illuminance of a surface that faces up, which `water3d_depths` of the water surface shader adds up the same way.
    struct Light {
        math::Vec3 sky{};
        math::Vec3 suns{};
    };

    [[nodiscard]] static Light gatherLight(const Frame& frame);

    std::optional<Material3D> water{};
    float level = 0.0F;
    float reach = 0.0F;
};

} // namespace haylen::graphics3d
