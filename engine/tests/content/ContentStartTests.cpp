#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "content/ContentBuilder.hpp"
#include "content/UpdateTexts.hpp"
#include "core/EmbeddedFiles.hpp"
#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/localization/Catalog.hpp"
#include "support/ContentAppFixture.hpp"
#include "support/ShaderPackages.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

// An app whose `haylen.json` names content that the engine reads before the app starts: a folder of languages and the group manifest of its delivery rules, which a release may not hold on the device yet, as on a web page.
class ContentStartTest : public test::ContentAppFixture {
  protected:
    ContentStartTest() {
        onStart = [this](core::Engine& running) { greeting = running.getService<localization::Catalog>().getText("menu.play"); };
    }

    // Builds and publishes the game again with the languages and the sections of `haylen.json` that read them.
    void rebuild(const std::string& sections) {
        game["haylen.json"] = test::TestFiles::bytes(R"({"name": "Start", "identifier": "com.haylen.app.tests", )" + sections + "}");
        game.emplace("content/locale/en.json", test::TestFiles::bytes(R"({"menu": {"play": "Play"}})"));
        game.emplace("content/locale/pt-BR.json", test::TestFiles::bytes(R"({"menu": {"play": "Jogar"}})"));
        game.emplace("content/groups.json", test::TestFiles::bytes(R"({"groups": {"forest": ["levels/"]}})"));
        release.build(io::MemoryPackage("source", game));
        publish(game);
    }

    [[nodiscard]] std::string getServer() const {
        return R"("updates": {"baseUrl": ")" + server.getUrl() + R"(", "enabled": false})";
    }

    // The target of the packages that the app draws with, one that the shaders of 2D that this build embeds hold for every program that the device of the tests asks for: desktop GLSL, else Metal, as on Apple platforms, else Direct3D 12, as in a build for Windows alone.
    [[nodiscard]] static std::uint8_t findDrawnTarget() {
        const std::span<const std::uint8_t> embedded = core::EmbeddedFiles::getSpriteShader();
        const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::read({embedded.begin(), embedded.end()});
        const std::vector<std::uint8_t>& targets = package->getTargets();
        for (const std::uint8_t target : {test::ShaderPackages::kGlsl430, test::ShaderPackages::kMetalMacos}) {
            if (std::ranges::find(targets, target) != targets.end()) {
                return target;
            }
        }

        return graphics::ShaderResource::findTarget(gpu::Language::Dxil).value();
    }

    // The target that the packages draw with, and the other one that they hold, which nobody asks for.
    const std::uint8_t drawn = findDrawnTarget();
    const std::uint8_t other = drawn == test::ShaderPackages::kGlsl430 ? test::ShaderPackages::kMetalMacos : test::ShaderPackages::kGlsl430;

    // What the app reads in its languages as it starts.
    std::string greeting;
};

TEST_F(ContentStartTest, LoadsTheLanguagesOfAppJsonOnceTheyDownload) {
    rebuild(R"("localization": {"folder": "locale", "fallback": "en"}, "content": {)" + getServer() + "}");
    run(shipWithoutContent());

    EXPECT_FALSE(hasStarted());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    EXPECT_EQ(greeting, "Play") << "The app reads the languages as it starts, so they loaded before.";
    EXPECT_TRUE(engine->getContent().isLocal("locale/pt-BR.json"));
}

TEST_F(ContentStartTest, BringsTheLanguagesThatARuleDeliversLaterBeforeTheAppStarts) {
    rebuild(R"("localization": {"folder": "locale", "fallback": "en"}, "content": {)" + getServer() + R"(, "delivery": [{"match": "locale/**", "mode": "onDemand"}]})");
    run(ship());

    EXPECT_FALSE(engine->getContent().isLocal("locale/en.json"));
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    EXPECT_EQ(greeting, "Play");
    EXPECT_TRUE(engine->getContent().isLocal("locale/en.json"));
}

TEST_F(ContentStartTest, ShowsWhyTheLanguagesCannotDownloadAndTriesAgain) {
    rebuild(R"("localization": {"folder": "locale", "fallback": "en"}, "content": {)" + getServer() + R"(, "delivery": [{"match": "locale/**", "mode": "onDemand"}]})");
    setPacksStatus(503);
    run(ship());

    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == ContentManager::Status::Failed; }));
    EXPECT_FALSE(hasStarted());
    EXPECT_TRUE(engine->getContent().isHoldingStart()) << "The update screen shows the failure and offers to try again.";

    setPacksStatus(0);
    engine->getContent().retry();
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_EQ(greeting, "Play");
}

// The Portuguese texts ship with the app and the English ones download, so the person reads why the download failed in the language of the system.
TEST_F(ContentStartTest, TellsWhatHappensInTheLanguageOfTheAppWhileItsOtherLanguagesDownload) {
    game["content/locale/pt-BR.json"] = test::TestFiles::bytes(R"({"menu": {"play": "Jogar"}, "haylen": {"content": {"downloadFailed": "Não foi possível baixar o conteúdo."}}})");
    rebuild(R"("localization": {"folder": "locale", "fallback": "en"}, "content": {)" + getServer() + R"(, "delivery": [{"match": "locale/en.json", "mode": "onDemand"}]})");
    setPacksStatus(503);
    run(ship());
    app->device().setLanguages(std::vector<std::string>{"pt-PT"});

    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == ContentManager::Status::Failed; }));
    EXPECT_FALSE(hasStarted());
    const UpdateTexts texts(*engine);
    EXPECT_EQ(texts.getStatus(engine->getContent()), "Não foi possível baixar o conteúdo.");
    EXPECT_EQ(texts.get(UpdateTexts::Id::TryAgain), "Try again") << "A text that no language of the app holds reads in English.";

    setPacksStatus(0);
    engine->getContent().retry();
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    EXPECT_EQ(greeting, "Jogar");
}

TEST_F(ContentStartTest, ExpandsTheGroupsOfItsRulesOnceTheGroupManifestDownloads) {
    rebuild(R"("content": {)" + getServer() + R"(, "groups": "groups.json", "delivery": [{"group": "forest", "mode": "onDemand"}]})");
    run(shipWithoutContent());

    EXPECT_FALSE(hasStarted());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    EXPECT_TRUE(engine->getContent().isLocal("data/config.json"));
    EXPECT_FALSE(engine->getContent().isLocal("levels/forest.json")) << "The group delivers the level on demand, so the start never downloaded it.";
}

// A page brings the shaders in the language of its graphics API alone, exactly the bytes that the bar of its loading page counts: those that the app starts with before it starts, and those of the engine that it draws with later once it asks for them.
TEST_F(ContentStartTest, BringsTheShadersOfTheLanguageOfItsDevice) {
    constexpr std::size_t kStages = 32;
    game["content/shaders/sea.shader"] = test::ShaderPackages::write(test::ShaderPackages::withStages(kStages, drawn));
    game["haylen-shaders/first.shader"] = test::ShaderPackages::write(test::ShaderPackages::withStages(kStages + 1, drawn));
    game["haylen-shaders/later.shader"] = test::ShaderPackages::write(test::ShaderPackages::withStages(kStages + 2, drawn));
    release.build(io::MemoryPackage("source", game), ContentBuilder::kDefaultShardTarget, {"haylen-shaders/first.shader"});
    const std::filesystem::path page = shipped.getPath() / "page";
    const tools::content::ReleaseStager::Start start = shipToPage(page);
    language = graphics::ShaderResource::getLanguage(drawn);
    run(page);

    std::uint64_t announced = 0;
    // clang-format off
    ASSERT_TRUE(frameUntil([this, &announced] {
        announced = std::max(announced, engine->getContent().getProgress().totalBytes);
        return hasStarted();
    })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    // clang-format on
    ASSERT_TRUE(start.languages.contains(language));
    EXPECT_GT(start.languages.at(language), std::uint64_t{kStages * 4096});
    EXPECT_EQ(announced, start.bytes + start.languages.at(language));
    EXPECT_TRUE(engine->getContent().isLocal("shaders/sea.shader"));

    const std::shared_ptr<const graphics::ShaderPackage> later = graphics::ShaderPackage::open(engine->getPackage().openReader("haylen-shaders/later.shader"));
    const std::optional<std::uint8_t> target = graphics::ShaderResource::findTarget(language);
    EXPECT_TRUE(later->isWaiting(target));
    ASSERT_TRUE(frameUntil([&later, &target] { return !later->isWaiting(target); }));
    EXPECT_NO_THROW(later->checkCode(target));
    EXPECT_FALSE(later->getSource(later->getSources().size() - 1).code.empty());
    EXPECT_TRUE(later->isWaiting(other)) << "Nobody asked for the code of another language.";
}

// The shader that the app needs is there before it starts and loads at once, one that a rule delivers later loads at once as soon as it is on the device, and a load in the background brings its shader first, while none of them reads or downloads the code of a language that the device does not run.
TEST_F(ContentStartTest, LoadsTheShadersOfTheAppWithTheCodeOfItsDeviceAlone) {
    for (const std::string path : {"shaders/sea.shader", "levels/storm.shader", "levels/snow.shader"}) {
        game["content/" + path] = test::ShaderPackages::write(test::ShaderPackages::withStages(2 + path.size(), drawn));
    }

    release.build(io::MemoryPackage("source", game));
    const std::filesystem::path page = shipped.getPath() / "page";
    static_cast<void>(shipToPage(page));
    language = graphics::ShaderResource::getLanguage(drawn);
    std::vector<graphics::Shader> shaders;
    onStart = [&shaders](core::Engine& running) { shaders.push_back(running.getAssets().load<graphics::Shader>("shader", "shaders/sea.shader")); };
    run(page);
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");
    ASSERT_EQ(shaders.size(), 1U) << (engine->getError() != nullptr ? engine->getError()->getMessage() : "");

    EXPECT_FALSE(engine->getContent().isLocal("levels/storm.shader"));
    bool brought = false;
    engine->getContent().prefetch({"levels/storm.shader"}, {}, [&brought](const core::Result<void, Error>& result) { brought = result.isOk(); });
    ASSERT_TRUE(frameUntil([&brought] { return brought; }));
    EXPECT_TRUE(engine->getContent().isLocal("levels/storm.shader"));
    shaders.push_back(engine->getAssets().load<graphics::Shader>("shader", "levels/storm.shader"));

    const assets::Handle<graphics::Shader> snow = engine->getAssets().loadAsync<graphics::Shader>("shader", "levels/snow.shader");
    ASSERT_TRUE(frameUntil([&snow] { return snow.getState() != assets::LoadState::Loading; }));
    ASSERT_EQ(snow.getError(), nullptr) << snow.getError()->what();
    shaders.push_back(snow.get());

    for (const graphics::Shader& shader : shaders) {
        EXPECT_NO_THROW(shader.checkCode(engine->getGraphics())) << shader.getName();
    }

    for (const std::string_view path : {"content/shaders/sea.shader", "content/levels/storm.shader", "content/levels/snow.shader"}) {
        EXPECT_TRUE(package->isLocal(path, language)) << path;
        EXPECT_FALSE(package->isLocal(path, graphics::ShaderResource::getLanguage(other))) << path;
    }
}

} // namespace haylen::content
