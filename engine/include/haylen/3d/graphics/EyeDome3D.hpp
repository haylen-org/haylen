#pragma once

#include "haylen/3d/graphics/ShaderEffect3D.hpp"

namespace haylen::graphics3d {

// The eye-dome lighting of 3D views, which darkens each pixel by how far its surface lies behind the pixels around it, so the shape of a cloud of points shows without normals and without lights. It reads the depth of the view alone, so it shades the meshes of a view too, and the sky stays as it is. The 3D renderer offers one with the default options under the name `eyeDome`.
class EyeDome3D final : public ShaderEffect3D {
  public:
    // How dark the steps of depth turn, where 0 changes nothing, and how far from a pixel it reads the pixels around it, in points of the screen, which is also how wide the shade along an edge is.
    struct Options {
        static constexpr float kMaxStrength = 10.0F;
        static constexpr float kMaxRadius = 16.0F;

        float strength = 1.0F;
        float radius = 1.0F;

        // Throws `std::invalid_argument` for a strength outside 0 to `kMaxStrength` and for a radius that is not above 0 and at most `kMaxRadius`.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit EyeDome3D(graphics::Device& device);
    EyeDome3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;

  private:
    Options options;
};

} // namespace haylen::graphics3d
