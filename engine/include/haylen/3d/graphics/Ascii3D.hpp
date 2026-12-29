#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The characters of 3D views, which write a view as a screen of text: each cell shows a character as dense as its part of the view is bright, in the color of that part or in one ink. The characters are those of the engine or a strip of glyphs of the app. The 3D renderer offers one with the default options under the name `ascii`.
class Ascii3D final : public ShaderEffect3D {
  public:
    // The height of a cell in points, from 8 to 64, whether each character takes the color of its cell, times the ink, or the ink alone, the ink, the paper, the share of the effect, and a texture of glyphs side by side from the emptiest to the densest, whose red channel holds the ink, or none for the characters of the engine, with the count of the glyphs of that texture.
    struct Options {
        // The smallest and the largest height of a cell in points.
        static constexpr float kMinSize = 8.0F;
        static constexpr float kMaxSize = 64.0F;

        // The most glyphs of a texture.
        static constexpr int kMaxGlyphs = 256;

        float size = 12.0F;
        bool colored = true;
        math::Color ink{1.0F, 1.0F, 1.0F, 1.0F};
        math::Color paper{0.0F, 0.0F, 0.0F, 1.0F};
        float strength = 1.0F;
        graphics::Texture glyphs{};
        int glyphCount = 10;

        // Throws `std::invalid_argument` for a size outside 8 to 64, a color that is not finite, a strength outside 0 to 1, or a count of glyphs outside 2 to 256.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Ascii3D(graphics::Device& device);
    Ascii3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    Options options;
};

} // namespace haylen::graphics3d
