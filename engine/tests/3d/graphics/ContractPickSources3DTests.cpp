#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "TrafficPlugin.h"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The pick of the inspector over a car that a plugin of C places in every frame from what it keeps, two meters above the origin of the world.
class ContractPickSources3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        object = fixture.engine().findObject(core::Names::intern(TEST_TRAFFIC_SERVICE));
        fixture.engine().getService<Renderer3D>().setPicking(&picking);
        picking.request(fixture.engine().getService<graphics::Viewport>().getVisibleRect().getCenter());
        frame();

        std::optional<debug::Picking::Tag> hit;
        ASSERT_TRUE(picking.takeResult(hit));
        ASSERT_TRUE(hit.has_value());
        picking.select(*hit);
        frame();
    }

    void frame() {
        picking.beginFrame();
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    }

    [[nodiscard]] const TestTrafficTable& getTraffic() const {
        return *static_cast<const TestTrafficTable*>(object.table);
    }

    [[nodiscard]] static math::Mat4 placeAt(math::Vec3 position) {
        return math::Mat4::compose(position, {}, {1.0F, 1.0F, 1.0F});
    }

    debug::Picking picking;
    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-traffic", .entry = &haylen_plugin_c_traffic}}}};
    HaylenObject object{};
};

// The gizmo stands where the plugin says and moves what the plugin keeps, so the next frame does not take the edit back.
TEST_F(ContractPickSources3DTest, AMoveReachesThePluginThatPlacesTheInstance) {
    ASSERT_TRUE(picking.getPlacement3D().has_value());
    EXPECT_EQ(picking.getPlacement3D()->transform, placeAt({1.0F, 0.0F, 0.0F}));
    EXPECT_EQ(picking.getPlacement3D()->parent, placeAt({0.0F, 2.0F, 0.0F}));

    picking.move(placeAt({1.5F, 3.0F, 0.0F}));
    EXPECT_EQ(getTraffic().getPlace(object.self).x, 1.5F);

    frame();
    ASSERT_TRUE(picking.getPlacement3D().has_value());
    EXPECT_EQ(picking.getPlacement3D()->transform, placeAt({1.5F, 0.0F, 0.0F}));
}

TEST_F(ContractPickSources3DTest, AnInstanceStandsInTheWorldOnceItsSourceLeft) {
    std::string refusal;
    // clang-format off
    HaylenError error{.user = &refusal, .write = [](void* user, HaylenString message, HaylenString) { static_cast<std::string*>(user)->assign(message.data, message.size); }};
    // clang-format on
    ASSERT_EQ(getTraffic().removeSource(object.self, &error), HAYLEN_RESULT_OK) << refusal;

    frame();
    ASSERT_TRUE(picking.getPlacement3D().has_value());
    EXPECT_EQ(picking.getPlacement3D()->transform, placeAt({1.0F, 2.0F, 0.0F}));
    EXPECT_EQ(picking.getPlacement3D()->parent, math::Mat4::identity());
}

} // namespace haylen::graphics3d
