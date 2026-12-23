#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"

namespace haylen::graphics3d {

// The tube of 3D views, which shows a view as the tube of an old screen does: the lines of the beam with the gaps between them, the mask of its red, green and blue phosphors and the bulge and the dark corners of its glass. The 3D renderer offers one with the default options under the name `crt`.
class Crt3D final : public ShaderEffect3D {
  public:
    // How dark the gaps between the lines are and the height of a line in points, how strong the mask of the phosphors is and the width of one of its triads in points, how far the glass bulges, from 0 to 0.5, and how dark its corners are.
    struct Options {
        // The largest line and triad in points and the farthest bulge.
        static constexpr float kMaxSize = 64.0F;
        static constexpr float kMaxCurvature = 0.5F;

        float scanlines = 0.4F;
        float lineHeight = 3.0F;
        float mask = 0.3F;
        float maskWidth = 3.0F;
        float curvature = 0.06F;
        float corners = 0.5F;

        // Throws `std::invalid_argument` for a line height or a mask width outside 1 to 64, a curvature outside 0 to 0.5 or any other number outside 0 to 1.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Crt3D(graphics::Device& device);
    Crt3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    Options options;
};

} // namespace haylen::graphics3d
