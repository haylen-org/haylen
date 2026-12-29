#pragma once

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The edge lines of 3D views, which draw the lines of a drawing over the light of the scene, along the silhouettes, the creases and the borders of its instances, such as for a cartoon, a comic or a technical drawing with a paper of its own behind the lines. The lines take their width in points of the screen, so they stay as wide at every distance. The 3D renderer offers one with the default options under the name `edgeLines`.
class EdgeLines3D final : public ShaderEffect3D {
  public:
    // The color of the lines, black by default, and their width in points, the step away from its plane that draws a line where a surface ends in front of another, as a share of its distance, the turn between two normals that draws a line along a crease, in radians, the step of brightness that draws a line along a color, whether the border between two instances draws one, the color that covers the surfaces and the sky behind the lines by its alpha, none by default, and the distance in meters where the lines end, where 0 draws them at every distance. A step or a turn of 0 draws no line of its kind.
    struct Options {
        // The widest line in points.
        static constexpr float kMaxWidth = 16.0F;

        math::Color color{0.0F, 0.0F, 0.0F, 1.0F};
        float width = 1.0F;
        float depth = 0.02F;
        float normal = 0.6F;
        float brightness = 0.0F;
        bool instances = true;
        math::Color background{0.0F, 0.0F, 0.0F, 0.0F};
        float maxDistance = 0.0F;

        // Throws `std::invalid_argument` for a width that is not above 0 and at most 16, a turn above half a turn, or any other number that is negative or not finite.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit EdgeLines3D(graphics::Device& device);
    EdgeLines3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;

  private:
    Options options;
};

} // namespace haylen::graphics3d
