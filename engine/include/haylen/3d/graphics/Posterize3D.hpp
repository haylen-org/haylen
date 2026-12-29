#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The posterization of 3D views, which rounds the colors that a view writes to a few steps of each channel, as an old screen or a print does, with a dither that spreads the rounding over the cells around it. The 3D renderer offers one with the default options under the name `posterize`.
class Posterize3D final : public ShaderEffect3D {
  public:
    enum class Dither : std::uint8_t {
        None,
        Ordered,
        Noise,
    };

    // The steps of each channel, from 2 to 256, the dither, the ordered cells of a Bayer matrix by default, the side of a cell of the dither in points and the share of the effect.
    struct Options {
        // The most steps of a channel and the largest cell of the dither in points.
        static constexpr int kMaxLevels = 256;
        static constexpr float kMaxSize = 64.0F;

        int levels = 6;
        Dither dither = Dither::Ordered;
        float size = 1.0F;
        float strength = 1.0F;

        // Throws `std::invalid_argument` for levels outside 2 to 256, a size outside 1 to 64 or a strength outside 0 to 1.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Posterize3D(graphics::Device& device);
    Posterize3D(graphics::Device& device, const Options& value);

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

template <> struct EnumNames<haylen::graphics3d::Posterize3D::Dither> : EnumTable<haylen::graphics3d::Posterize3D::Dither> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"ordered", Value::Ordered}, {"noise", Value::Noise}}};
};

} // namespace haylen::core
