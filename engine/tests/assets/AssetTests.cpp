#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "assets/AssetsFixture.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/Source.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Font.hpp"
#include "support/EngineFixture.hpp"
#include "support/FakeAssetSource.hpp"
#include "support/TestFiles.hpp"

namespace haylen::assets {

class AssetsManagerTest : public AssetsFixture {
  protected:
    // The message of what a call throws, or nothing when it throws nothing.
    [[nodiscard]] static std::string messageOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::exception& failure) {
            return failure.what();
        }

        return {};
    }

    // The sentences of the assets of a group that failed, each after its path.
    [[nodiscard]] static std::vector<std::string> describe(const std::vector<Manager::GroupFailure>& failures) {
        std::vector<std::string> sentences;
        std::ranges::transform(failures, std::back_inserter(sentences), &Manager::GroupFailure::describe);
        return sentences;
    }

    // The reason of the load error that a call throws, or nothing when it throws none.
    [[nodiscard]] static std::optional<LoadError::Problem> problemOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const LoadError& failure) {
            return failure.getProblem();
        }

        return std::nullopt;
    }

    // A type whose decode waits on the pool until the test lets it go, within a bound, so a test ends a load while it decodes. The stage tells where the decode is, and `built` whether the asset was made.
    struct SlowLoad {
        enum class Stage : std::uint8_t {
            Waiting,
            Decoding,
            Released,
            Decoded,
        };

        std::shared_ptr<std::atomic<Stage>> stage = std::make_shared<std::atomic<Stage>>(Stage::Waiting);
        std::shared_ptr<std::atomic<bool>> built = std::make_shared<std::atomic<bool>>(false);
    };

    static SlowLoad addSlowType(Manager& assets, const core::LifetimeSource& plugin) {
        SlowLoad slow;
        // clang-format off
        assets.addType<std::shared_ptr<int>, int, int>({
            .name = "slow",
            .extensions = {".slow"},
            .normalize = [](const core::Json& options) { return options; },
            .decode = [stage = slow.stage](Manager::Request&) {
                stage->store(SlowLoad::Stage::Decoding);
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                while (stage->load() != SlowLoad::Stage::Released && std::chrono::steady_clock::now() < deadline) {
                    std::this_thread::yield();
                }

                stage->store(SlowLoad::Stage::Decoded);
                return 3;
            },
            .finalize = [built = slow.built](int decoded, const Manager::Request&) {
                built->store(true);
                return std::make_shared<int>(decoded);
            },
        }, plugin.getLifetime());
        // clang-format on
        return slow;
    }
};

TEST_F(AssetsManagerTest, LoadsAndCachesSynchronously) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();

    const graphics::Texture red = assets.load<graphics::Texture>("texture", "images/red.png");
    const graphics::Texture sharp = assets.load<graphics::Texture>("texture", "images/red.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Nearest}));
    const std::shared_ptr<text::Font> font = assets.load<std::shared_ptr<text::Font>>("font", "fonts/ui.ttf");
    EXPECT_EQ(red.getSize(), math::Vec2(4.0F, 4.0F));
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png"), red);
    EXPECT_NE(sharp, red);
    EXPECT_EQ(red.getOptions().filter, graphics::Texture::Filter::Linear);
    EXPECT_EQ(sharp.getOptions().filter, graphics::Texture::Filter::Nearest);
    EXPECT_EQ(assets.load<std::shared_ptr<text::Font>>("font", "fonts/ui.ttf"), font);
    EXPECT_EQ(assets.getCachedCount(), 3U);

    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data/config.json")->at("speed"), 3);
    EXPECT_EQ(assets.text("data/config.json"), R"({"speed": 3})");
    EXPECT_EQ(assets.bytes("images/readme.txt").size(), 17U);
    EXPECT_TRUE(assets.exists("images/red.png"));
    EXPECT_FALSE(assets.exists("images/missing.png"));
    EXPECT_EQ(assets.list("images").size(), 3U);

    try {
        static_cast<void>(*assets.load<std::shared_ptr<const core::Json>>("json", "data/broken.json"));
        ADD_FAILURE() << "A JSON asset that is not valid JSON loads.";
    } catch (const LoadError& error) {
        EXPECT_EQ(error.getProblem(), LoadError::Problem::Unreadable);
        EXPECT_STREQ(error.what(), "The asset \"data/broken.json\" is not valid JSON, since it ends before its last value is complete.");
    }

    EXPECT_THROW(static_cast<void>(assets.load<graphics::Texture>("texture", "images/red.png", {{"filter", "linear"}, {"sharpness", 4}})), LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<graphics::Texture>("texture", "images/red.png", {{"mipmaps", "yes"}})), LoadError);
    EXPECT_TRUE(assets.load<graphics::Texture>("texture", "images/red.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Linear, .mipmaps = true})).getOptions().hasMipmaps());
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<const core::Json>>("json", "data/config.json", {{"strict", true}})), LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<const core::Json>>("json", "data/config.json", 3)), LoadError);
}

// A script that loads a texture in its "draw" holds it only until the collector runs, so the file decodes twice at most and the cache keeps what comes back, until no load asks for it or the system is short of memory.
TEST_F(AssetsManagerTest, KeepsAnAssetThatLoadsAgainRightAfterNothingHeldIt) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    const auto draw = [&assets] { return assets.load<graphics::Texture>("texture", "images/red.png").getId(); };

    static_cast<void>(draw());
    fixture.frames(1);
    EXPECT_EQ(assets.getCachedCount(), 0U);

    const std::uint32_t kept = draw();
    for (int frame = 0; frame < 5; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(draw(), kept) << "in frame " << frame;
    }

    EXPECT_EQ(assets.getCachedCount(), 1U);
    static_cast<void>(assets.releaseUnused());
    fixture.frames(1);
    EXPECT_EQ(assets.getCachedCount(), 0U);
}

// A script that goes through more files than that again and again keeps a bounded number of them.
TEST_F(AssetsManagerTest, KeepsABoundedNumberOfAssetsThatComeBack) {
    std::map<std::string, std::string> files;
    for (std::size_t index = 0; index < Manager::kMaxReturned + 8; ++index) {
        files.emplace(std::format("content/pages/{}.json", index), "{}");
    }

    test::EngineFixture fixture(files);
    Manager& assets = fixture.engine().getAssets();
    for (int round = 0; round < 3; ++round) {
        for (std::size_t index = 0; index < files.size(); ++index) {
            static_cast<void>(assets.load<std::shared_ptr<const core::Json>>("json", std::format("pages/{}.json", index)));
        }

        fixture.frames(1);
    }

    EXPECT_EQ(assets.getCachedCount(), Manager::kMaxReturned);
}

TEST_F(AssetsManagerTest, NamesTheReasonOfEveryLoadThatFails) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    using Problem = LoadError::Problem;

    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("model", "images/red.png")); }), Problem::UnknownType);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.getTypeForPath("images/readme.txt")); }), Problem::UnknownType);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Shader>("texture", "images/red.png")); }), Problem::OtherKind);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("texture", "images/red.png", {{"filter", "blurry"}})); }), Problem::Options);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("texture", "images/missing.png")); }), Problem::NotFound);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("texture", "pictures/broken.png")); }), Problem::Unreadable);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<std::shared_ptr<const core::Json>>("json", "data/broken.json")); }), Problem::Unreadable);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("texture", "images/red.png")); }), std::nullopt);

    // A file that downloads when the app asks for it never loads synchronously.
    // clang-format off
    const core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [](std::string_view path) { return path != "images/blue.png"; },
        [](std::vector<std::string>, Source::Progress, Source::Completion) {}), {});
    // clang-format on
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<graphics::Texture>("texture", "images/blue.png")); }), Problem::NotLocal);
    EXPECT_EQ(core::EnumNames<Problem>::name(Problem::NotLocal), "notLocal");
}

// A load whose last handle went away is given up, so no callback runs and nothing stays in the cache, and a listener whose owner ended before the load ends hears nothing.
TEST_F(AssetsManagerTest, GivesUpALoadWhoseHandlesWentAway) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    using TextureHandle = Handle<graphics::Texture>;

    int heard = 0;
    {
        const TextureHandle dropped = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
        dropped.onDone([&heard](const TextureHandle&) { ++heard; }, {});
    }
    core::LifetimeSource listener;
    const TextureHandle kept = assets.loadAsync<graphics::Texture>("texture", "images/blue.png");
    kept.onDone([&heard](const TextureHandle&) { ++heard; }, listener.getLifetime());
    listener.end();

    ASSERT_TRUE(fixture.frameUntil([&] { return kept.getState() != LoadState::Loading && assets.getPendingCount() == 0; }));
    fixture.frames(2);
    EXPECT_EQ(heard, 0);
    EXPECT_EQ(kept.getState(), LoadState::Ready);
    EXPECT_EQ(kept.get().getSize(), math::Vec2(2.0F, 2.0F));
    EXPECT_EQ(assets.getCachedCount(), 1U);
}

// A load whose cancellation ends fails its handle with the reason that it was cancelled, and the asset never reaches the cache.
TEST_F(AssetsManagerTest, CancelsALoadWhenItsCancellationEnds) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    using TextureHandle = Handle<graphics::Texture>;

    core::LifetimeSource cancellation;
    const TextureHandle load = assets.loadAsync<graphics::Texture>("texture", "images/red.png", {.cancellation = cancellation.getLifetime()});
    std::optional<LoadError::Problem> problem;
    // clang-format off
    load.onDone([&problem](const TextureHandle& done) {
        ASSERT_NE(done.getError(), nullptr);
        problem = done.getError()->getProblem();
    }, {});
    // clang-format on
    cancellation.end();

    ASSERT_TRUE(fixture.frameUntil([&] { return problem.has_value() && assets.getPendingCount() == 0; }));
    EXPECT_EQ(problem, LoadError::Problem::Cancelled);
    EXPECT_EQ(load.getState(), LoadState::Failed);
    EXPECT_EQ(assets.getCachedCount(), 0U);
    EXPECT_THROW(static_cast<void>(load.get()), LoadError);
}

// A cancellation that ends while the asset decodes on the pool fails the handle on the frame thread at once, and the decoded asset is given up instead of built.
TEST_F(AssetsManagerTest, CancelsALoadWhoseCancellationEndsWhileItDecodes) {
    test::EngineFixture fixture({{"content/levels/one.slow", "3"}});
    Manager& assets = fixture.engine().getAssets();
    using NumberHandle = Handle<std::shared_ptr<int>>;
    const core::LifetimeSource plugin;
    const SlowLoad slow = addSlowType(assets, plugin);

    core::LifetimeSource cancellation;
    const NumberHandle load = assets.loadAsync<std::shared_ptr<int>>("slow", "levels/one.slow", {.cancellation = cancellation.getLifetime()});
    std::optional<LoadError::Problem> problem;
    // clang-format off
    load.onDone([&problem](const NumberHandle& done) {
        ASSERT_NE(done.getError(), nullptr);
        problem = done.getError()->getProblem();
    }, {});
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return slow.stage->load() == SlowLoad::Stage::Decoding; }));

    cancellation.end();
    ASSERT_TRUE(fixture.frameUntil([&] { return problem.has_value(); }));
    EXPECT_EQ(problem, LoadError::Problem::Cancelled);
    EXPECT_EQ(slow.stage->load(), SlowLoad::Stage::Decoding);

    slow.stage->store(SlowLoad::Stage::Released);
    ASSERT_TRUE(fixture.frameUntil([&] { return slow.stage->load() == SlowLoad::Stage::Decoded && assets.getPendingCount() == 0; }));
    fixture.frames(2);
    EXPECT_FALSE(slow.built->load());
    EXPECT_EQ(load.getState(), LoadState::Failed);
    EXPECT_EQ(assets.getCachedCount(), 0U);
}

TEST_F(AssetsManagerTest, EqualOptionsShareOneCachedAsset) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();

    const graphics::Texture preloaded = assets.load<graphics::Texture>("texture", "images/red.png");
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png"), preloaded);
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png", graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Linear})), preloaded);
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "./images/red.png", {{"wrap", "clamp"}}), preloaded);
    const std::shared_ptr<text::Font> font = assets.load<std::shared_ptr<text::Font>>("font", "fonts/ui.ttf");
    EXPECT_EQ(assets.load<std::shared_ptr<text::Font>>("font", "fonts/ui.ttf", core::Json::object()), font);
    EXPECT_EQ(assets.getCachedCount(), 2U);
}

TEST_F(AssetsManagerTest, LoadsAsynchronouslyOnWorkers) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();

    graphics::Texture first;
    graphics::Texture second;
    std::string missingError;
    int callbacks = 0;
    const Handle<graphics::Texture> firstLoad = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
    const Handle<graphics::Texture> secondLoad = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
    const Handle<graphics::Texture> missingLoad = assets.loadAsync<graphics::Texture>("texture", "images/missing.png");
    EXPECT_EQ(firstLoad.getState(), LoadState::Loading);
    // clang-format off
    firstLoad.onDone([&](const Handle<graphics::Texture>& done) {
        first = done.get();
        ++callbacks;
    }, {});
    secondLoad.onDone([&](const Handle<graphics::Texture>& done) {
        second = done.get();
        ++callbacks;
    }, {});
    missingLoad.onDone([&](const Handle<graphics::Texture>& done) {
        ASSERT_NE(done.getError(), nullptr);
        missingError = done.getError()->what();
        EXPECT_EQ(done.getError()->getProblem(), LoadError::Problem::NotFound);
        ++callbacks;
    }, {});
    // clang-format on
    EXPECT_GE(assets.getPendingCount(), 1U);

    ASSERT_TRUE(fixture.frameUntil([&] { return callbacks == 3; }));
    EXPECT_TRUE(first.isValid());
    EXPECT_EQ(first, second);
    EXPECT_NE(missingError.find("missing.png"), std::string::npos);

    bool cached = false;
    const Handle<graphics::Texture> cachedLoad = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
    cachedLoad.onDone([&](const Handle<graphics::Texture>& done) { cached = done.get() == first; }, {});
    EXPECT_FALSE(cached);
    ASSERT_TRUE(fixture.frameUntil([&] { return cached; }));

    const Handle<std::shared_ptr<const core::Json>> brokenDocument = assets.loadAsync<std::shared_ptr<const core::Json>>("json", "data/broken.json");
    ASSERT_TRUE(fixture.frameUntil([&] { return brokenDocument.getState() == LoadState::Failed; }));
    EXPECT_STREQ(brokenDocument.getError()->what(), "The asset \"data/broken.json\" is not valid JSON, since it ends before its last value is complete.");

    // An image that does not decode names its file, whether it loads at once or in the background.
    const std::string brokenImage = "The image \"pictures/broken.png\" is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are .hdr, .png, .jpg, .jpeg, .webp, .tga, .bmp, .gif.";
    try {
        static_cast<void>(assets.load<graphics::Texture>("texture", "pictures/broken.png"));
        ADD_FAILURE() << "An image that does not decode loads.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(error.what(), brokenImage);
    }

    std::string imageError;
    const Handle<graphics::Texture> brokenLoad = assets.loadAsync<graphics::Texture>("texture", "pictures/broken.png");
    // clang-format off
    brokenLoad.onDone([&](const Handle<graphics::Texture>& done) {
        ASSERT_NE(done.getError(), nullptr);
        imageError = done.getError()->what();
    }, {});
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return !imageError.empty(); }));
    EXPECT_EQ(imageError, brokenImage);

    // A load whose owner ended before it finished never calls back, while the same load without an owner does.
    core::LifetimeSource owner;
    bool owned = false;
    bool unowned = false;
    const Handle<std::shared_ptr<const core::Json>> ownedLoad = assets.loadAsync<std::shared_ptr<const core::Json>>("json", "data/broken.json");
    ownedLoad.onDone([&owned](const Handle<std::shared_ptr<const core::Json>>&) { owned = true; }, owner.getLifetime());
    assets.bytesAsync("images/red.png", [&owned](const core::Result<std::vector<std::uint8_t>, LoadError>&) { owned = true; }, owner.getLifetime());
    const Handle<std::shared_ptr<const core::Json>> unownedLoad = assets.loadAsync<std::shared_ptr<const core::Json>>("json", "data/broken.json");
    unownedLoad.onDone([&unowned](const Handle<std::shared_ptr<const core::Json>>&) { unowned = true; }, {});
    owner.end();
    ASSERT_TRUE(fixture.frameUntil([&] { return unowned; }));
    fixture.frames(2);
    EXPECT_FALSE(owned);
}

TEST_F(AssetsManagerTest, SharesOneAssetBetweenBackgroundAndDirectLoads) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();

    // A direct load while the same asset decodes in the background caches it first, and the background load hands out that one.
    graphics::Texture background;
    const Handle<graphics::Texture> backgroundLoad = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
    backgroundLoad.onDone([&background](const Handle<graphics::Texture>& done) { background = done.get(); }, {});
    const graphics::Texture direct = assets.load<graphics::Texture>("texture", "images/red.png");
    ASSERT_TRUE(fixture.frameUntil([&] { return background.isValid(); }));
    EXPECT_EQ(background, direct);
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png"), direct);
    EXPECT_EQ(assets.getCachedCount(), 1U);
}

TEST_F(AssetsManagerTest, SpreadsUploadsOverFramesWithinTheBudget) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    EXPECT_DOUBLE_EQ(assets.getUploadBudget(), 0.004);
    EXPECT_THROW(assets.setUploadBudget(-1.0), std::invalid_argument);

    // Without a budget, every frame finalizes a single decoded asset, so a burst of loads never lands in one frame.
    assets.setUploadBudget(0.0);
    int finished = 0;
    std::vector<Handle<graphics::Texture>> images;
    for (const char* path : {"images/red.png", "images/blue.png"}) {
        const Handle<graphics::Texture>& image = images.emplace_back(assets.loadAsync<graphics::Texture>("texture", path));
        image.onDone([&finished](const Handle<graphics::Texture>& done) { finished += done.getError() == nullptr ? 1 : 0; }, {});
    }

    const Handle<std::shared_ptr<const core::Json>> document = assets.loadAsync<std::shared_ptr<const core::Json>>("json", "data/config.json");
    document.onDone([&finished](const Handle<std::shared_ptr<const core::Json>>& done) { finished += done.getError() == nullptr ? 1 : 0; }, {});

    int most = 0;
    int last = 0;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        most = std::max(most, finished - last);
        last = finished;
        return finished == 3;
    }));
    // clang-format on
    EXPECT_EQ(most, 1);

    // An app in the background that does not play there creates no GPU resources, and the uploads wait until it comes back.
    assets.setUploadBudget(1.0);
    fixture.engine().setBackgroundAudio(false);
    fixture.engine().handleEvent({.type = platform::Event::Type::Suspended});
    bool uploaded = false;
    const Handle<graphics::Texture> sharpLoad = assets.loadAsync<graphics::Texture>("texture", "images/red.png", {.options = graphics::TextureAssetOptions::write({.filter = graphics::Texture::Filter::Nearest})});
    sharpLoad.onDone([&uploaded](const Handle<graphics::Texture>& done) { uploaded = done.get().isValid(); }, {});
    ASSERT_TRUE(fixture.frameUntil([&] { return assets.getUploadCount() == 1; }));
    fixture.frames(3);
    EXPECT_FALSE(uploaded);
    fixture.engine().handleEvent({.type = platform::Event::Type::Resumed});
    fixture.frames(1);
    EXPECT_TRUE(uploaded);
}

TEST_F(AssetsManagerTest, PreloadsAndUnloadsGroups) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    const std::shared_ptr<const core::Json> manifest = assets.load<std::shared_ptr<const core::Json>>("json", "preload.json");
    assets.defineGroups(core::JsonReader(*manifest, "preload.json"));
    EXPECT_EQ(assets.getGroups(), (std::vector<std::string>{"broken", "empty", "menu"}));

    std::vector<float> progress;
    std::vector<std::string> errors{"unset"};
    int completions = 0;
    // clang-format off
    assets.preload("menu", [&](float fraction) { progress.push_back(fraction); }, [&](const std::vector<Manager::GroupFailure>& failures) {
        errors = describe(failures);
        ++completions;
    });
    // clang-format on
    assets.preload("menu", {}, [&](const std::vector<Manager::GroupFailure>&) { ++completions; });
    EXPECT_FALSE(assets.isGroupLoaded("menu"));
    EXPECT_LT(assets.getGroupProgress("menu"), 1.0F);

    ASSERT_TRUE(fixture.frameUntil([&] { return completions == 2; }));
    EXPECT_TRUE(errors.empty());
    EXPECT_EQ(progress.size(), 3U);
    EXPECT_FLOAT_EQ(progress.back(), 1.0F);
    EXPECT_TRUE(assets.isGroupLoaded("menu"));
    EXPECT_FLOAT_EQ(assets.getGroupProgress("menu"), 1.0F);

    bool again = false;
    assets.preload("menu", [&](float fraction) { again = fraction >= 1.0F; });
    ASSERT_TRUE(fixture.frameUntil([&] { return again; }));

    assets.unloadGroup("menu");
    EXPECT_FALSE(assets.isGroupLoaded("menu"));
    EXPECT_FLOAT_EQ(assets.getGroupProgress("menu"), 0.0F);
    EXPECT_GE(assets.releaseUnused(), 2U);
    EXPECT_EQ(assets.releaseUnused(), 0U);

    std::vector<std::string> brokenErrors;
    assets.preload("broken", {}, [&](const std::vector<Manager::GroupFailure>& failures) { brokenErrors = describe(failures); });
    ASSERT_TRUE(fixture.frameUntil([&] { return brokenErrors.size() == 2; }));

    // A group whose assets failed loads them again, which fails the same way while their files stay as they are, in the order in which their loads end.
    std::vector<std::string> repeatedErrors;
    assets.preload("broken", {}, [&](const std::vector<Manager::GroupFailure>& failures) { repeatedErrors = describe(failures); });
    ASSERT_TRUE(fixture.frameUntil([&] { return !repeatedErrors.empty(); }));
    EXPECT_TRUE(std::ranges::is_permutation(repeatedErrors, brokenErrors)) << ::testing::PrintToString(repeatedErrors);

    bool emptyDone = false;
    assets.preload("empty", {}, [&](const std::vector<Manager::GroupFailure>&) { emptyDone = true; });
    ASSERT_TRUE(fixture.frameUntil([&] { return emptyDone; }));

    EXPECT_THROW(assets.preload("missing"), std::invalid_argument);
    EXPECT_THROW(assets.unloadGroup("missing"), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(assets.getGroupProgress("missing")), std::invalid_argument);
    EXPECT_FALSE(assets.isGroupLoaded("missing"));
}

// The download of the assets that are not on the device takes the first half of the progress, which the listeners and the query report alike.
TEST_F(AssetsManagerTest, ReportsOneProgressForAGroupWhoseAssetsDownloadFirst) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    const std::shared_ptr<const core::Json> manifest = assets.load<std::shared_ptr<const core::Json>>("json", "preload.json");
    assets.defineGroups(core::JsonReader(*manifest, "preload.json"));
    Source::Progress downloading;
    Source::Completion downloaded;
    bool delivered = false;
    // clang-format off
    const core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [&delivered](std::string_view path) { return delivered || path != "data/config.json"; },
        [&downloading, &downloaded](std::vector<std::string>, Source::Progress progress, Source::Completion done) {
            downloading = std::move(progress);
            downloaded = std::move(done);
        }), {});
    // clang-format on

    std::vector<float> reported;
    bool loaded = false;
    assets.preload("menu", [&reported](float fraction) { reported.push_back(fraction); }, [&loaded](const std::vector<Manager::GroupFailure>&) { loaded = true; });
    ASSERT_TRUE(downloading);
    downloading(0.5F);
    ASSERT_FALSE(reported.empty());
    EXPECT_FLOAT_EQ(reported.back(), 0.25F);
    EXPECT_FLOAT_EQ(assets.getGroupProgress("menu"), 0.25F);

    delivered = true;
    downloaded({});
    EXPECT_FLOAT_EQ(assets.getGroupProgress("menu"), 0.5F);
    ASSERT_TRUE(fixture.frameUntil([&loaded] { return loaded; }));
    EXPECT_FLOAT_EQ(reported.back(), 1.0F);
    EXPECT_FLOAT_EQ(assets.getGroupProgress("menu"), 1.0F);
}

// The app offers to try again once the network is back, which loads what is missing and keeps what the group already holds.
TEST_F(AssetsManagerTest, LoadsAGroupThatFailedAgain) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    assets.defineGroup("level", {{.path = "images/red.png"}, {.path = "data/config.json"}});
    core::JobSystem& jobs = fixture.engine().getJobs();
    bool online = false;
    bool delivered = false;
    // clang-format off
    const core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [&delivered](std::string_view path) { return delivered || path != "data/config.json"; },
        [&online, &delivered, &jobs](std::vector<std::string>, Source::Progress, Source::Completion done) {
            jobs.postToFrame([&online, &delivered, done = std::move(done)] {
                delivered = online;
                if (online) {
                    done({});
                } else {
                    done(core::Failure{.message = "The network is away."});
                }
            });
        }), {});
    // clang-format on

    std::optional<std::vector<std::string>> errors;
    assets.preload("level", {}, [&errors](const std::vector<Manager::GroupFailure>& failures) { errors = describe(failures); });
    ASSERT_TRUE(fixture.frameUntil([&errors] { return errors.has_value(); }));
    EXPECT_EQ(*errors, (std::vector<std::string>{"data/config.json: The network is away."}));

    online = true;
    errors.reset();
    assets.preload("level", {}, [&errors](const std::vector<Manager::GroupFailure>& failures) { errors = describe(failures); });
    ASSERT_TRUE(fixture.frameUntil([&errors] { return errors.has_value(); }));
    EXPECT_TRUE(errors->empty());
    EXPECT_TRUE(assets.isGroupLoaded("level"));
}

// Files that a loader reads on its own come onto the device once each, by their normalized paths, and files already there call back at once, while a failure of the download reaches the callback and a synchronous read of a missing file throws.
TEST_F(AssetsManagerTest, BringsTheFilesThatALoaderReadsOntoTheDevice) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    std::vector<std::vector<std::string>> requests;
    const std::string failure = "The download failed.";
    core::JobSystem& jobs = fixture.engine().getJobs();
    // clang-format off
    const core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [](std::string_view path) { return path != "data/config.json" && path != "images/tile.png"; },
        [&requests, &failure, &jobs](std::vector<std::string> paths, Source::Progress, Source::Completion done) {
            requests.push_back(std::move(paths));
            jobs.postToFrame([&failure, done = std::move(done)] { done(core::Failure{.message = failure}); });
        }), {});
    // clang-format on

    bool local = false;
    assets.acquireAsync({"preload.json"}, [&local](const core::Result<void, LoadError>& brought) { local = brought.isOk(); });
    EXPECT_TRUE(local);
    EXPECT_TRUE(requests.empty());

    std::optional<core::Result<void, LoadError>> missing;
    assets.acquireAsync({"data/config.json", "./data/config.json", "images/tile.png", "preload.json"}, [&missing](const core::Result<void, LoadError>& brought) { missing = brought; });
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0], (std::vector<std::string>{"data/config.json", "images/tile.png"}));
    ASSERT_TRUE(fixture.frameUntil([&missing] { return missing.has_value(); }));
    ASSERT_FALSE(missing->isOk());
    EXPECT_EQ(missing->getFailure().getProblem(), LoadError::Problem::Download);
    EXPECT_STREQ(missing->getFailure().what(), "The download failed.");

    EXPECT_THROW(assets.requireLocal("data/config.json"), std::runtime_error);
    EXPECT_NO_THROW(assets.requireLocal("preload.json"));
}

// The last source added answers while it lives, the one before it answers again once its owner ends, and without a source every asset is on the device, as in an app that leaves out the content plugin.
TEST_F(AssetsManagerTest, AsksTheLastSourceThatLives) {
    std::map<std::string, std::string> files = getAssetFiles();
    files.emplace("haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.content"]}})");
    test::EngineFixture fixture(files);
    Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource first;
    core::LifetimeSource second;
    // clang-format off
    const auto make = [](bool local) {
        return std::make_shared<test::FakeAssetSource>([local](std::string_view) { return local; }, [](std::vector<std::string>, Source::Progress, Source::Completion) {});
    };
    // clang-format on
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));

    const core::Connection lacking = assets.addSource(make(false), first.getLifetime());
    const core::Connection holding = assets.addSource(make(true), second.getLifetime());
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));

    second.end();
    EXPECT_THROW(assets.requireLocal("images/red.png"), std::runtime_error);

    first.end();
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png").getSize(), math::Vec2(4.0F, 4.0F));
}

TEST_F(AssetsManagerTest, KeepsAGroupAsItWasWhenItsPreloadFails) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();

    // An entry without an asset type and an entry with invalid options fail the preload before the group gains a listener or starts to load.
    const std::vector<GroupManifest::Entry> untyped{{.path = "images/readme.txt"}};
    const std::vector<GroupManifest::Entry> misconfigured{{.path = "images/blue.png"}, {.path = "images/red.png", .options = {{"filter", "blurry"}}}};
    int staleProgress = 0;
    int staleCompletions = 0;
    for (const std::vector<GroupManifest::Entry>* broken : {&untyped, &misconfigured}) {
        assets.defineGroup("menu", *broken);
        EXPECT_THROW(assets.preload("menu", [&](float) { ++staleProgress; }, [&](const std::vector<Manager::GroupFailure>&) { ++staleCompletions; }), LoadError);
        EXPECT_FALSE(assets.isGroupLoaded("menu"));

        assets.defineGroup("menu", {{.path = "images/blue.png"}});
        std::vector<float> progress;
        bool completed = false;
        assets.preload("menu", [&](float fraction) { progress.push_back(fraction); }, [&](const std::vector<Manager::GroupFailure>&) { completed = true; });
        ASSERT_TRUE(fixture.frameUntil([&] { return completed; }));
        EXPECT_EQ(progress, std::vector<float>{1.0F});
        assets.unloadGroup("menu");
    }

    fixture.frames(1);
    EXPECT_EQ(staleProgress, 0);
    EXPECT_EQ(staleCompletions, 0);
}

// A feed that loads a new picture again and again and lets each one go leaves no record of all of them behind, while the asset that something holds stays in the cache.
TEST_F(AssetsManagerTest, ForgetsTheAssetsThatLeftWithoutAWarningOfTheSystem) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    const core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "avatar",
        .extensions = {".avatar"},
        .options = {"person"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request&) { return 3; },
        .finalize = [](int decoded, const Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    // clang-format on
    const auto load = [&assets](int person) { return assets.load<std::shared_ptr<int>>("avatar", "data/config.json", {{"person", person}}); };
    const std::shared_ptr<int> held = load(0);
    for (int person = 1; person <= 1000; ++person) {
        static_cast<void>(load(person));
    }

    EXPECT_EQ(load(0), held);
    EXPECT_LE(assets.releaseUnused(), Manager::kFirstSweep);
}

TEST_F(AssetsManagerTest, UnloadingDuringALoadDropsItsResults) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    assets.defineGroup("menu", {{.path = "images/red.png"}});

    // A preload that still waits completes with the failure that its group unloaded first.
    std::vector<std::string> failures;
    assets.preload("menu", {}, [&](const std::vector<Manager::GroupFailure>& errors) { failures = describe(errors); });
    assets.unloadGroup("menu");
    ASSERT_TRUE(fixture.frameUntil([&] { return assets.getPendingCount() == 0 && !failures.empty(); }));
    EXPECT_EQ(failures, (std::vector<std::string>{"The asset group \"menu\" was unloaded before it finished loading."}));
    EXPECT_FALSE(assets.isGroupLoaded("menu"));

    // The load of the group is given up before its asset is made, so none ever entered the cache.
    EXPECT_EQ(assets.releaseUnused(), 0U);

    // An empty group completes on the next frame, and unloading it before then keeps it unloaded.
    assets.defineGroup("empty", {});
    std::vector<std::string> emptyFailures;
    assets.preload("empty", {}, [&](const std::vector<Manager::GroupFailure>& errors) { emptyFailures = describe(errors); });
    assets.unloadGroup("empty");
    ASSERT_TRUE(fixture.frameUntil([&] { return !emptyFailures.empty(); }));
    fixture.frames(1);
    EXPECT_EQ(emptyFailures, (std::vector<std::string>{"The asset group \"empty\" was unloaded before it finished loading."}));
    EXPECT_FALSE(assets.isGroupLoaded("empty"));
}

TEST_F(AssetsManagerTest, ReloadsFilesWhosePathsHoldAnyCharacter) {
    test::EngineFixture fixture({{"content/data/a|b.json", R"({"level": 1})"}});
    Manager& assets = fixture.engine().getAssets();

    const auto held = assets.load<std::shared_ptr<const core::Json>>("json", "data/a|b.json");
    fixture.package().setFile("content/data/a|b.json", test::TestFiles::bytes(R"({"level": 2})"));
    EXPECT_EQ(assets.reload("data/a|b.json"), (Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data/a|b.json")->at("level"), 2);
}

TEST_F(AssetsManagerTest, ReplacesATypeByItsNameUntilItsOwnerEnds) {
    test::EngineFixture fixture({{"content/data/config.json", R"({"speed": 3})"}});
    Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource plugin;
    using Document = Manager::Type<std::shared_ptr<const core::Json>, core::Json, core::Json>;
    // clang-format off
    const Document doubled{
        .name = "json",
        .extensions = {".json"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](Manager::Request& request) {
            core::Json parsed = core::Json::parse(request.bytes.begin(), request.bytes.end());
            parsed["speed"] = parsed.at("speed").get<int>() * 2;
            return parsed;
        },
        .finalize = [](core::Json decoded, const Manager::Request&) { return std::make_shared<core::Json>(std::move(decoded)); },
        .view = [](std::shared_ptr<core::Json> resource) -> std::shared_ptr<const core::Json> { return resource; },
    };
    const Manager::Type<std::shared_ptr<int>, int, int> number{
        .name = "json",
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request&) { return 0; },
        .finalize = [](int decoded, const Manager::Request&) { return std::make_shared<int>(decoded); },
    };
    // clang-format on

    Document unknown = doubled;
    unknown.name = "level";
    EXPECT_NE(messageOf([&] { assets.addType(doubled, plugin.getLifetime()); }).find("The asset type \"json\" exists already."), std::string::npos);
    EXPECT_NE(messageOf([&] { static_cast<void>(assets.replaceType(number, plugin.getLifetime())); }).find("makes another kind of object"), std::string::npos);
    EXPECT_NE(messageOf([&] { static_cast<void>(assets.replaceType(unknown, plugin.getLifetime())); }).find("No asset type is named \"level\""), std::string::npos);

    const core::Connection replaced = assets.replaceType(doubled, plugin.getLifetime());
    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data/config.json")->at("speed"), 6);

    plugin.end();
    EXPECT_FALSE(replaced.isConnected());
    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data/config.json")->at("speed"), 3);
}

// A texture that reloads changes its resource in place, so every texture that a load handed out, at once or in the background, shows the new image.
TEST_F(AssetsManagerTest, ReloadsATextureIntoEveryValueThatALoadHandedOut) {
    test::EngineFixture fixture(getAssetFiles());
    Manager& assets = fixture.engine().getAssets();
    const graphics::Texture direct = assets.load<graphics::Texture>("texture", "images/red.png");
    const Handle<graphics::Texture> background = assets.loadAsync<graphics::Texture>("texture", "images/red.png");
    ASSERT_TRUE(fixture.frameUntil([&background] { return background.getState() != LoadState::Loading; }));
    const graphics::Texture copy = background.get();
    EXPECT_EQ(direct.getWidth(), 4);

    const std::vector<std::uint8_t> larger = test::TestFiles::pngImage(8, 8, 0xFF00FF00U);
    fixture.package().setFile("content/images/red.png", larger);
    EXPECT_EQ(assets.reload("images/red.png"), (Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(direct.getWidth(), 8);
    EXPECT_EQ(copy.getWidth(), 8);
    EXPECT_EQ(background.get().getWidth(), 8);
    EXPECT_EQ(assets.load<graphics::Texture>("texture", "images/red.png"), direct);
}

// The manager takes only the options that a type names, and no type names the options that every load keeps for itself.
TEST_F(AssetsManagerTest, RefusesTheOptionsThatATypeDoesNotName) {
    test::EngineFixture fixture({{"content/levels/one.level", "3"}});
    Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource plugin;
    // clang-format off
    Manager::Type<std::shared_ptr<int>, int, int> level{
        .name = "level",
        .extensions = {".level"},
        .options = {"scale"},
        .normalize = [](const core::Json& options) { return core::Json{{"scale", options.value("scale", 1)}}; },
        .decode = [](Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())) * request.options.at("scale").get<int>(); },
        .finalize = [](int decoded, const Manager::Request&) { return std::make_shared<int>(decoded); },
    };
    // clang-format on

    for (const char* reserved : {"owner", "cancel"}) {
        Manager::Type<std::shared_ptr<int>, int, int> taking = level;
        taking.options.emplace_back(reserved);
        EXPECT_EQ(messageOf([&] { assets.addType(taking, plugin.getLifetime()); }), std::string("The asset type \"level\" names the option \"") + reserved + "\", which every load keeps for itself. Give the option of the type another name.");
    }

    assets.addType(level, plugin.getLifetime());
    EXPECT_EQ(*assets.load<std::shared_ptr<int>>("level", "levels/one.level", {{"scale", 2}}), 6);
    try {
        static_cast<void>(assets.load<std::shared_ptr<int>>("level", "levels/one.level", {{"speed", 2}}));
        ADD_FAILURE() << "A load with an option that its type does not name loads.";
    } catch (const LoadError& error) {
        EXPECT_EQ(error.getProblem(), LoadError::Problem::Options);
        EXPECT_STREQ(error.what(), "Unknown option \"speed\".");
    }
}

// Assets that name the same file load it once through the cache before they are finalized, however many of them load at the same time.
TEST_F(AssetsManagerTest, LoadsTheDependenciesOfAnAssetOnceThroughTheCache) {
    test::EngineFixture fixture({{"content/tiles/grass.tile", "7"}, {"content/maps/one.map", "tiles/grass.tile"}, {"content/maps/two.map", "tiles/grass.tile"}, {"content/maps/three.map", "tiles/grass.tile"}, {"content/maps/lost.map", "tiles/missing.tile"}});
    Manager& assets = fixture.engine().getAssets();
    auto decodedTiles = std::make_shared<std::atomic<int>>(0);
    core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "tile",
        .extensions = {".tile"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [decodedTiles](Manager::Request& request) {
            ++*decodedTiles;
            return std::stoi(std::string(request.bytes.begin(), request.bytes.end()));
        },
        .finalize = [](int decoded, const Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    assets.addType<std::shared_ptr<int>, std::string, int>({
        .name = "map",
        .extensions = {".map"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [&assets](std::string decoded, const Manager::Request&) { return assets.load<std::shared_ptr<int>>("tile", decoded); },
        .dependencies = [](const std::string& decoded, const Manager::Request&) {
            return std::vector<Manager::Dependency>{{.type = "tile", .path = decoded, .options = core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on

    std::vector<Handle<std::shared_ptr<int>>> maps;
    for (const char* name : {"maps/one.map", "maps/two.map", "maps/three.map"}) {
        maps.push_back(assets.loadAsync<std::shared_ptr<int>>("map", name));
    }

    const Handle<std::shared_ptr<int>> lost = assets.loadAsync<std::shared_ptr<int>>("map", "maps/lost.map");
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        const bool mapsLoaded = std::ranges::all_of(maps, [](const Handle<std::shared_ptr<int>>& map) { return map.getState() != LoadState::Loading; });
        return mapsLoaded && lost.getState() != LoadState::Loading;
    }));
    // clang-format on
    EXPECT_EQ(decodedTiles->load(), 1);
    EXPECT_EQ(*maps.front().get(), 7);
    EXPECT_EQ(maps.front().get(), maps.back().get());
    ASSERT_NE(lost.getError(), nullptr);
    EXPECT_NE(std::string(lost.getError()->what()).find("tiles/missing.tile"), std::string::npos);
    EXPECT_EQ(assets.getPendingCount(), 0U);

    // A synchronous load loads the dependencies first as well, and finds the tile in the cache.
    EXPECT_EQ(assets.load<std::shared_ptr<int>>("map", "maps/one.map"), maps.front().get());
    EXPECT_EQ(decodedTiles->load(), 1);
}

// Files that lead back to themselves fail with a sentence that names one of them, instead of a load that never ends.
TEST_F(AssetsManagerTest, RefusesAssetsThatNeedThemselves) {
    test::EngineFixture fixture({{"content/links/a.link", "links/b.link"}, {"content/links/b.link", "links/c.link"}, {"content/links/c.link", "links/a.link"}, {"content/links/self.link", "links/self.link"}});
    Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<std::string>, std::string, std::string>({
        .name = "link",
        .extensions = {".link"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [](std::string decoded, const Manager::Request&) { return std::make_shared<std::string>(std::move(decoded)); },
        .dependencies = [](const std::string& decoded, const Manager::Request&) {
            return std::vector<Manager::Dependency>{{.type = "link", .path = decoded, .options = core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on

    for (const char* path : {"links/a.link", "links/self.link"}) {
        SCOPED_TRACE(path);
        const std::string message = "The asset \"" + std::string(path) + "\" needs itself through the files that it names, so none of them can load. Take the file that leads back to it out of one of them.";
        EXPECT_EQ(messageOf([&] { static_cast<void>(assets.load<std::shared_ptr<std::string>>("link", path)); }), message);

        const Handle<std::shared_ptr<std::string>> later = assets.loadAsync<std::shared_ptr<std::string>>("link", path);
        ASSERT_TRUE(fixture.frameUntil([&later] { return later.getState() != LoadState::Loading; }));
        ASSERT_NE(later.getError(), nullptr);
        EXPECT_EQ(std::string(later.getError()->what()), message);
        EXPECT_EQ(assets.getPendingCount(), 0U);
    }
}

// Bytes of the app make an asset of any type through its decoder and its finalizer, with the files it names loaded from the package through the cache, while the asset itself stays out of the cache and its events.
TEST_F(AssetsManagerTest, MakesAssetsFromBytesOutsideTheCache) {
    test::EngineFixture fixture({{"content/tiles/grass.tile", "7"}, {"content/clips/intro.mp4", "package"}});
    Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "tile",
        .extensions = {".tile"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())); },
        .finalize = [](int decoded, const Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    assets.addType<std::shared_ptr<int>, std::string, int>({
        .name = "map",
        .extensions = {".map"},
        .normalize = [](const core::Json& options) { return options; },
        .decode = [](Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [&assets](std::string decoded, const Manager::Request&) { return std::make_shared<int>(*assets.load<std::shared_ptr<int>>("tile", decoded) * 2); },
        .dependencies = [](const std::string& decoded, const Manager::Request&) {
            return std::vector<Manager::Dependency>{{.type = "tile", .path = decoded, .options = core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on
    std::vector<std::string> loadedPaths;
    // clang-format off
    const core::Connection loaded = fixture.engine().getEvents().on<Manager::AssetLoaded>([&loadedPaths](const Manager::AssetLoaded& asset, core::EventBus::Event&) {
        loadedPaths.push_back(asset.path);
    });
    // clang-format on

    // The tile that the test holds stays in the cache, where every map finds it.
    const std::string text = "tiles/grass.tile";
    const std::shared_ptr<int> tile = assets.load<std::shared_ptr<int>>("tile", text);
    const std::shared_ptr<int> map = assets.decode<std::shared_ptr<int>>("map", "downloads/one.map", std::vector<std::uint8_t>(text.begin(), text.end()));
    EXPECT_EQ(*map, 14);
    EXPECT_NE(assets.decode<std::shared_ptr<int>>("map", "downloads/one.map", std::vector<std::uint8_t>(text.begin(), text.end())), map);
    EXPECT_EQ(assets.getCachedCount(), 1U);

    const Handle<std::shared_ptr<int>> later = assets.decodeAsync<std::shared_ptr<int>>("map", "downloads/two.map", std::vector<std::uint8_t>(text.begin(), text.end()), {});
    ASSERT_TRUE(fixture.frameUntil([&later] { return later.getState() != LoadState::Loading; }));
    ASSERT_EQ(later.getError(), nullptr);
    EXPECT_EQ(*later.get(), 14);
    EXPECT_EQ(assets.getCachedCount(), 1U);
    EXPECT_EQ(assets.getPendingCount(), 0U);
    fixture.frames(1);
    EXPECT_EQ(loadedPaths, (std::vector<std::string>{"tiles/grass.tile"}));

    // A failure names the bytes by their name, and a type that streams reads the bytes instead of the file of the package with the same path.
    const std::string broken = "{";
    EXPECT_EQ(messageOf([&] { static_cast<void>(assets.decode<std::shared_ptr<const core::Json>>("json", "downloads/settings.json", std::vector<std::uint8_t>(broken.begin(), broken.end()))); }), "The asset \"downloads/settings.json\" is not valid JSON, since it ends before its last value is complete.");
    const std::string clip = "memory";
    const std::shared_ptr<graphics::VideoFile> video = assets.decode<std::shared_ptr<graphics::VideoFile>>("video", "clips/intro.mp4", std::vector<std::uint8_t>(clip.begin(), clip.end()));
    ASSERT_NE(video->getReader(), nullptr);
    std::array<std::uint8_t, 6> read{};
    EXPECT_EQ(video->getReader()->read(0, read), clip.size());
    EXPECT_EQ(std::string(read.begin(), read.end()), clip);
    EXPECT_EQ(assets.load<std::shared_ptr<graphics::VideoFile>>("video", "clips/intro.mp4")->getReader(), nullptr);
}

} // namespace haylen::assets
