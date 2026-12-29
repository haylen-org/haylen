#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The color look of 3D views, the colors of an old or a treated film: sepia, a film that kept its silver without the bleach, one color or the two strips of the first films of color, with a color that covers the view, such as to fade a scene out. The 3D renderer offers one with the default options under the name `colorLook`.
class ColorLook3D final : public ShaderEffect3D {
  public:
    enum class Look : std::uint8_t {
        None,
        Sepia,
        BleachBypass,
        Colorize,
        TwoStrip,
    };

    // The look, none by default, with its share, the color of the look of one color, and the color that covers the view by its alpha, none by default.
    struct Options {
        Look look = Look::None;
        float strength = 1.0F;
        math::Color color{1.0F, 0.85F, 0.6F, 1.0F};
        math::Color fade{0.0F, 0.0F, 0.0F, 0.0F};

        // Throws `std::invalid_argument` for a strength outside 0 to 1 or a color that is not finite.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit ColorLook3D(graphics::Device& device);
    ColorLook3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;

  private:
    Options options;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ColorLook3D::Look> : EnumTable<haylen::graphics3d::ColorLook3D::Look> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"sepia", Value::Sepia}, {"bleachBypass", Value::BleachBypass}, {"colorize", Value::Colorize}, {"twoStrip", Value::TwoStrip}}};
};

} // namespace haylen::core
