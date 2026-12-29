#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/AssetIds.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::assets {

// Assets load by the ids of the index of the package wherever a path of an asset goes, and saved files keep the id of an asset that has one.
class AssetIdsTest : public ::testing::Test {
  protected:
    AssetIdsTest() : fixture({{"content/units/tank.txt", "Tank"}, {"content/units/jeep.txt", "Jeep"}, {"haylen-asset-ids.json", R"({"ids": {"tank": "units/tank.txt", "units.jeep_2": "units/jeep.txt"}})"}}) {}

    // Returns the message that an index raises as it is read, or an empty text when it reads.
    [[nodiscard]] static std::string readMessage(const std::string& index) {
        const io::MemoryPackage package("ids", {{"haylen-asset-ids.json", std::vector<std::uint8_t>(index.begin(), index.end())}});
        AssetIds ids;
        try {
            ids.read(package);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    [[nodiscard]] Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    test::EngineFixture fixture;
};

TEST_F(AssetIdsTest, ReadsAssetsByTheirIdsWhereverAPathGoes) {
    EXPECT_EQ(getAssets().getIds().size(), 2U);
    EXPECT_EQ(getAssets().locate("id:tank"), "units/tank.txt");
    EXPECT_EQ(getAssets().locate("units/tank.txt"), "units/tank.txt");
    EXPECT_EQ(getAssets().text("id:tank"), "Tank");
    EXPECT_EQ(getAssets().text("id:units.jeep_2"), "Jeep");
    EXPECT_EQ(getAssets().getFileSize("id:tank"), 4U);
    EXPECT_TRUE(getAssets().exists("id:tank"));
    EXPECT_FALSE(getAssets().exists("id:truck"));

    try {
        static_cast<void>(getAssets().text("id:truck"));
        FAIL() << "An id that no asset has was read.";
    } catch (const LoadError& error) {
        EXPECT_EQ(error.getProblem(), LoadError::Problem::NotFound);
        EXPECT_STREQ(error.what(), "No asset of the app has the id \"truck\". Give the asset that id in a file \"<asset>.id\" beside it, and run the app with \"haylen app run\".");
    }
}

TEST_F(AssetIdsTest, RefersToAnAssetByItsIdWhenItHasOne) {
    const AssetIds& ids = getAssets().getIds();
    EXPECT_EQ(ids.refer("units/tank.txt"), "id:tank");
    EXPECT_EQ(ids.refer("units/jeep.txt"), "id:units.jeep_2");
    EXPECT_EQ(ids.refer("units/other.txt"), "units/other.txt");
    EXPECT_EQ(ids.refer("id:tank"), "id:tank");
    EXPECT_EQ(ids.findId("units/jeep.txt"), std::optional<std::string_view>("units.jeep_2"));
    EXPECT_EQ(ids.findPath("tank"), std::optional<std::string_view>("units/tank.txt"));
    EXPECT_FALSE(ids.findPath("truck").has_value());
}

TEST_F(AssetIdsTest, RefusesAnIndexThatNamesNoValidId) {
    EXPECT_EQ(readMessage(R"({"ids": {"tank": "units/tank.txt"}})"), "");
    EXPECT_EQ(readMessage(R"({"ids": {"-tank": "units/tank.txt"}})"), "The file \"haylen-asset-ids.json\" holds the id \"-tank\", which is not an id of an asset. Run the app with \"haylen app run\", which writes the file again.");
    EXPECT_NE(readMessage(R"({"ids": {"tank": "units/tank.txt"}, "paths": {}})").find("unknown key \"paths\""), std::string::npos);
    EXPECT_TRUE(AssetIds::isValid(std::string(AssetIds::kMaxLength, 'a')));
    EXPECT_FALSE(AssetIds::isValid(std::string(AssetIds::kMaxLength + 1, 'a')));
    EXPECT_FALSE(AssetIds::isValid("tank tread"));
}

} // namespace haylen::assets
