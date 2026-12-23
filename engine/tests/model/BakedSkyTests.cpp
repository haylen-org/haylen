#include <gtest/gtest.h>

#include <array>
#include <cstddef>

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/BakedSky.hpp"

namespace haylen::tools::model {

// Each face of a cube shows what a camera sees along its axis, so what is bright on the right of the image and at its top lights the scene from the right of that camera and from above it.
TEST(BakedSkyTest, ReadsTheFacesOfACubeAsACameraInsideItSeesThem) {
    struct View {
        math::Vec3 forward{};
        math::Vec3 up{};
    };

    const std::array<View, 6> views{{{{1.0F, 0.0F, 0.0F}, math::Vec3::up()}, {{-1.0F, 0.0F, 0.0F}, math::Vec3::up()}, {{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}, {{0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}, {{0.0F, 0.0F, 1.0F}, math::Vec3::up()}, {{0.0F, 0.0F, -1.0F}, math::Vec3::up()}}};
    for (std::size_t face = 0; face < views.size(); ++face) {
        std::array<BakedSky::Image, 6> faces;
        faces.fill({.width = 2, .height = 2, .light = {{}, {}, {}, {}}});
        faces[face].light[1] = {1.0F, 1.0F, 1.0F};
        const BakedSky sky(faces, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
        const auto& [forward, up] = views[face];
        const math::Vec3 right = math::Vec3::cross(forward, up);
        for (const float across : {-0.5F, 0.5F}) {
            for (const float rise : {-0.5F, 0.5F}) {
                const math::Vec3 direction = (forward + right * across + up * rise).getNormalized();
                EXPECT_NEAR(sky.getLight(direction).x, across > 0.0F && rise > 0.0F ? 1.0F : 0.0F, 0.001F) << "Face " << face << " at " << across << " across and " << rise << " up.";
            }
        }
    }
}

} // namespace haylen::tools::model
