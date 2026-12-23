#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/WaterKit3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureSimulation.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

class WaterFlow3D;

// The waves and the foam that the pushers of a `Water3D` leave behind, which a program steps in a texture over a square of the water at a fixed rate. The square follows its middle by whole texels, so the waves in it stay in place, and it runs on every device that draws into textures of half floats.
class WaterWake3D final {
  public:
    // The square holds so many texels along a side over so many meters, and its waves and its foam keep about a third of themselves after the seconds. What pushes the water in the first call splashes into water that was settled before, and otherwise lay in it from the start.
    WaterWake3D(WaterKit3D& sharedKit, int side, float area, float seconds, bool settled);

    // Steps the wake by the seconds since the last call, around a middle in the space of the waves, with what pushes the water in the world whose zero lies at the origin of that space. Once everything stood still for a few lives the wake costs nothing.
    void advance(double seconds, const math::DVec3& middle, const math::DVec3& origin, std::span<const Water3D::Pusher> pushers, const WaterFlow3D& flow);

    // Whether the wake holds waves or foam that show.
    [[nodiscard]] bool isShown() const noexcept {
        return calm < getSettling();
    }

    [[nodiscard]] const graphics::Texture& getMap() const {
        return simulation.getTexture("wake");
    }

    // The two rows of the uniform `water_wake`: the scale and the offset that turn a place of the world into the coordinates of the texture with the texels along its side, and then the seconds from the last step to now and to the frame before, the length of a texel in meters and whether the wake shows.
    [[nodiscard]] std::array<float, 8> getPlace(const math::DVec3& origin) const noexcept;

  private:
    // A pusher in the space of the waves.
    struct Push {
        double x = 0.0;
        double z = 0.0;
        float radius = 0.0F;
        float depth = 0.0F;

        friend bool operator==(const Push&, const Push&) = default;
    };

    // The rate of the steps, the most of them in a frame, how fast the waves run in meters per second, and the share of a texel that a wave crosses in a step at most, past which the steps would blow up.
    static constexpr double kStep = 1.0 / 60.0;
    static constexpr int kMaxSteps = 4;
    static constexpr float kSpeed = 2.5F;
    static constexpr float kReach = 0.6F;

    // A pusher smaller than this many texels pushes as much water over a wider place, so its waves have a shape that the texels hold.
    static constexpr float kSmallestRadius = 2.0F;

    // How many lives pass until nothing of a wave shows.
    static constexpr float kLives = 6.0F;

    [[nodiscard]] double getSettling() const noexcept {
        return static_cast<double>(life * kLives);
    }

    [[nodiscard]] std::array<float, 4> toRow(const Push& push) const noexcept;
    void writeFlow(const math::DVec3& origin, const WaterFlow3D& flow);

    // Takes the steps, of so many that the frame runs, after the square moved by whole texels, and hands them the pushers when those moved in the frame.
    void step(int count, int stepped, const math::DVec3& moved, const WaterFlow3D& flow, bool pushes);

    WaterKit3D& kit;
    int size = 0;
    float texel = 0.0F;
    float life = 0.0F;
    graphics::TextureSimulation simulation;

    // The first texel of the square, in texels from the zero of the waves.
    std::array<std::int64_t, 2> corner{};
    std::vector<Push> now;
    std::vector<Push> before;

    // The seconds since the last step, those of the last frame and those since something pushed the water.
    double behind = 0.0;
    double passed = 0.0;
    double calm = 0.0;
    bool fresh = false;
    bool started = false;
};

} // namespace haylen::graphics3d
