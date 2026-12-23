#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/procedural/TextureNoise3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// An image that a texture graph reads, with its smaller sizes, so a painting that shows it smaller than it is reads its mean colors and never skips pixels.
class TexturePicture3D final {
  public:
    using Texel = TextureNoise3D::Texel;

    // What an image shows past its edges.
    enum class Edge : std::uint8_t {
        Constant,
        Clamp,
        Periodic,
        Mirror,
    };

    // A cubic filter reads as a linear one, since the texture that the painting becomes filters again as it draws.
    enum class Filter : std::uint8_t {
        Linear,
        Closest,
        Cubic,
    };

    struct Sampling {
        Edge edgeU = Edge::Periodic;
        Edge edgeV = Edge::Periodic;
        Filter filter = Filter::Linear;

        // Whether the pixels are colors of sRGB, which the graph reads as light, or plain values.
        bool isColor = false;
    };

    explicit TexturePicture3D(graphics::Image pixels);

    // Reads the image at the coordinates of a batch of texels that stand next to each other, where `outside` shows past an edge of the kind `Constant`. The coordinates and the values outside are one for each texel, or one for all.
    void sample(std::span<const Texel> coordinates, const Sampling& sampling, std::span<const Texel> outside, std::span<Texel> result) const noexcept;

  private:
    [[nodiscard]] const graphics::Image& pickLevel(std::span<const Texel> coordinates) const noexcept;
    [[nodiscard]] static Texel sampleLevel(const graphics::Image& level, math::Vec2 place, const Sampling& sampling, const Texel& outside) noexcept;
    [[nodiscard]] static Texel readPixel(const graphics::Image& level, int x, int y, const Sampling& sampling, const Texel& outside) noexcept;

    // The pixel that shows at a place along one side, or -1 for one past the edge of the kind `Constant`.
    [[nodiscard]] static int wrap(int pixel, int size, Edge edge) noexcept;

    // The light of each value of a channel of sRGB.
    [[nodiscard]] static const std::array<float, 256>& getLights() noexcept;

    graphics::Image image;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::TexturePicture3D::Edge> : EnumTable<haylen::procedural3d::TexturePicture3D::Edge> {
    static constexpr std::array<Entry, 4> kNames{{{"constant", Value::Constant}, {"clamp", Value::Clamp}, {"periodic", Value::Periodic}, {"mirror", Value::Mirror}}};
};

template <> struct EnumNames<haylen::procedural3d::TexturePicture3D::Filter> : EnumTable<haylen::procedural3d::TexturePicture3D::Filter> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"closest", Value::Closest}, {"cubic", Value::Cubic}}};
};

} // namespace haylen::core
