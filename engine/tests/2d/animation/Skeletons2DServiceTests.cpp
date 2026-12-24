#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "PuppetPlugin.h"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/Skeletons2DClient.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/assets/AssetClient.hpp"
#include "haylen/assets/AssetProvider.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/assets/TypeProvider.hpp"
#include "haylen/assets/TypesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::animation2d {

// Plugins of every language make skeletons and sprite atlases through `haylen.animation2d.Skeletons2D` and `haylen.animation2d.SpriteAtlases2D`, take those of the files of the app, and give them to the animators of the 2D nodes, such as the puppets of a plugin of C.
class Skeletons2DServiceTest : public ::testing::Test {
  protected:
    // An asset type whose files `.puppet` load as a skeleton of the engine, which its one asset makes from the atlas of the test.
    class PuppetType final : public assets::TypeProvider {
      public:
        class Puppet final : public assets::AssetProvider {
          public:
            Puppet(Skeletons2DClient skeletonsClient, HaylenHandle puppetAtlas) noexcept : skeletons(skeletonsClient), atlas(puppetAtlas) {}

            void listDependencies(HaylenSink) override {}
            void finalize() override {
                skeleton = skeletons.create(0, {.document = kPuppet, .atlas = atlas});
            }
            void reload(io::PackageReaderClient file, const assets::AssetClient::Request&) override {
                file.release();
            }
            [[nodiscard]] HaylenInstance getValue() noexcept override {
                return skeletons.getInstance(skeleton);
            }
            void release() noexcept override {
                skeletons.release(skeleton);
                ++releases;
            }

            std::uint32_t releases = 0;

          private:
            Skeletons2DClient skeletons;
            HaylenHandle atlas;
            HaylenHandle skeleton = 0;
        };

        PuppetType(Skeletons2DClient client, HaylenHandle atlas) noexcept : puppet(client, atlas) {}

        [[nodiscard]] assets::TypeClient::Description describe() noexcept override {
            return {.name = "stage.puppet", .value = "Skeleton2D"};
        }
        void listExtensions(HaylenSink extensions) noexcept override {
            const HaylenAssetsTypeExtension extension = assets::TypeClient::Extension::toC({.text = ".puppet"});
            extensions.write(extensions.user, &extension);
        }
        void listOptions(HaylenSink) noexcept override {}
        [[nodiscard]] assets::AssetClient decode(io::PackageReaderClient file, const assets::AssetClient::Request&) override {
            file.release();
            return puppet.getClient();
        }

        Puppet puppet;
    };

    static constexpr std::string_view kPuppet = R"({"bones": [{"name": "root"}, {"name": "head", "parent": "root"}]})";

    void SetUp() override {
        app.frames(1);
        puppetsObject = app.engine().findObject(core::Names::intern(TEST_PUPPETS_SERVICE));
        texture = textures.create(0, {.width = 16, .height = 16, .format = gpu::PixelFormat::Rgba8});
    }

    [[nodiscard]] const TestPuppetsTable& getPuppets() const {
        return *static_cast<const TestPuppetsTable*>(puppetsObject.table);
    }

    [[nodiscard]] static std::string makeImage() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
        return {image.begin(), image.end()};
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    // Returns the sentence of the failure of a call, or an empty text for one that worked.
    template <typename Call> [[nodiscard]] static std::string readFailure(Call&& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture app{{{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", makeImage()}, {"content/hero.skeleton", test::SkeletonFiles::kSkeleton}, {"content/bob.puppet", "Bob"}}, nullptr, {.appPlugins = {{.id = "c-puppets", .entry = &haylen_plugin_c_puppets}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D hero = tree->add({.name = "Hero"});
    Animator2D animator{hero.addComponent(app.engine().getService<Animation2DPlugin>().getAnimatorType(), {{"clip", "sway"}})};
    Skeletons2DClient skeletons = app.engine().getClient<Skeletons2DClient>();
    SpriteAtlases2DClient atlases = app.engine().getClient<SpriteAtlases2DClient>();
    graphics::TexturesClient textures = app.engine().getClient<graphics::TexturesClient>();
    HaylenHandle texture = 0;
    HaylenObject puppetsObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Skeletons2DServiceTest, ACharacterPlaysTheSkeletonThatAPluginMade) {
    ASSERT_EQ(getPuppets().build(puppetsObject.self, tree->getKey(), hero.getKey(), texture, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(30, 1.0 / 60.0);
    EXPECT_NEAR(animator.getPose()->getBonePose(0).rotation, std::numbers::pi_v<float> / 4.0F, 0.01F);

    // The animator holds the skeleton with its atlas, whose handles the plugin let go of.
    const SpriteAtlas2D& atlas = animator.getSkeleton()->getAtlas();
    EXPECT_EQ(atlas.getFrameNames(), (std::vector<std::string>{"body", "closed"}));
    EXPECT_EQ(atlas.getFrame("body").originalSize, math::Vec2(8.0F, 16.0F));
    ASSERT_NE(atlas.getFrame("body").findPoint("hand"), nullptr);
    EXPECT_EQ(atlas.getFrame("body").findPoint("hand")->position, math::Vec2(7.0F, 9.0F));
    EXPECT_NEAR(atlas.getAnimation("blink").getDuration(), 0.5, 1e-6);
    EXPECT_EQ(atlas.getAnimation("blink").loop, animation::Loop::Once);
}

// The character holds the asset that the plugin let go of, so the next load finds it and the asset unloads only once the character takes the skeleton off.
TEST_F(Skeletons2DServiceTest, ACharacterPlaysTheSkeletonOfAFileThatAPluginLoaded) {
    constexpr std::string_view path = "hero.skeleton";
    ASSERT_EQ(getPuppets().wear(puppetsObject.self, tree->getKey(), hero.getKey(), {path.data(), path.size()}, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(animator.getSkeleton(), app.engine().getAssets().load<std::shared_ptr<Skeleton2D>>("skeleton2d", path));
    EXPECT_TRUE(app.engine().getAssets().isLoaded("skeleton2d", path));

    app.engine().getClient<Animators2DClient>().setSkeleton(tree->getKey(), hero.getKey(), 0);
    EXPECT_EQ(animator.getSkeleton(), nullptr);
    EXPECT_FALSE(app.engine().getAssets().isLoaded("skeleton2d", path));
}

// The skeletons of a type of a plugin load as those of the engine, and the last holder of one lets the asset of the plugin go.
TEST_F(Skeletons2DServiceTest, ATypeOfAPluginLoadsAsASkeletonOfTheEngine) {
    const HaylenHandle atlas = atlases.create(0, {.texture = texture});
    PuppetType type(skeletons, atlas);
    const HaylenHandle added = app.engine().getClient<assets::TypesClient>().add(type.getClient(), test::Owners::make(app.engine()));
    {
        const auto bob = app.engine().getAssets().load<std::shared_ptr<Skeleton2D>>("skeleton2d", "bob.puppet");
        EXPECT_EQ(bob->getBones().size(), 2U);
        EXPECT_EQ(type.puppet.releases, 0U);
    }

    app.frames(1);
    EXPECT_EQ(type.puppet.releases, 1U);
    app.engine().getClient<assets::TypesClient>().remove(added);
}

TEST_F(Skeletons2DServiceTest, FailsInWordsForWhatItCannotMake) {
    HaylenAnimation2DSpriteAtlases2DFrame frame = SpriteAtlases2DClient::Frame::toC({.name = "body", .source = {0.0F, 0.0F, 32.0F, 8.0F}});
    EXPECT_EQ(readFailure([&] { static_cast<void>(atlases.create(0, {.texture = texture, .frames = {&frame, 1}})); }), "The frame \"body\" of the atlas must lie inside its image of 16 by 16 pixels, with an area.");

    frame.source.width = 8.0F;
    constexpr std::string_view missing = "tail";
    const HaylenString shown{missing.data(), missing.size()};
    const HaylenAnimation2DSpriteAtlases2DAnimation wag = SpriteAtlases2DClient::Animation::toC({.name = "wag", .frames = {&shown, 1}});
    EXPECT_EQ(readFailure([&] { static_cast<void>(atlases.create(0, {.texture = texture, .frames = {&frame, 1}, .animations = {&wag, 1}})); }), "The animation \"wag\" shows the frame \"tail\", which the atlas lacks.");

    const HaylenHandle atlas = atlases.create(0, {.texture = texture, .frames = {&frame, 1}});
    EXPECT_EQ(readFailure([&] { static_cast<void>(skeletons.create(0, {.document = R"({"bones": []})", .atlas = atlas})); }), "The skeleton \"Skeletons2D.create\" needs at least one bone.");
    EXPECT_EQ(readFailure([&] { static_cast<void>(skeletons.fromInstance(atlases.getInstance(atlas), 0)); }), "The object is no skeleton. Hand over an object of the registered type \"Skeleton2D\".");

    atlases.release(atlas);
    EXPECT_NE(readFailure([&] { static_cast<void>(skeletons.create(0, {.document = kPuppet, .atlas = atlas})); }).find("was released or its owner ended."), std::string::npos);
}

} // namespace haylen::animation2d
