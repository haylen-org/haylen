#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"

namespace haylen::graphics3d {

// The pixelation of 3D views, which shows a view in square cells of one color, as the art of pixels, and may outline its shapes one cell wide: a cell darkens where a surface ends in front of another and brightens along a crease that faces the light of the top right. The 3D renderer offers one with the default options under the name `pixelation`.
class Pixelation3D final : public ShaderEffect3D {
  public:
    // The side of a cell in points and how much the edges of depth darken their cells and the edges of the normals brighten theirs, shares from 0 to 1.
    struct Options {
        // The largest cell in points.
        static constexpr float kMaxSize = 64.0F;

        float size = 4.0F;
        float depthEdge = 0.4F;
        float normalEdge = 0.3F;

        // Throws `std::invalid_argument` for a size outside 1 to 64 or a share outside 0 to 1.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Pixelation3D(graphics::Device& device);
    Pixelation3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    Options options;
};

} // namespace haylen::graphics3d
