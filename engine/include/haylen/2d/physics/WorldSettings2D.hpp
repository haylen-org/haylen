#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// How a 2D world starts. Speeds are in world units per second. Unset speeds keep the values the backend chooses, which the built-in `box2d` tunes in meters: a speed limit of 400 meters per second, overlaps pushed apart at up to 3 meters per second, and bounces and hit events from 1 meter per second. More than one thread steps the world on the job system the world receives, except on the web, which runs on one thread.
struct WorldSettings2D {
    // The keys of the `physics2d` section of `haylen.json`: the settings below, the `categories` that `CollisionCategories2D` reads and the `backend` of new worlds that `Physics2DPlugin` reads.
    static constexpr std::array<std::string_view, 15> kSectionKeys{"gravity", "pixelsPerMeter", "subSteps", "threads", "continuous", "sleepEnabled", "interpolate", "contactHertz", "contactDampingRatio", "contactPushSpeed", "maxLinearSpeed", "restitutionThreshold", "hitThreshold", "categories", "backend"};

    math::Vec2 gravity{0.0F, 980.0F};
    float pixelsPerMeter = 64.0F;
    int subSteps = 4;
    int threads = 1;
    bool continuous = true;
    bool sleepEnabled = true;
    bool interpolate = false;
    float contactHertz = 30.0F;
    float contactDampingRatio = 10.0F;
    std::optional<float> contactPushSpeed{};
    std::optional<float> maxLinearSpeed{};
    std::optional<float> restitutionThreshold{};
    std::optional<float> hitThreshold{};

    // Reads the settings of the `physics2d` section of `haylen.json` over the ones it holds. Throws `std::invalid_argument` with a sentence that names the key as `haylen.json` writes it, such as `physics2d.subSteps`, for an unknown key or a value out of its range.
    void readSection(const core::JsonReader& section);

  private:
    [[nodiscard]] static float readNotNegative(const core::JsonReader& section, std::string_view key, float value);
    [[nodiscard]] static std::optional<float> readNotNegative(const core::JsonReader& section, std::string_view key, std::optional<float> value);
    [[nodiscard]] static int readWhole(const core::JsonReader& section, std::string_view key, int value, int highest);
};

} // namespace haylen::physics2d
