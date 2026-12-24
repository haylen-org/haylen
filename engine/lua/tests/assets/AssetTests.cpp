#include <gtest/gtest.h>

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "core/EmbeddedFiles.hpp"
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
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Font.hpp"
#include "support/FakeAssetSource.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::assets {

class AssetsManagerTest : public ::testing::Test {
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

    // The reason of the load error that a call throws, or nothing when it throws none.
    [[nodiscard]] static std::optional<haylen::assets::LoadError::Problem> problemOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const haylen::assets::LoadError& failure) {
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

    static SlowLoad addSlowType(haylen::assets::Manager& assets, const haylen::core::LifetimeSource& plugin) {
        SlowLoad slow;
        // clang-format off
        assets.addType<std::shared_ptr<int>, int, int>({
            .name = "slow",
            .extensions = {".slow"},
            .normalize = [](const haylen::core::Json& options) { return options; },
            .decode = [stage = slow.stage](haylen::assets::Manager::Request&) {
                stage->store(SlowLoad::Stage::Decoding);
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                while (stage->load() != SlowLoad::Stage::Released && std::chrono::steady_clock::now() < deadline) {
                    std::this_thread::yield();
                }

                stage->store(SlowLoad::Stage::Decoded);
                return 3;
            },
            .finalize = [built = slow.built](int decoded, const haylen::assets::Manager::Request&) {
                built->store(true);
                return std::make_shared<int>(decoded);
            },
        }, plugin.getLifetime());
        // clang-format on
        return slow;
    }

    [[nodiscard]] static std::string getFontFile() {
        const std::span<const std::uint8_t> data = haylen::core::EmbeddedFiles::getDefaultFont();
        return {data.begin(), data.end()};
    }

    [[nodiscard]] static std::map<std::string, std::string> getAssetFiles() {
        const std::vector<std::uint8_t> red = test::TestFiles::pngImage(4, 4, 0xFF0000FFU);
        const std::vector<std::uint8_t> blue = test::TestFiles::pngImage(2, 2, 0x0000FFFFU);
        return {
            {"content/images/red.png", std::string(red.begin(), red.end())}, {"content/images/blue.png", std::string(blue.begin(), blue.end())}, {"content/images/readme.txt", "not an asset type"}, {"content/data/config.json", R"({"speed": 3})"}, {"content/data/broken.json", "{"}, {"content/pictures/broken.png", "not a picture"}, {"content/fonts/ui.ttf", getFontFile()}, {"content/preload.json", R"({"groups": {"menu": ["images/", {"path": "data/config.json", "type": "json"}], "broken": ["data/broken.json", "images/missing.png"], "empty": []}})"},
        };
    }
};

TEST_F(AssetsManagerTest, LoadsAndCachesSynchronously) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    const haylen::graphics::Texture red = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
    const haylen::graphics::Texture smooth = assets.load<haylen::graphics::Texture>("texture", "images/red.png", haylen::graphics::TextureAssetOptions::write({.filter = haylen::graphics::Texture::Filter::Linear}));
    const std::shared_ptr<haylen::text::Font> font = assets.load<std::shared_ptr<haylen::text::Font>>("font", "fonts/ui.ttf");
    EXPECT_EQ(red.getSize(), haylen::math::Vec2(4.0F, 4.0F));
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png"), red);
    EXPECT_NE(smooth, red);
    EXPECT_EQ(smooth.getOptions().filter, haylen::graphics::Texture::Filter::Linear);
    EXPECT_EQ(assets.load<std::shared_ptr<haylen::text::Font>>("font", "fonts/ui.ttf"), font);
    EXPECT_EQ(assets.getCachedCount(), 3U);

    EXPECT_EQ(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json")->at("speed"), 3);
    EXPECT_EQ(assets.text("data/config.json"), R"({"speed": 3})");
    EXPECT_EQ(assets.bytes("images/readme.txt").size(), 17U);
    EXPECT_TRUE(assets.exists("images/red.png"));
    EXPECT_FALSE(assets.exists("images/missing.png"));
    EXPECT_EQ(assets.list("images").size(), 3U);

    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/missing.png")), std::runtime_error);
    try {
        static_cast<void>(*assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/broken.json"));
        ADD_FAILURE() << "A JSON asset that is not valid JSON loads.";
    } catch (const haylen::assets::LoadError& error) {
        EXPECT_EQ(error.getProblem(), haylen::assets::LoadError::Problem::Unreadable);
        EXPECT_STREQ(error.what(), "The asset \"data/broken.json\" is not valid JSON, since it ends before its last value is complete.");
    }

    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("model", "images/red.png")), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/red.png", {{"filter", "blurry"}})), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.getTypeForPath("images/readme.txt")), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/red.png", {{"filter", "linear"}, {"sharpness", 4}})), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/red.png", {{"mipmaps", "yes"}})), haylen::assets::LoadError);
    EXPECT_TRUE(assets.load<haylen::graphics::Texture>("texture", "images/red.png", haylen::graphics::TextureAssetOptions::write({.filter = haylen::graphics::Texture::Filter::Linear, .mipmaps = true})).getOptions().hasMipmaps());
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json", {{"strict", true}})), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json", 3)), haylen::assets::LoadError);
}

TEST_F(AssetsManagerTest, NamesTheReasonOfEveryLoadThatFails) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    using Problem = haylen::assets::LoadError::Problem;

    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("model", "images/red.png")); }), Problem::UnknownType);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.getTypeForPath("images/readme.txt")); }), Problem::UnknownType);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Shader>("texture", "images/red.png")); }), Problem::OtherKind);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/red.png", {{"filter", "blurry"}})); }), Problem::Options);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/missing.png")); }), Problem::Missing);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "pictures/broken.png")); }), Problem::Unreadable);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/broken.json")); }), Problem::Unreadable);
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/red.png")); }), std::nullopt);

    // A file that downloads when the app asks for it never loads synchronously.
    // clang-format off
    const haylen::core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [](std::string_view path) { return path != "images/blue.png"; },
        [](std::vector<std::string>, haylen::assets::Source::Progress, haylen::assets::Source::Completion) {}), {});
    // clang-format on
    EXPECT_EQ(problemOf([&assets] { static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "images/blue.png")); }), Problem::NotLocal);
    EXPECT_EQ(haylen::core::EnumNames<Problem>::name(Problem::NotLocal), "notLocal");
}

// A load whose last handle went away is given up, so no callback runs and nothing stays in the cache, and a listener whose owner ended before the load ends hears nothing.
TEST_F(AssetsManagerTest, GivesUpALoadWhoseHandlesWentAway) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    using TextureHandle = haylen::assets::Handle<haylen::graphics::Texture>;

    int heard = 0;
    {
        const TextureHandle dropped = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
        dropped.onDone([&heard](const TextureHandle&) { ++heard; }, {});
    }
    haylen::core::LifetimeSource listener;
    const TextureHandle kept = assets.loadAsync<haylen::graphics::Texture>("texture", "images/blue.png");
    kept.onDone([&heard](const TextureHandle&) { ++heard; }, listener.getLifetime());
    listener.end();

    ASSERT_TRUE(fixture.frameUntil([&] { return kept.getState() != haylen::assets::LoadState::Loading && assets.getPendingCount() == 0; }));
    fixture.frames(2);
    EXPECT_EQ(heard, 0);
    EXPECT_EQ(kept.getState(), haylen::assets::LoadState::Ready);
    EXPECT_EQ(kept.get().getSize(), haylen::math::Vec2(2.0F, 2.0F));
    EXPECT_EQ(assets.getCachedCount(), 1U);
}

// A load whose cancellation ends fails its handle with the reason that it was cancelled, and the asset never reaches the cache.
TEST_F(AssetsManagerTest, CancelsALoadWhenItsCancellationEnds) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    using TextureHandle = haylen::assets::Handle<haylen::graphics::Texture>;

    haylen::core::LifetimeSource cancellation;
    const TextureHandle load = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png", {.cancellation = cancellation.getLifetime()});
    std::optional<haylen::assets::LoadError::Problem> problem;
    // clang-format off
    load.onDone([&problem](const TextureHandle& done) {
        ASSERT_NE(done.getError(), nullptr);
        problem = done.getError()->getProblem();
    }, {});
    // clang-format on
    cancellation.end();

    ASSERT_TRUE(fixture.frameUntil([&] { return problem.has_value() && assets.getPendingCount() == 0; }));
    EXPECT_EQ(problem, haylen::assets::LoadError::Problem::Cancelled);
    EXPECT_EQ(load.getState(), haylen::assets::LoadState::Failed);
    EXPECT_EQ(assets.getCachedCount(), 0U);
    EXPECT_THROW(static_cast<void>(load.get()), haylen::assets::LoadError);
}

// A cancellation that ends while the asset decodes on the pool fails the handle on the frame thread at once, and the decoded asset is given up instead of built.
TEST_F(AssetsManagerTest, CancelsALoadWhoseCancellationEndsWhileItDecodes) {
    test::LuaFixture fixture({{"content/levels/one.slow", "3"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    using NumberHandle = haylen::assets::Handle<std::shared_ptr<int>>;
    const haylen::core::LifetimeSource plugin;
    const SlowLoad slow = addSlowType(assets, plugin);

    haylen::core::LifetimeSource cancellation;
    const NumberHandle load = assets.loadAsync<std::shared_ptr<int>>("slow", "levels/one.slow", {.cancellation = cancellation.getLifetime()});
    std::optional<haylen::assets::LoadError::Problem> problem;
    // clang-format off
    load.onDone([&problem](const NumberHandle& done) {
        ASSERT_NE(done.getError(), nullptr);
        problem = done.getError()->getProblem();
    }, {});
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return slow.stage->load() == SlowLoad::Stage::Decoding; }));

    cancellation.end();
    ASSERT_TRUE(fixture.frameUntil([&] { return problem.has_value(); }));
    EXPECT_EQ(problem, haylen::assets::LoadError::Problem::Cancelled);
    EXPECT_EQ(slow.stage->load(), SlowLoad::Stage::Decoding);

    slow.stage->store(SlowLoad::Stage::Released);
    ASSERT_TRUE(fixture.frameUntil([&] { return slow.stage->load() == SlowLoad::Stage::Decoded && assets.getPendingCount() == 0; }));
    fixture.frames(2);
    EXPECT_FALSE(slow.built->load());
    EXPECT_EQ(load.getState(), haylen::assets::LoadState::Failed);
    EXPECT_EQ(assets.getCachedCount(), 0U);
}

// The owner of a load of Lua cancels it when it ends, and the promise rejects with the code `cancelled` without stopping the app.
TEST_F(AssetsManagerTest, CancelsALoadOfLuaWhenItsOwnerEnds) {
    test::LuaFixture fixture({{"content/levels/one.slow", "3"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const haylen::core::LifetimeSource plugin;
    const SlowLoad slow = addSlowType(assets, plugin);
    lua::modules::AssetsModule& forms = fixture.engine().getService<lua::ScriptPlugin>().getModule<lua::modules::AssetsModule>();
    forms.addPusher<std::shared_ptr<int>>("slow", [](lua_State* L, const std::shared_ptr<int>& asset) { lua_pushinteger(L, *asset); });

    fixture.runLua("owner = {} pending = require('haylen.assets').loadAsync('levels/one.slow', 'slow', {owner = owner})");
    ASSERT_TRUE(fixture.frameUntil([&] { return slow.stage->load() == SlowLoad::Stage::Decoding; }));
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            local value, message, failure = pending:await()
            result = table.concat({tostring(value), failure.code, message, tostring(message == failure.message)}, ' ')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return result"), "nil cancelled The call \"assets.loadAsync\" was cancelled. true");
    EXPECT_EQ(slow.stage->load(), SlowLoad::Stage::Decoding);

    slow.stage->store(SlowLoad::Stage::Released);
    ASSERT_TRUE(fixture.frameUntil([&] { return assets.getPendingCount() == 0; }));
    fixture.frames(2);
    EXPECT_FALSE(slow.built->load());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The manager learns when the last holder of an asset lets go, so a preloaded asset stays loaded until every group that holds it unloads.
TEST_F(AssetsManagerTest, PublishesLoadedUnloadedAndReloadedEvents) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::EventBus& events = fixture.engine().getEvents();
    std::vector<std::string> log;
    // clang-format off
    const auto record = [&log](std::string kind) {
        return [&log, kind](const auto& asset, haylen::core::EventBus::Event&) {
            log.push_back(kind + " " + asset.type + " " + asset.path);
        };
    };
    // clang-format on
    const haylen::core::Connection loaded = events.on<haylen::assets::Manager::AssetLoaded>(record("loaded"));
    const haylen::core::Connection unloaded = events.on<haylen::assets::Manager::AssetUnloaded>(record("unloaded"));
    const haylen::core::Connection reloaded = events.on<haylen::assets::Manager::AssetReloaded>(record("reloaded"));

    {
        const haylen::graphics::Texture red = assets.load<haylen::graphics::Texture>("texture", "./images/red.png");
        const haylen::graphics::Texture again = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
        EXPECT_TRUE(log.empty()) << "Asset events wait for the end of the frame.";
        fixture.frames(1);
        EXPECT_EQ(log, (std::vector<std::string>{"loaded texture images/red.png"}));

        fixture.package().setFile("content/images/red.png", test::TestFiles::pngImage(8, 8, 0x00FF00FFU));
        EXPECT_EQ(assets.reload("images/red.png"), (haylen::assets::Manager::Reload{.inPlace = 1}));
        fixture.frames(1);
        EXPECT_EQ(log.back(), "reloaded texture images/red.png");
        EXPECT_EQ(red.getSize(), haylen::math::Vec2(8.0F, 8.0F));
    }
    fixture.frames(1);
    EXPECT_EQ(log.back(), "unloaded texture images/red.png");

    assets.defineGroup("first", {{.path = "images/blue.png"}});
    assets.defineGroup("second", {{.path = "images/blue.png"}});
    int completions = 0;
    assets.preload("first", {}, [&completions](std::vector<std::string>) { ++completions; });
    assets.preload("second", {}, [&completions](std::vector<std::string>) { ++completions; });
    ASSERT_TRUE(fixture.frameUntil([&] { return completions == 2; }));
    fixture.frames(1);
    EXPECT_EQ(log.back(), "loaded texture images/blue.png");

    log.clear();
    assets.unloadGroup("first");
    fixture.frames(1);
    EXPECT_TRUE(log.empty());
    assets.unloadGroup("second");
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"unloaded texture images/blue.png"}));

    // clang-format off
    fixture.runLua(R"(
        local events = require('haylen.events')
        seen = {}
        events.on('assetLoaded', function(data) seen[#seen + 1] = 'loaded ' .. data.type .. ' ' .. data.path end)
        events.on('assetUnloaded', function(data) seen[#seen + 1] = 'unloaded ' .. data.path end)
        local font = require('haylen.assets').load('fonts/ui.ttf')
        font = nil
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(seen, ', ')"), "loaded font fonts/ui.ttf, unloaded fonts/ui.ttf");
}

TEST_F(AssetsManagerTest, EqualOptionsShareOneCachedAsset) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    const haylen::graphics::Texture preloaded = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png"), preloaded);
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png", haylen::graphics::TextureAssetOptions::write({.filter = haylen::graphics::Texture::Filter::Nearest})), preloaded);
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "./images/red.png", {{"wrap", "clamp"}}), preloaded);
    const std::shared_ptr<haylen::text::Font> font = assets.load<std::shared_ptr<haylen::text::Font>>("font", "fonts/ui.ttf");
    EXPECT_EQ(assets.load<std::shared_ptr<haylen::text::Font>>("font", "fonts/ui.ttf", haylen::core::Json::object()), font);
    EXPECT_EQ(assets.getCachedCount(), 2U);
}

TEST_F(AssetsManagerTest, ReleasesUnusedEntries) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    {
        const haylen::graphics::Texture temporary = assets.load<haylen::graphics::Texture>("texture", "images/blue.png");
        EXPECT_TRUE(temporary.isValid());
    }
    EXPECT_GE(assets.releaseUnused(), 1U);
    EXPECT_EQ(assets.releaseUnused(), 0U);
}

TEST_F(AssetsManagerTest, LoadsAsynchronouslyOnWorkers) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    haylen::graphics::Texture first;
    haylen::graphics::Texture second;
    std::string missingError;
    int callbacks = 0;
    const haylen::assets::Handle<haylen::graphics::Texture> firstLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
    const haylen::assets::Handle<haylen::graphics::Texture> secondLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
    const haylen::assets::Handle<haylen::graphics::Texture> missingLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/missing.png");
    EXPECT_EQ(firstLoad.getState(), haylen::assets::LoadState::Loading);
    // clang-format off
    firstLoad.onDone([&](const haylen::assets::Handle<haylen::graphics::Texture>& done) {
        first = done.get();
        ++callbacks;
    }, {});
    secondLoad.onDone([&](const haylen::assets::Handle<haylen::graphics::Texture>& done) {
        second = done.get();
        ++callbacks;
    }, {});
    missingLoad.onDone([&](const haylen::assets::Handle<haylen::graphics::Texture>& done) {
        ASSERT_NE(done.getError(), nullptr);
        missingError = done.getError()->what();
        EXPECT_EQ(done.getError()->getProblem(), haylen::assets::LoadError::Problem::Missing);
        ++callbacks;
    }, {});
    // clang-format on
    EXPECT_GE(assets.getPendingCount(), 1U);

    ASSERT_TRUE(fixture.frameUntil([&] { return callbacks == 3; }));
    EXPECT_TRUE(first.isValid());
    EXPECT_EQ(first, second);
    EXPECT_NE(missingError.find("missing.png"), std::string::npos);

    bool cached = false;
    const haylen::assets::Handle<haylen::graphics::Texture> cachedLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
    cachedLoad.onDone([&](const haylen::assets::Handle<haylen::graphics::Texture>& done) { cached = done.get() == first; }, {});
    EXPECT_FALSE(cached);
    ASSERT_TRUE(fixture.frameUntil([&] { return cached; }));

    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> brokenDocument = assets.loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "data/broken.json");
    ASSERT_TRUE(fixture.frameUntil([&] { return brokenDocument.getState() == haylen::assets::LoadState::Failed; }));
    EXPECT_STREQ(brokenDocument.getError()->what(), "The asset \"data/broken.json\" is not valid JSON, since it ends before its last value is complete.");

    // An image that does not decode names its file, whether it loads at once or in the background.
    const std::string brokenImage = "The image \"pictures/broken.png\" is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are .hdr, .png, .jpg, .jpeg, .webp, .tga, .bmp, .gif.";
    try {
        static_cast<void>(assets.load<haylen::graphics::Texture>("texture", "pictures/broken.png"));
        ADD_FAILURE() << "An image that does not decode loads.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(error.what(), brokenImage);
    }

    std::string imageError;
    const haylen::assets::Handle<haylen::graphics::Texture> brokenLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "pictures/broken.png");
    // clang-format off
    brokenLoad.onDone([&](const haylen::assets::Handle<haylen::graphics::Texture>& done) {
        ASSERT_NE(done.getError(), nullptr);
        imageError = done.getError()->what();
    }, {});
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return !imageError.empty(); }));
    EXPECT_EQ(imageError, brokenImage);

    // A load whose owner ended before it finished never calls back, while the same load without an owner does.
    haylen::core::LifetimeSource owner;
    bool owned = false;
    bool unowned = false;
    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> ownedLoad = assets.loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "data/broken.json");
    ownedLoad.onDone([&owned](const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>>&) { owned = true; }, owner.getLifetime());
    assets.bytesAsync("images/red.png", [&owned](const haylen::core::Result<std::vector<std::uint8_t>, haylen::assets::LoadError>&) { owned = true; }, owner.getLifetime());
    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> unownedLoad = assets.loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "data/broken.json");
    unownedLoad.onDone([&unowned](const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>>&) { unowned = true; }, {});
    owner.end();
    ASSERT_TRUE(fixture.frameUntil([&] { return unowned; }));
    fixture.frames(2);
    EXPECT_FALSE(owned);
}

TEST_F(AssetsManagerTest, SharesOneAssetBetweenBackgroundAndDirectLoads) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    // A direct load while the same asset decodes in the background caches it first, and the background load hands out that one.
    haylen::graphics::Texture background;
    const haylen::assets::Handle<haylen::graphics::Texture> backgroundLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
    backgroundLoad.onDone([&background](const haylen::assets::Handle<haylen::graphics::Texture>& done) { background = done.get(); }, {});
    const haylen::graphics::Texture direct = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
    ASSERT_TRUE(fixture.frameUntil([&] { return background.isValid(); }));
    EXPECT_EQ(background, direct);
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png"), direct);
    EXPECT_EQ(assets.getCachedCount(), 1U);
}

TEST_F(AssetsManagerTest, SpreadsUploadsOverFramesWithinTheBudget) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    EXPECT_DOUBLE_EQ(assets.getUploadBudget(), 0.004);
    EXPECT_THROW(assets.setUploadBudget(-1.0), std::invalid_argument);

    // Without a budget, every frame finalizes a single decoded asset, so a burst of loads never lands in one frame.
    assets.setUploadBudget(0.0);
    int finished = 0;
    std::vector<haylen::assets::Handle<haylen::graphics::Texture>> images;
    for (const char* path : {"images/red.png", "images/blue.png"}) {
        const haylen::assets::Handle<haylen::graphics::Texture>& image = images.emplace_back(assets.loadAsync<haylen::graphics::Texture>("texture", path));
        image.onDone([&finished](const haylen::assets::Handle<haylen::graphics::Texture>& done) { finished += done.getError() == nullptr ? 1 : 0; }, {});
    }

    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> document = assets.loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json");
    document.onDone([&finished](const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>>& done) { finished += done.getError() == nullptr ? 1 : 0; }, {});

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

    // An app in the background creates no GPU resources, and the uploads wait until it comes back.
    assets.setUploadBudget(1.0);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    bool uploaded = false;
    const haylen::assets::Handle<haylen::graphics::Texture> smoothLoad = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png", {.options = haylen::graphics::TextureAssetOptions::write({.filter = haylen::graphics::Texture::Filter::Linear})});
    smoothLoad.onDone([&uploaded](const haylen::assets::Handle<haylen::graphics::Texture>& done) { uploaded = done.get().isValid(); }, {});
    ASSERT_TRUE(fixture.frameUntil([&] { return assets.getUploadCount() == 1; }));
    fixture.frames(3);
    EXPECT_FALSE(uploaded);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    fixture.frames(1);
    EXPECT_TRUE(uploaded);
}

TEST_F(AssetsManagerTest, PreloadsAndUnloadsGroups) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const std::shared_ptr<const haylen::core::Json> manifest = assets.load<std::shared_ptr<const haylen::core::Json>>("json", "preload.json");
    assets.defineGroups(haylen::core::JsonReader(*manifest, "preload.json"));
    EXPECT_EQ(assets.getGroups(), (std::vector<std::string>{"broken", "empty", "menu"}));

    std::vector<float> progress;
    std::vector<std::string> errors{"unset"};
    int completions = 0;
    // clang-format off
    assets.preload("menu", [&](float fraction) { progress.push_back(fraction); }, [&](std::vector<std::string> failures) {
        errors = failures;
        ++completions;
    });
    // clang-format on
    assets.preload("menu", {}, [&](std::vector<std::string>) { ++completions; });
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

    std::vector<std::string> brokenErrors;
    assets.preload("broken", {}, [&](std::vector<std::string> failures) { brokenErrors = failures; });
    ASSERT_TRUE(fixture.frameUntil([&] { return brokenErrors.size() == 2; }));

    // A group that loaded completes every later preload with the failures of its load.
    std::vector<std::string> repeatedErrors;
    assets.preload("broken", {}, [&](std::vector<std::string> failures) { repeatedErrors = failures; });
    ASSERT_TRUE(fixture.frameUntil([&] { return !repeatedErrors.empty(); }));
    EXPECT_EQ(repeatedErrors, brokenErrors);

    bool emptyDone = false;
    assets.preload("empty", {}, [&](std::vector<std::string>) { emptyDone = true; });
    ASSERT_TRUE(fixture.frameUntil([&] { return emptyDone; }));

    EXPECT_THROW(assets.preload("missing"), std::invalid_argument);
    EXPECT_THROW(assets.unloadGroup("missing"), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(assets.getGroupProgress("missing")), std::invalid_argument);
    EXPECT_FALSE(assets.isGroupLoaded("missing"));
}

// The download of the assets that are not on the device takes the first half of the progress, which the listeners and the query report alike.
TEST_F(AssetsManagerTest, ReportsOneProgressForAGroupWhoseAssetsDownloadFirst) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const std::shared_ptr<const haylen::core::Json> manifest = assets.load<std::shared_ptr<const haylen::core::Json>>("json", "preload.json");
    assets.defineGroups(haylen::core::JsonReader(*manifest, "preload.json"));
    haylen::assets::Source::Progress downloading;
    haylen::assets::Source::Completion downloaded;
    bool delivered = false;
    // clang-format off
    const haylen::core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [&delivered](std::string_view path) { return delivered || path != "data/config.json"; },
        [&downloading, &downloaded](std::vector<std::string>, haylen::assets::Source::Progress progress, haylen::assets::Source::Completion done) {
            downloading = std::move(progress);
            downloaded = std::move(done);
        }), {});
    // clang-format on

    std::vector<float> reported;
    bool loaded = false;
    assets.preload("menu", [&reported](float fraction) { reported.push_back(fraction); }, [&loaded](std::vector<std::string>) { loaded = true; });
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

// Files that a loader reads on its own come onto the device once each, by their normalized paths, and files already there call back at once, while a failure of the download reaches the callback and a synchronous read of a missing file throws.
TEST_F(AssetsManagerTest, BringsTheFilesThatALoaderReadsOntoTheDevice) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    std::vector<std::vector<std::string>> requests;
    const std::string failure = "The download failed.";
    haylen::core::JobSystem& jobs = fixture.engine().getJobs();
    // clang-format off
    const haylen::core::Connection source = assets.addSource(std::make_shared<test::FakeAssetSource>(
        [](std::string_view path) { return path != "data/config.json" && path != "images/tile.png"; },
        [&requests, &failure, &jobs](std::vector<std::string> paths, haylen::assets::Source::Progress, haylen::assets::Source::Completion done) {
            requests.push_back(std::move(paths));
            jobs.postToFrame([&failure, done = std::move(done)] { done(haylen::core::Failure{.message = failure}); });
        }), {});
    // clang-format on

    bool local = false;
    assets.acquireAsync({"preload.json"}, [&local](const haylen::core::Result<void, haylen::assets::LoadError>& brought) { local = brought.isOk(); });
    EXPECT_TRUE(local);
    EXPECT_TRUE(requests.empty());

    std::optional<haylen::core::Result<void, haylen::assets::LoadError>> missing;
    assets.acquireAsync({"data/config.json", "./data/config.json", "images/tile.png", "preload.json"}, [&missing](const haylen::core::Result<void, haylen::assets::LoadError>& brought) { missing = brought; });
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0], (std::vector<std::string>{"data/config.json", "images/tile.png"}));
    ASSERT_TRUE(fixture.frameUntil([&missing] { return missing.has_value(); }));
    ASSERT_FALSE(missing->isOk());
    EXPECT_EQ(missing->getFailure().getProblem(), haylen::assets::LoadError::Problem::Download);
    EXPECT_STREQ(missing->getFailure().what(), "The download failed.");

    EXPECT_THROW(assets.requireLocal("data/config.json"), std::runtime_error);
    EXPECT_NO_THROW(assets.requireLocal("preload.json"));
}

// The last source added answers while it lives, the one before it answers again once its owner ends, and without a source every asset is on the device, as in an app that leaves out the content plugin.
TEST_F(AssetsManagerTest, AsksTheLastSourceThatLives) {
    std::map<std::string, std::string> files = getAssetFiles();
    files.emplace("haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.content"]}})");
    test::LuaFixture fixture(files);
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource first;
    haylen::core::LifetimeSource second;
    // clang-format off
    const auto make = [](bool local) {
        return std::make_shared<test::FakeAssetSource>([local](std::string_view) { return local; }, [](std::vector<std::string>, haylen::assets::Source::Progress, haylen::assets::Source::Completion) {});
    };
    // clang-format on
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));

    const haylen::core::Connection lacking = assets.addSource(make(false), first.getLifetime());
    const haylen::core::Connection holding = assets.addSource(make(true), second.getLifetime());
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));

    second.end();
    EXPECT_THROW(assets.requireLocal("images/red.png"), std::runtime_error);

    first.end();
    EXPECT_NO_THROW(assets.requireLocal("images/red.png"));
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png").getSize(), haylen::math::Vec2(4.0F, 4.0F));
}

TEST_F(AssetsManagerTest, KeepsAGroupAsItWasWhenItsPreloadFails) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    // An entry without an asset type and an entry with invalid options fail the preload before the group gains a listener or starts to load.
    const std::vector<haylen::assets::GroupManifest::Entry> untyped{{.path = "images/readme.txt"}};
    const std::vector<haylen::assets::GroupManifest::Entry> misconfigured{{.path = "images/blue.png"}, {.path = "images/red.png", .options = {{"filter", "blurry"}}}};
    int staleProgress = 0;
    int staleCompletions = 0;
    for (const std::vector<haylen::assets::GroupManifest::Entry>* broken : {&untyped, &misconfigured}) {
        assets.defineGroup("menu", *broken);
        EXPECT_THROW(assets.preload("menu", [&](float) { ++staleProgress; }, [&](std::vector<std::string>) { ++staleCompletions; }), haylen::assets::LoadError);
        EXPECT_FALSE(assets.isGroupLoaded("menu"));

        assets.defineGroup("menu", {{.path = "images/blue.png"}});
        std::vector<float> progress;
        bool completed = false;
        assets.preload("menu", [&](float fraction) { progress.push_back(fraction); }, [&](std::vector<std::string>) { completed = true; });
        ASSERT_TRUE(fixture.frameUntil([&] { return completed; }));
        EXPECT_EQ(progress, std::vector<float>{1.0F});
        assets.unloadGroup("menu");
    }

    fixture.frames(1);
    EXPECT_EQ(staleProgress, 0);
    EXPECT_EQ(staleCompletions, 0);
}

TEST_F(AssetsManagerTest, UnloadingDuringALoadDropsItsResults) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    assets.defineGroup("menu", {{.path = "images/red.png"}});

    // A preload that still waits completes with the failure that its group unloaded first.
    std::vector<std::string> failures;
    assets.preload("menu", {}, [&](std::vector<std::string> errors) { failures = errors; });
    assets.unloadGroup("menu");
    ASSERT_TRUE(fixture.frameUntil([&] { return assets.getPendingCount() == 0 && !failures.empty(); }));
    EXPECT_EQ(failures, (std::vector<std::string>{"The asset group \"menu\" was unloaded before it finished loading."}));
    EXPECT_FALSE(assets.isGroupLoaded("menu"));

    // The load of the group is given up before its asset is made, so none ever entered the cache.
    EXPECT_EQ(assets.releaseUnused(), 0U);

    // An empty group completes on the next frame, and unloading it before then keeps it unloaded.
    assets.defineGroup("empty", {});
    std::vector<std::string> emptyFailures;
    assets.preload("empty", {}, [&](std::vector<std::string> errors) { emptyFailures = errors; });
    assets.unloadGroup("empty");
    ASSERT_TRUE(fixture.frameUntil([&] { return !emptyFailures.empty(); }));
    fixture.frames(1);
    EXPECT_EQ(emptyFailures, (std::vector<std::string>{"The asset group \"empty\" was unloaded before it finished loading."}));
    EXPECT_FALSE(assets.isGroupLoaded("empty"));
}

TEST_F(AssetsManagerTest, ReloadsFilesWhosePathsHoldAnyCharacter) {
    test::LuaFixture fixture({{"content/data/a|b.json", R"({"level": 1})"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    const auto held = assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/a|b.json");
    fixture.package().setFile("content/data/a|b.json", test::TestFiles::bytes(R"({"level": 2})"));
    EXPECT_EQ(assets.reload("data/a|b.json"), (haylen::assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/a|b.json")->at("level"), 2);
}

TEST_F(AssetsManagerTest, AddsTypesWhoseLoadsHandOutTheirValues) {
    test::LuaFixture fixture({{"content/levels/one.level", "3"}, {"content/levels/one.fragile", "3"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "level",
        .extensions = {".LEVEL"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())); },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    // clang-format on

    EXPECT_TRUE(assets.hasType("level"));
    EXPECT_EQ(assets.getTypeForPath("levels/one.level"), "level");
    EXPECT_EQ(*assets.load<std::shared_ptr<int>>("level", "levels/one.level"), 3);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("level", "levels/one.level")), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>((assets.addType<std::shared_ptr<int>, int, int>({.name = "broken"}, plugin.getLifetime()))), std::invalid_argument);

    // A type whose resources fail to build on the frame thread hands the failure to the load that waits for it, which then no longer counts as pending.
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "fragile",
        .extensions = {".fragile"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request&) { return 0; },
        .finalize = [](int, const haylen::assets::Manager::Request&) -> std::shared_ptr<int> { throw std::runtime_error("The fragile asset could not be built."); },
    }, plugin.getLifetime());
    // clang-format on
    std::string failure;
    const haylen::assets::Handle<std::shared_ptr<int>> fragile = assets.loadAsync<std::shared_ptr<int>>("fragile", "levels/one.fragile");
    fragile.onDone([&failure](const haylen::assets::Handle<std::shared_ptr<int>>& done) { failure = done.getError() != nullptr ? done.getError()->what() : "loaded"; }, {});
    ASSERT_TRUE(fixture.frameUntil([&] { return !failure.empty(); }));
    EXPECT_EQ(failure, "The fragile asset could not be built.");
    ASSERT_NE(fragile.getError(), nullptr);
    EXPECT_EQ(fragile.getError()->getProblem(), haylen::assets::LoadError::Problem::Creation);
    EXPECT_EQ(assets.getPendingCount(), 0U);

    // Lua loads an asset of a new type once the plugin of the type tells how Lua sees it.
    fixture.runLua("assets = require('haylen.assets')");
    EXPECT_NE(fixture.lua("assets.load('levels/one.level')").find("The asset type \"level\" loads, but no Lua module of the app gives it a form in Lua. Add a module that gives assets of this type a form in Lua."), std::string::npos);
    EXPECT_NE(fixture.lua("assets.load('level', 'levels/one.level')").find("The asset type \"levels/one.level\" does not exist."), std::string::npos);
    lua::modules::AssetsModule& forms = fixture.engine().getService<lua::ScriptPlugin>().getModule<lua::modules::AssetsModule>();
    forms.addPusher<std::shared_ptr<int>>("level", [](lua_State* L, const std::shared_ptr<int>& asset) { lua_pushinteger(L, *asset); });
    EXPECT_EQ(fixture.lua("return assets.load('levels/one.level')"), "3");
    EXPECT_THROW(forms.addPusher<std::shared_ptr<int>>("level", [](lua_State* L, const std::shared_ptr<int>&) { lua_pushnil(L); }), std::invalid_argument);

    // The types go with the plugin that added them.
    plugin.end();
    EXPECT_FALSE(assets.hasType("level"));
    EXPECT_NE(fixture.lua("assets.load('levels/one.level', 'level')").find("The asset type \"level\" does not exist."), std::string::npos);
}

TEST_F(AssetsManagerTest, ReplacesATypeByItsNameUntilItsOwnerEnds) {
    test::LuaFixture fixture({{"content/data/config.json", R"({"speed": 3})"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    using Document = haylen::assets::Manager::Type<std::shared_ptr<const haylen::core::Json>, haylen::core::Json, haylen::core::Json>;
    // clang-format off
    const Document doubled{
        .name = "json",
        .extensions = {".json"},
        .normalize = [](const haylen::core::Json&) { return haylen::core::Json::object(); },
        .decode = [](haylen::assets::Manager::Request& request) {
            haylen::core::Json parsed = haylen::core::Json::parse(request.bytes.begin(), request.bytes.end());
            parsed["speed"] = parsed.at("speed").get<int>() * 2;
            return parsed;
        },
        .finalize = [](haylen::core::Json decoded, const haylen::assets::Manager::Request&) { return std::make_shared<haylen::core::Json>(std::move(decoded)); },
        .view = [](std::shared_ptr<haylen::core::Json> resource) -> std::shared_ptr<const haylen::core::Json> { return resource; },
    };
    const haylen::assets::Manager::Type<std::shared_ptr<int>, int, int> number{
        .name = "json",
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request&) { return 0; },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    };
    // clang-format on

    Document unknown = doubled;
    unknown.name = "level";
    EXPECT_NE(messageOf([&] { static_cast<void>(assets.addType(doubled, plugin.getLifetime())); }).find("The asset type \"json\" exists already."), std::string::npos);
    EXPECT_NE(messageOf([&] { static_cast<void>(assets.replaceType(number, plugin.getLifetime())); }).find("makes another kind of object"), std::string::npos);
    EXPECT_NE(messageOf([&] { static_cast<void>(assets.replaceType(unknown, plugin.getLifetime())); }).find("No asset type is named \"level\""), std::string::npos);

    const haylen::core::Connection replaced = assets.replaceType(doubled, plugin.getLifetime());
    EXPECT_EQ(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json")->at("speed"), 6);

    plugin.end();
    EXPECT_FALSE(replaced.isConnected());
    EXPECT_EQ(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json")->at("speed"), 3);
}

// A texture that reloads changes its resource in place, so every texture that a load handed out, at once or in the background, shows the new image.
TEST_F(AssetsManagerTest, ReloadsATextureIntoEveryValueThatALoadHandedOut) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const haylen::graphics::Texture direct = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
    const haylen::assets::Handle<haylen::graphics::Texture> background = assets.loadAsync<haylen::graphics::Texture>("texture", "images/red.png");
    ASSERT_TRUE(fixture.frameUntil([&background] { return background.getState() != haylen::assets::LoadState::Loading; }));
    const haylen::graphics::Texture copy = background.get();
    EXPECT_EQ(direct.getWidth(), 4);

    const std::vector<std::uint8_t> larger = test::TestFiles::pngImage(8, 8, 0x00FF00FFU);
    fixture.package().setFile("content/images/red.png", larger);
    EXPECT_EQ(assets.reload("images/red.png"), (haylen::assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(direct.getWidth(), 8);
    EXPECT_EQ(copy.getWidth(), 8);
    EXPECT_EQ(background.get().getWidth(), 8);
    EXPECT_EQ(assets.load<haylen::graphics::Texture>("texture", "images/red.png"), direct);
}

// The manager takes only the options that a type names, and no type names the options that every load keeps for itself.
TEST_F(AssetsManagerTest, RefusesTheOptionsThatATypeDoesNotName) {
    test::LuaFixture fixture({{"content/levels/one.level", "3"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    // clang-format off
    haylen::assets::Manager::Type<std::shared_ptr<int>, int, int> level{
        .name = "level",
        .extensions = {".level"},
        .options = {"scale"},
        .normalize = [](const haylen::core::Json& options) { return haylen::core::Json{{"scale", options.value("scale", 1)}}; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())) * request.options.at("scale").get<int>(); },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    };
    // clang-format on

    for (const char* reserved : {"owner", "cancel"}) {
        haylen::assets::Manager::Type<std::shared_ptr<int>, int, int> taking = level;
        taking.options.emplace_back(reserved);
        EXPECT_EQ(messageOf([&] { static_cast<void>(assets.addType(taking, plugin.getLifetime())); }), std::string("The asset type \"level\" names the option \"") + reserved + "\", which every load keeps for itself. Give the option of the type another name.");
    }

    static_cast<void>(assets.addType(level, plugin.getLifetime()));
    EXPECT_EQ(*assets.load<std::shared_ptr<int>>("level", "levels/one.level", {{"scale", 2}}), 6);
    try {
        static_cast<void>(assets.load<std::shared_ptr<int>>("level", "levels/one.level", {{"speed", 2}}));
        ADD_FAILURE() << "A load with an option that its type does not name loads.";
    } catch (const haylen::assets::LoadError& error) {
        EXPECT_EQ(error.getProblem(), haylen::assets::LoadError::Problem::Options);
        EXPECT_STREQ(error.what(), "Unknown option \"speed\".");
    }
}

// Assets that name the same file load it once through the cache before they are finalized, however many of them load at the same time.
TEST_F(AssetsManagerTest, LoadsTheDependenciesOfAnAssetOnceThroughTheCache) {
    test::LuaFixture fixture({{"content/tiles/grass.tile", "7"}, {"content/maps/one.map", "tiles/grass.tile"}, {"content/maps/two.map", "tiles/grass.tile"}, {"content/maps/three.map", "tiles/grass.tile"}, {"content/maps/lost.map", "tiles/missing.tile"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    auto decodedTiles = std::make_shared<std::atomic<int>>(0);
    haylen::core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "tile",
        .extensions = {".tile"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [decodedTiles](haylen::assets::Manager::Request& request) {
            ++*decodedTiles;
            return std::stoi(std::string(request.bytes.begin(), request.bytes.end()));
        },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    assets.addType<std::shared_ptr<int>, std::string, int>({
        .name = "map",
        .extensions = {".map"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [&assets](std::string decoded, const haylen::assets::Manager::Request&) { return assets.load<std::shared_ptr<int>>("tile", decoded); },
        .dependencies = [](const std::string& decoded, const haylen::assets::Manager::Request&) {
            return std::vector<haylen::assets::Manager::Dependency>{{.type = "tile", .path = decoded, .options = haylen::core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on

    std::vector<haylen::assets::Handle<std::shared_ptr<int>>> maps;
    for (const char* name : {"maps/one.map", "maps/two.map", "maps/three.map"}) {
        maps.push_back(assets.loadAsync<std::shared_ptr<int>>("map", name));
    }

    const haylen::assets::Handle<std::shared_ptr<int>> lost = assets.loadAsync<std::shared_ptr<int>>("map", "maps/lost.map");
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        const bool mapsLoaded = std::ranges::all_of(maps, [](const haylen::assets::Handle<std::shared_ptr<int>>& map) { return map.getState() != haylen::assets::LoadState::Loading; });
        return mapsLoaded && lost.getState() != haylen::assets::LoadState::Loading;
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
    test::LuaFixture fixture({{"content/links/a.link", "links/b.link"}, {"content/links/b.link", "links/c.link"}, {"content/links/c.link", "links/a.link"}, {"content/links/self.link", "links/self.link"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<std::string>, std::string, std::string>({
        .name = "link",
        .extensions = {".link"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [](std::string decoded, const haylen::assets::Manager::Request&) { return std::make_shared<std::string>(std::move(decoded)); },
        .dependencies = [](const std::string& decoded, const haylen::assets::Manager::Request&) {
            return std::vector<haylen::assets::Manager::Dependency>{{.type = "link", .path = decoded, .options = haylen::core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on

    for (const char* path : {"links/a.link", "links/self.link"}) {
        SCOPED_TRACE(path);
        const std::string message = "The asset \"" + std::string(path) + "\" needs itself through the files that it names, so none of them can load. Take the file that leads back to it out of one of them.";
        EXPECT_EQ(messageOf([&] { static_cast<void>(assets.load<std::shared_ptr<std::string>>("link", path)); }), message);

        const haylen::assets::Handle<std::shared_ptr<std::string>> later = assets.loadAsync<std::shared_ptr<std::string>>("link", path);
        ASSERT_TRUE(fixture.frameUntil([&later] { return later.getState() != haylen::assets::LoadState::Loading; }));
        ASSERT_NE(later.getError(), nullptr);
        EXPECT_EQ(std::string(later.getError()->what()), message);
        EXPECT_EQ(assets.getPendingCount(), 0U);
    }
}

// Bytes of the app make an asset of any type through its decoder and its finalizer, with the files it names loaded from the package through the cache, while the asset itself stays out of the cache and its events.
TEST_F(AssetsManagerTest, MakesAssetsFromBytesOutsideTheCache) {
    test::LuaFixture fixture({{"content/tiles/grass.tile", "7"}, {"content/clips/intro.mp4", "package"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "tile",
        .extensions = {".tile"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())); },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    assets.addType<std::shared_ptr<int>, std::string, int>({
        .name = "map",
        .extensions = {".map"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [&assets](std::string decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(*assets.load<std::shared_ptr<int>>("tile", decoded) * 2); },
        .dependencies = [](const std::string& decoded, const haylen::assets::Manager::Request&) {
            return std::vector<haylen::assets::Manager::Dependency>{{.type = "tile", .path = decoded, .options = haylen::core::Json::object()}};
        },
    }, plugin.getLifetime());
    // clang-format on
    std::vector<std::string> loadedPaths;
    // clang-format off
    const haylen::core::Connection loaded = fixture.engine().getEvents().on<haylen::assets::Manager::AssetLoaded>([&loadedPaths](const haylen::assets::Manager::AssetLoaded& asset, haylen::core::EventBus::Event&) {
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

    const haylen::assets::Handle<std::shared_ptr<int>> later = assets.decodeAsync<std::shared_ptr<int>>("map", "downloads/two.map", std::vector<std::uint8_t>(text.begin(), text.end()), {});
    ASSERT_TRUE(fixture.frameUntil([&later] { return later.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_EQ(later.getError(), nullptr);
    EXPECT_EQ(*later.get(), 14);
    EXPECT_EQ(assets.getCachedCount(), 1U);
    EXPECT_EQ(assets.getPendingCount(), 0U);
    fixture.frames(1);
    EXPECT_EQ(loadedPaths, (std::vector<std::string>{"tiles/grass.tile"}));

    // A failure names the bytes by their name, and a type that streams reads the bytes instead of the file of the package with the same path.
    const std::string broken = "{";
    EXPECT_EQ(messageOf([&] { static_cast<void>(assets.decode<std::shared_ptr<const haylen::core::Json>>("json", "downloads/settings.json", std::vector<std::uint8_t>(broken.begin(), broken.end()))); }), "The asset \"downloads/settings.json\" is not valid JSON, since it ends before its last value is complete.");
    const std::string clip = "memory";
    const std::shared_ptr<haylen::graphics::VideoFile> video = assets.decode<std::shared_ptr<haylen::graphics::VideoFile>>("video", "clips/intro.mp4", std::vector<std::uint8_t>(clip.begin(), clip.end()));
    ASSERT_NE(video->getReader(), nullptr);
    std::array<std::uint8_t, 6> read{};
    EXPECT_EQ(video->getReader()->read(0, read), clip.size());
    EXPECT_EQ(std::string(read.begin(), read.end()), clip);
    EXPECT_EQ(assets.load<std::shared_ptr<haylen::graphics::VideoFile>>("video", "clips/intro.mp4")->getReader(), nullptr);
}

} // namespace haylen::lua::assets
