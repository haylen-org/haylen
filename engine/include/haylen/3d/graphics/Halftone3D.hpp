#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The halftone of 3D views, which prints a view as dots that grow where it darkens: in the four inks of a press, each on a grid of its own angle, or in one ink on paper, as a screen of dots. The 3D renderer offers one with the default options under the name `halftone`.
class Halftone3D final : public ShaderEffect3D {
  public:
    enum class Mode : std::uint8_t {
        Inks,
        Dots,
    };

    // The mode, the four inks by default, the side of a cell in points, the turn of the grid in radians, the ink and the paper of the mode of one ink and the share of the effect.
    struct Options {
        // The smallest and the largest cell in points.
        static constexpr float kMinSize = 2.0F;
        static constexpr float kMaxSize = 64.0F;

        Mode mode = Mode::Inks;
        float size = 6.0F;
        float angle = 0.0F;
        math::Color ink{0.08F, 0.08F, 0.1F, 1.0F};
        math::Color paper{0.97F, 0.95F, 0.9F, 1.0F};
        float strength = 1.0F;

        // Throws `std::invalid_argument` for a size outside 2 to 64, an angle or a color that is not finite or a strength outside 0 to 1.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Halftone3D(graphics::Device& device);
    Halftone3D(graphics::Device& device, const Options& value);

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

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Halftone3D::Mode> : EnumTable<haylen::graphics3d::Halftone3D::Mode> {
    static constexpr std::array<Entry, 2> kNames{{{"inks", Value::Inks}, {"dots", Value::Dots}}};
};

} // namespace haylen::core
