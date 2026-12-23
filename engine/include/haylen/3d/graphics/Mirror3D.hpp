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
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The mirror of 3D views, which shows one half of a view mirrored over the other, or the wedges of a kaleidoscope around a center. The 3D renderer offers one with the default options under the name `mirror`.
class Mirror3D final : public ShaderEffect3D {
  public:
    enum class Mode : std::uint8_t {
        Left,
        Right,
        Top,
        Bottom,
        Kaleidoscope,
    };

    // The mode, which names the half that the view shows twice, the left one by default, or the kaleidoscope, the wedges of the kaleidoscope, from 2 to 64, their turn in radians and the center of the line or of the wedges, as a share of the size of the view from its top-left corner.
    struct Options {
        // The most wedges of a kaleidoscope.
        static constexpr int kMaxWedges = 64;

        Mode mode = Mode::Left;
        int wedges = 12;
        float angle = 0.0F;
        math::Vec2 center{0.5F, 0.5F};

        // Throws `std::invalid_argument` for wedges outside 2 to 64, an angle that is not finite or a center outside the view.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Mirror3D(graphics::Device& device);
    Mirror3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    Options options;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Mirror3D::Mode> : EnumTable<haylen::graphics3d::Mirror3D::Mode> {
    static constexpr std::array<Entry, 5> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"top", Value::Top}, {"bottom", Value::Bottom}, {"kaleidoscope", Value::Kaleidoscope}}};
};

} // namespace haylen::core
