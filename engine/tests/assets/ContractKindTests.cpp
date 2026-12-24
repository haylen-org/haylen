#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "TilesPlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/assets/AssetProvider.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/TypeProvider.hpp"
#include "haylen/assets/TypesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/Owners.hpp"

namespace haylen::assets {

// The asset types of plugins hand out the objects of the engine, such as the tiles of a plugin of C, whose loads are textures that everything takes as it takes those of an image file.
class ContractKindTest : public ::testing::Test {
  protected:
    // An asset type of C++ whose value names what a test gives, which only the checks of the registry read.
    class ValuedType final : public TypeProvider {
      public:
        ValuedType(std::string_view typeValue, bool typeReloads) noexcept : value(typeValue), reloads(typeReloads) {}

        [[nodiscard]] TypeClient::Description describe() noexcept override {
            return {.name = "c-tiles.other", .reloads = reloads, .value = value};
        }
        void listExtensions(HaylenSink) noexcept override {}
        void listOptions(HaylenSink) noexcept override {}
        [[nodiscard]] AssetClient decode(io::PackageReaderClient file, const AssetClient::Request&) override {
            file.release();
            throw core::ContractError(HAYLEN_RESULT_FAILED, "The type of the test decodes nothing.");
        }

      private:
        std::string_view value;
        bool reloads;
    };

    // An object that its loads share by a pointer, as the engine shares a font, with the points that its file gives.
    struct Score final : std::enable_shared_from_this<Score> {
        std::uint64_t points = 0;

        static void describe(core::TypeBuilder<Score>& type) {
            type.name("Score");
        }
    };

    // The asset of a plugin that holds a score of the engine until the last holder of the score lets go.
    class ScoreAsset final : public AssetProvider {
      public:
        ScoreAsset(std::uint32_t type, std::uint64_t points) : valueType(type) {
            score->points = points;
        }

        void listDependencies(HaylenSink) noexcept override {}
        void finalize() noexcept override {}
        void reload(io::PackageReaderClient file, const AssetClient::Request&) noexcept override {
            file.release();
        }
        [[nodiscard]] HaylenInstance getValue() noexcept override {
            return {.type = valueType, .pointer = score.get()};
        }
        void release() noexcept override {
            delete this;
        }

      private:
        std::uint32_t valueType;
        std::shared_ptr<Score> score = std::make_shared<Score>();
    };

    // An asset type of a plugin that makes a score of every file ".goals", a point for each of its bytes.
    class ScoreType final : public TypeProvider {
      public:
        explicit ScoreType(std::uint32_t type) noexcept : valueType(type) {}

        [[nodiscard]] TypeClient::Description describe() noexcept override {
            return {.name = "c-tiles.goals", .value = "Score"};
        }
        void listExtensions(HaylenSink extensions) noexcept override {
            const HaylenAssetsTypeExtension extension = TypeClient::Extension::toC({.text = ".goals"});
            extensions.write(extensions.user, &extension);
        }
        void listOptions(HaylenSink) noexcept override {}
        [[nodiscard]] AssetClient decode(io::PackageReaderClient file, const AssetClient::Request&) override {
            const std::uint64_t points = file.getSize();
            file.release();
            return (new ScoreAsset(valueType, points))->getClient();
        }

      private:
        std::uint32_t valueType;
    };

    // Adds the type "score" of the engine, which shares its values with the types of plugins.
    void addScores() {
        const core::Lifetime owner = lifetime.getLifetime();
        fixture.engine().getTypes().add<Score>();
        // clang-format off
        getAssets().addType<std::shared_ptr<Score>, std::shared_ptr<Score>, Score>({
            .name = "score",
            .normalize = [](const core::Json&) { return core::Json::object(); },
            .decode = [](Manager::Request&) { return std::make_shared<Score>(); },
            .finalize = [](std::shared_ptr<Score> score, const Manager::Request&) { return score; },
        }, owner);
        getAssets().addKind<std::shared_ptr<Score>, Score>("score", fixture.engine().getTypes(), [](Score& score, const Manager::Request&) {
            return score.shared_from_this();
        }, [](const std::shared_ptr<Score>& live, const std::shared_ptr<Score>& made, const Manager::Request&) {
            live->points = made->points;
        });
        // clang-format on
    }

    void SetUp() override {
        fixture.frames(1);
        tilesObject = fixture.engine().findObject(core::Names::intern(TEST_TILES_SERVICE));
    }

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] const TestTilesTable& getTiles() const {
        return *static_cast<const TestTilesTable*>(tilesObject.table);
    }

    [[nodiscard]] std::uint32_t getReleases() const {
        return getTiles().getReleases(tilesObject.self);
    }

    [[nodiscard]] Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    static void ignore(void*, HaylenString, HaylenString) {}

    test::EngineFixture fixture{{{"content/art/floor.tile", "3 2"}, {"content/art/wall.png", "5 4"}, {"content/cup/final.goals", "|||"}}, nullptr, {.appPlugins = {{.id = "c-tiles", .entry = &haylen_plugin_c_tiles}}}};
    core::LifetimeSource lifetime;
    HaylenObject tilesObject{};
    HaylenError ignored{.user = nullptr, .write = &ignore};
};

// A load that names the type of the engine loads the file through the type of the plugin, with the options of a texture, a changed file gives the live texture its contents, and the asset of the plugin goes with the last holder of its texture.
TEST_F(ContractKindTest, ATypeOfAPluginLoadsAsATextureOfTheEngine) {
    {
        const auto floor = getAssets().load<graphics::Texture>("texture", "art/floor.tile", {{"filter", "linear"}});
        EXPECT_EQ(floor.getWidth(), 3);
        EXPECT_EQ(getAssets().load<graphics::Texture>("c-tiles.tile", "art/floor.tile", {{"filter", "linear"}}).getResource(), floor.getResource());
        EXPECT_THROW(static_cast<void>(getAssets().load<graphics::Texture>("texture", "art/floor.tile", {{"filter", "round"}})), LoadError);

        fixture.package().setFile("content/art/floor.tile", bytes("7 6"));
        EXPECT_EQ(getAssets().reload("art/floor.tile"), (Manager::Reload{.inPlace = 1}));
        EXPECT_EQ(floor.getWidth(), 7);
        EXPECT_EQ(floor.getHeight(), 6);
        EXPECT_EQ(getReleases(), 1U);
    }

    EXPECT_EQ(getReleases(), 2U);
}

// A type whose loads hand out a shared pointer takes the object that a plugin made, and a changed file gives the live object its contents through the function that the type named.
TEST_F(ContractKindTest, AnObjectBehindASharedPointerComesFromAPluginAndReloads) {
    addScores();
    ScoreType goals(fixture.engine().getTypes().get<Score>().getId());
    const auto types = fixture.engine().getClient<TypesClient>();
    const HaylenHandle added = types.add(goals.getClient(), test::Owners::make(fixture.engine()));
    const auto score = getAssets().load<std::shared_ptr<Score>>("score", "cup/final.goals");
    EXPECT_EQ(score->points, 3U);

    fixture.package().setFile("content/cup/final.goals", bytes("|||||"));
    EXPECT_EQ(getAssets().reload("cup/final.goals"), (Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(score->points, 5U);
    types.remove(added);
}

// The file of the plugin decodes again on the GPU device that replaces a lost one.
TEST_F(ContractKindTest, ATextureOfAPluginComesBackAfterALostDevice) {
    const auto floor = getAssets().load<graphics::Texture>("texture", "art/floor.tile");
    dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu()).lose();
    EXPECT_TRUE(fixture.frameUntil([&] { return getReleases() == 1; }));
    EXPECT_NE(floor.getResource()->getImage().id, 0U);
    EXPECT_FALSE(floor.getResource()->isEmptied());
}

// The log tells of a texture that a lost device left empty because the type that would decode its file again left.
TEST_F(ContractKindTest, ALostDeviceTellsOfATextureWhoseTypeLeft) {
    const auto floor = getAssets().load<graphics::Texture>("c-tiles.tile", "art/floor.tile");
    getTiles().retire(tilesObject.self);
    bool told = false;
    // clang-format off
    const test::LogListener log([&told](core::Log::Level, std::string_view message) {
        told = told || message.find("its asset type \"c-tiles.tile\" left with its plugin") != std::string_view::npos;
    });
    // clang-format on
    dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu()).lose();
    EXPECT_TRUE(fixture.frameUntil([&told] { return told; }));
}

// A plugin puts its own type in the place of a type of the engine whose value it hands out, until its owner ends.
TEST_F(ContractKindTest, AReplacementLoadsTheFilesOfATypeOfTheEngine) {
    EXPECT_THROW(static_cast<void>(getAssets().load<graphics::Texture>("texture", "art/wall.png")), LoadError);
    ASSERT_EQ(getTiles().replaceTextures(tilesObject.self, &ignored), HAYLEN_RESULT_OK);
    EXPECT_EQ(getAssets().load<graphics::Texture>("texture", "art/wall.png").getWidth(), 5);

    getTiles().retire(tilesObject.self);
    EXPECT_THROW(static_cast<void>(getAssets().load<graphics::Texture>("texture", "art/wall.png")), LoadError);
}

// A plugin that holds a texture asset reads it as the object that the textures of the contract take.
TEST_F(ContractKindTest, AssetsHandOutTheValueOfATypeOfTheEngine) {
    const auto service = fixture.engine().getClient<AssetsClient>();
    const auto textures = fixture.engine().getClient<graphics::TexturesClient>();
    const HaylenHandle asset = service.load("texture", "art/floor.tile", core::Variant(), 0);
    const HaylenHandle texture = textures.fromInstance(service.getValue(asset), 0);
    EXPECT_EQ(textures.describe(texture).width, 3U);
    textures.release(texture);
    service.release(asset);
}

TEST_F(ContractKindTest, RefusesAValueThatNoTypeOfTheEngineSharesAndATypeThatReloadsIt) {
    const auto types = fixture.engine().getClient<TypesClient>();
    ValuedType unknown("Picture", false);
    ValuedType reloading("Texture", true);
    EXPECT_THROW(types.add(unknown.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(types.add(reloading.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
}

} // namespace haylen::assets
