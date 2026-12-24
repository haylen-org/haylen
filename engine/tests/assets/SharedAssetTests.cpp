#include <gtest/gtest.h>

#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::assets {

// Loads objects that share themselves and takes them by their address, as the services of plugins do.
class SharedAssetTest : public ::testing::Test {
  protected:
    class Score final : public SharedAsset<Score> {
      public:
        explicit Score(int value) noexcept : points(value) {}

        int points;
    };

    // Adds a type that hands out the one score for every file.
    void SetUp() override {
        // clang-format off
        getAssets().addType<std::shared_ptr<Score>, int, Score>({
            .name = "score",
            .extensions = {".score"},
            .normalize = [](const core::Json&) { return core::Json::object(); },
            .decode = [](Manager::Request&) { return 0; },
            .finalize = [this](int, const Manager::Request&) { return score; },
        }, owner.getLifetime());
        // clang-format on
    }

    [[nodiscard]] Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    test::EngineFixture fixture{{{"content/home.score", "Home"}, {"content/away.score", "Away"}}};
    core::LifetimeSource owner;
    std::shared_ptr<Score> score = std::make_shared<Score>(3);
};

TEST_F(SharedAssetTest, TheObjectOfTwoAssetsKeepsBothLoadedWhileAnythingHoldsIt) {
    std::shared_ptr<Score> held;
    {
        const auto home = getAssets().load<std::shared_ptr<Score>>("score", "home.score");
        const auto away = getAssets().load<std::shared_ptr<Score>>("score", "away.score");
        ASSERT_EQ(home, away);
        held = home->shared_from_this();
    }

    EXPECT_EQ(held, score);
    EXPECT_TRUE(getAssets().isLoaded("score", "home.score"));
    EXPECT_TRUE(getAssets().isLoaded("score", "away.score"));

    held.reset();
    EXPECT_FALSE(getAssets().isLoaded("score", "home.score"));
    EXPECT_FALSE(getAssets().isLoaded("score", "away.score"));

    // Once no asset holds the object, it shares itself alone.
    EXPECT_EQ(score->shared_from_this().use_count(), 2);
}

} // namespace haylen::assets
