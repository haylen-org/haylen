#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::assets {

// Loads texts of a type whose option `most` only refuses a longer file, as the limits of a model do.
class GuardedLoadTest : public ::testing::Test {
  protected:
    using Text = std::shared_ptr<std::string>;

    void SetUp() override {
        // clang-format off
        getAssets().addType<Text, std::string, std::string>({
            .name = "text",
            .extensions = {".text"},
            .options = {"most"},
            .guards = {"most"},
            .normalize = [](const core::Json& options) { return options; },
            .decode = [](Manager::Request& request) {
                if (request.bytes.size() > request.options.value("most", std::size_t{100})) {
                    throw LoadError(LoadError::Problem::Unreadable, "The text is too long.");
                }

                return std::string(request.bytes.begin(), request.bytes.end());
            },
            .finalize = [](std::string text, const Manager::Request&) { return std::make_shared<std::string>(std::move(text)); },
        }, owner.getLifetime());
        // clang-format on
    }

    [[nodiscard]] Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    [[nodiscard]] Handle<Text> start(std::size_t most) {
        return getAssets().loadAsync<Text>("text", "long.text", {.options = {{"most", most}}});
    }

    [[nodiscard]] static bool isDone(const Handle<Text>& load) {
        return load.getState() != LoadState::Loading;
    }

    test::EngineFixture fixture{{{"content/long.text", "Twelve bytes"}}};
    core::LifetimeSource owner;
};

// Two loads that run at once each keep their own guard, so the narrow one fails alone, and the ones that pass share the asset.
TEST_F(GuardedLoadTest, ANarrowLoadFailsAloneAndTheOthersShareTheAsset) {
    const Handle<Text> narrow = start(4);
    const Handle<Text> wide = start(12);
    const Handle<Text> wider = start(50);
    ASSERT_TRUE(fixture.frameUntil([&] { return isDone(narrow) && isDone(wide) && isDone(wider); }));

    EXPECT_EQ(narrow.getState(), LoadState::Failed);
    ASSERT_EQ(wide.getState(), LoadState::Ready);
    ASSERT_EQ(wider.getState(), LoadState::Ready);
    EXPECT_EQ(*wide.get(), "Twelve bytes");
    EXPECT_EQ(wide.get(), wider.get());
    EXPECT_EQ(getAssets().load<Text>("text", "long.text"), wide.get());
}

// The asset is in the cache before the narrow load ends, which still reports what its own guard refused.
TEST_F(GuardedLoadTest, ANarrowLoadFailsAlsoOnceAnotherLoadMadeTheAsset) {
    const Handle<Text> narrow = start(4);
    const Text made = getAssets().load<Text>("text", "long.text");
    ASSERT_TRUE(fixture.frameUntil([&] { return isDone(narrow); }));

    EXPECT_EQ(narrow.getState(), LoadState::Failed);
    EXPECT_EQ(*made, "Twelve bytes");
}

} // namespace haylen::assets
