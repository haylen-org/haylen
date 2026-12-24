#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// The light of the sky around a scene that a bake gathers: a color, a panorama or the six faces of a cube, in linear light. It draws the directions of its light as often as they are bright, so a small sun in a panorama lights a bake without noise.
class BakedSky final {
  public:
    // The light of a flat image, three numbers a pixel from the top row down.
    struct Image {
        int width = 0;
        int height = 0;
        std::vector<math::Vec3> light{};
    };

    struct Sample {
        math::Vec3 direction{};
        math::Vec3 light{};

        // How often the sky draws the direction, for each steradian.
        float density = 0.0F;
    };

    // A sky of one color, black for a scene without one.
    explicit BakedSky(math::Vec3 color) noexcept;

    // Takes a panorama that wraps around the scene, its middle along the negative z axis and its top row straight up, whose light the intensity scales.
    BakedSky(Image panorama, math::Vec3 intensity);

    // Takes the faces of a cube in the order +X, -X, +Y, -Y, +Z and -Z, each what a camera at the middle of the cube sees along that axis with its up along +Y, or along -Z for +Y and +Z for -Y, turned by a rotation, whose light the intensity scales.
    BakedSky(const std::array<Image, 6>& faces, const math::Quat& rotation, math::Vec3 intensity);

    // Whether the sky gives no light at all.
    [[nodiscard]] bool isBlack() const noexcept {
        return power <= 0.0F;
    }

    // The light that comes from a direction of length 1.
    [[nodiscard]] math::Vec3 getLight(math::Vec3 direction) const noexcept;
    [[nodiscard]] Sample draw(math::Vec2 numbers) const noexcept;

    // How often `draw` returns a direction, for each steradian.
    [[nodiscard]] float getDensity(math::Vec3 direction) const noexcept;

  private:
    // The columns of the panorama that the six faces of a cube become and the most that a panorama keeps, since the light that a surface gathers holds nothing finer.
    static constexpr int kFaceColumns = 512;
    static constexpr int kMaxColumns = 1024;

    void prepare();

    // The image at half its size, each pixel the mean of the four under it.
    [[nodiscard]] static Image halve(const Image& source);
    [[nodiscard]] static math::Vec3 readFaces(const std::array<Image, 6>& faces, math::Vec3 direction) noexcept;
    [[nodiscard]] static math::Vec3 getDirection(math::Vec2 place) noexcept;

    // The place of a direction in the panorama, from 0 to 1 across and down.
    [[nodiscard]] static math::Vec2 getPlace(math::Vec3 direction) noexcept;
    [[nodiscard]] std::size_t getPixel(math::Vec2 place) const noexcept;

    // The height of the edge above a row on the sphere of directions, from 1 straight up to -1 straight down.
    [[nodiscard]] float getEdge(int row) const noexcept;

    // The place among sums that grow from 0 to 1 whose part holds a number, with how far the number lies inside that part.
    [[nodiscard]] static std::pair<std::size_t, float> find(std::span<const float> sums, float number) noexcept;

    Image image{};
    math::Vec3 tint{};

    // The luminance of the sky over all its directions.
    float power = 0.0F;

    // The light of each row up to each of its pixels, and of the sky up to each row, each from 0 to 1.
    std::vector<float> pixelSums;
    std::vector<float> rowSums;
};

} // namespace haylen::tools::model
