#pragma once

#include <optional>

#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace marble {

// The colors and the light of a place, which the sky, the ground and the lights of its course take.
struct CourseLook {
    struct Sky {
        haylen::math::Color zenith;
        haylen::math::Color horizon;
        haylen::math::Color clouds;
        haylen::math::Color shade;
        haylen::math::Color sun;
        float stars = 0.0F;
    };

    struct Sun {
        haylen::math::Color color;
        float intensity = 0.0F;
        haylen::math::Vec3 direction;
    };

    struct Ambient {
        haylen::math::Color sky;
        haylen::math::Color ground;
        float intensity = 0.0F;
    };

    struct Ground {
        haylen::math::Color grass;
        haylen::math::Color lush;
        haylen::math::Color path;
        haylen::math::Color edge;
        haylen::math::Color soil;
        haylen::math::Color clay;
        haylen::math::Color stone;
    };

    Sky sky;
    Sun sun;
    Ambient ambient;
    Ground ground;
    std::optional<Ground> ice;

    [[nodiscard]] static CourseLook read(const haylen::core::JsonReader& reader);

  private:
    [[nodiscard]] static Ground readGround(const haylen::core::JsonReader& reader);
};

} // namespace marble
