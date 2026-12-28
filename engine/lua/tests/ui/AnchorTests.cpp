#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

TEST(SafeAreaConfigTest, ReadsTheSimulationFromTheAppFile) {
    const haylen::core::AppConfig config = haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"safeArea": "androidGestureBar", "showSafeArea": true}})"));
    ASSERT_TRUE(config.debug.safeArea.has_value());
    EXPECT_EQ(config.debug.safeArea->toJson(), "androidGestureBar");
    EXPECT_TRUE(config.debug.showSafeArea);
    EXPECT_EQ(haylen::core::AppConfig::fromJson(config.toJson()).toJson(), config.toJson());
    EXPECT_FALSE(haylen::core::AppConfig::fromJson(haylen::core::Json::object()).debug.safeArea.has_value());
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"safeArea": "watch"}})"))), std::invalid_argument);

    test::LuaFixture fixture({{"haylen.json", R"({"name": "Notch", "debug": {"safeArea": [0, 40], "showSafeArea": true}})"}});
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics::Viewport>().getSafeRect(), (haylen::math::Rect2D{40.0F, 0.0F, 1840.0F, 1080.0F}));
    EXPECT_EQ(fixture.lua("local ui = require('haylen.ui') return tostring(ui.safeAreaVisible())"), "true");
    EXPECT_EQ(fixture.lua("local viewport = require('haylen.viewport') return table.concat(viewport.safeAreaSimulation(), ',')"), "0.0,40.0,0.0,40.0");
}

} // namespace haylen::lua::ui
