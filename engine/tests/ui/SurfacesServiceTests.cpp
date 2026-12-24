#include <gtest/gtest.h>

#include <array>
#include <functional>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/SurfacesClient.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A plugin of any language mounts GUIs on a surface of its own, shows the target of the surface where it likes and hands it the pointers that meet it there.
class SurfacesServiceTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A surface with one button that counts its clicks.
    void mountPanel(HaylenOwner owner) {
        surface = surfaces.create(owner, {.width = 400, .height = 300, .scale = 2.0F, .name = "door"});
        const core::Variant tree = core::VariantJson::fromJson(core::Json::parse(R"({"kind": "column", "children": [{"kind": "button", "id": "open", "text": "Open"}]})"));
        panel = guis.mount(tree, {.placement = Placement::Screen, .surface = surface});
        static_cast<void>(guis.listen(panel, "open", "click", core::ContractCallback::make<GuisClient::Event>([this](const GuisClient::Event&) { ++clicks; }), 0));
        frames(2);
    }

    [[nodiscard]] bool press(math::Vec2 place) {
        const bool taken = surfaces.sendPointer(surface, {.phase = LayerClient::PointerPhase::Down, .device = LayerClient::PointerDevice::Touch, .position = place});
        frames(1);
        static_cast<void>(surfaces.sendPointer(surface, {.phase = LayerClient::PointerPhase::Up, .device = LayerClient::PointerDevice::Touch, .position = place}));
        frames(2);
        return taken;
    }

    [[nodiscard]] static HaylenResult refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        ADD_FAILURE() << "The call passed.";
        return HAYLEN_RESULT_OK;
    }

    GuisClient guis = getEngine().findClient<GuisClient>();
    SurfacesClient surfaces = getEngine().findClient<SurfacesClient>();
    core::LifetimesClient lifetimes = getEngine().findClient<core::LifetimesClient>();
    HaylenHandle surface = 0;
    HaylenHandle panel = 0;
    int clicks = 0;
};

TEST_F(SurfacesServiceTest, AGuiOfASurfaceDrawsIntoItsTargetAndTakesThePointersOfTheCaller) {
    mountPanel(0);
    const SurfacesClient::Description shown = surfaces.describe(surface);
    EXPECT_EQ(shown.size, (math::Vec2{400.0F, 300.0F}));
    EXPECT_FLOAT_EQ(shown.safeArea.width, 200.0F);
    EXPECT_TRUE(shown.visible);

    const auto targets = getEngine().findClient<graphics::RenderTargetsClient>();
    const HaylenHandle target = surfaces.getTarget(surface, 0);
    EXPECT_EQ(targets.describe(target).width, 400U);

    EXPECT_TRUE(press(guis.getBounds(panel, "open").getCenter()));
    EXPECT_EQ(clicks, 1);
    EXPECT_FALSE(press({190.0F, 140.0F}));
    EXPECT_EQ(clicks, 1);

    surfaces.focus(surface);
    EXPECT_TRUE(surfaces.describe(surface).focused);
    surfaces.focus(0);
    EXPECT_FALSE(surfaces.describe(surface).focused);
}

// The GUIs of a surface leave with it, whether the plugin releases it or its owner ends.
TEST_F(SurfacesServiceTest, ASurfaceEndsWithItsOwnerAndTakesItsGuisAlong) {
    const HaylenOwner owner = lifetimes.create({});
    mountPanel(owner);
    lifetimes.end(owner);
    frames(1);
    EXPECT_EQ(refusalOf([this] { static_cast<void>(surfaces.describe(surface)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(refusalOf([this] { static_cast<void>(guis.isVisible(panel)); }), HAYLEN_RESULT_STALE);

    mountPanel(0);
    surfaces.release(surface);
    frames(1);
    EXPECT_EQ(guis.getCount(), 0U);
}

TEST_F(SurfacesServiceTest, RefusesWhatNoSurfaceTakes) {
    EXPECT_EQ(refusalOf([this] { static_cast<void>(surfaces.create(0, {.width = 0, .height = 300})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusalOf([this] { static_cast<void>(surfaces.create(0, {.width = 4000000000U, .height = 300})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusalOf([this] { static_cast<void>(guis.mount(core::VariantJson::fromJson(core::Json::parse(R"({"kind": "column"})")), {.placement = Placement::Safe, .surface = 77})); }), HAYLEN_RESULT_STALE);
    mountPanel(0);
    const std::array<HaylenVec2, 3> corners{};
    EXPECT_EQ(refusalOf([&] { surfaces.setScreenCorners(surface, corners); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::ui
