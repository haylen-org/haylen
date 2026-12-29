#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "model/IconDrawer.hpp"
#include "model/ModelTool.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tools::model {

class IconDrawerTest : public ::testing::Test {
  protected:
    static constexpr int kSide = IconDrawer::kSmallestSource;

    std::filesystem::path writeIcon(const std::string& name, const graphics::Image& image) const {
        test::TestFiles::write(folder.getPath() / name, image.encodePng());
        return folder.getPath() / name;
    }

    // A document of a red disc in the middle of a transparent square.
    std::filesystem::path writeDisc() const {
        test::TestFiles::write(folder.getPath() / "disc.svg", std::string_view(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><circle cx="32" cy="32" r="16" fill="#FF0000"/></svg>)"));
        return folder.getPath() / "disc.svg";
    }

    static int getAlpha(const graphics::Image& image, int x, int y) {
        return static_cast<int>(image.getPixels()[(static_cast<std::size_t>(y) * static_cast<std::size_t>(image.getWidth()) + static_cast<std::size_t>(x)) * 4 + 3]);
    }

    static std::string getHex(const graphics::Image& image, int x, int y) {
        return image.getPixel(x, y).toHex();
    }

    test::TemporaryDirectory folder;
};

// The rows of black and white are too thin for the small icon, whose gray holds the light of both, which is brighter than the middle of their numbers.
TEST_F(IconDrawerTest, ASmallIconAveragesTheLightOfALargeOne) {
    graphics::Image stripes(kSide, kSide, math::Color::black());
    for (int y = 0; y < kSide; y += 2) {
        stripes.fill({0, y, kSide, 1}, math::Color::white());
    }

    const IconDrawer::Request request{.color = {}, .cover = {}, .icon = writeIcon("stripes.png", stripes), .options = {.width = 32, .height = 32}};
    const graphics::Image icon = IconDrawer::draw(request);

    ASSERT_EQ(icon.getWidth(), 32);
    EXPECT_NEAR(icon.getPixels()[(16 * 32 + 16) * 4], 188, 1);
    EXPECT_TRUE(icon.isOpaque());
}

TEST_F(IconDrawerTest, TheIconKeepsItsMarginAndRoundsItsCorners) {
    const std::filesystem::path picture = writeIcon("green.png", graphics::Image(kSide, kSide, math::Color{0.0F, 1.0F, 0.0F, 1.0F}));
    const graphics::Image icon = IconDrawer::draw({.color = {}, .cover = {}, .icon = picture, .options = {.width = 100, .height = 100, .share = 0.8, .corner = 0.25}});

    EXPECT_EQ(getAlpha(icon, 5, 50), 0);
    EXPECT_EQ(getAlpha(icon, 11, 11), 0);
    EXPECT_EQ(getAlpha(icon, 11, 50), 255);
    EXPECT_EQ(getAlpha(icon, 50, 88), 255);
    EXPECT_EQ(getHex(icon, 50, 50), "#FF00FF00");
}

TEST_F(IconDrawerTest, AWidePictureCarriesTheIconWholeOverItsColor) {
    const graphics::Image shelf = IconDrawer::draw({.color = math::Color::parse("#07112F"), .cover = {}, .icon = writeDisc(), .options = {.width = 200, .height = 100, .share = 0.5}});

    EXPECT_TRUE(shelf.isOpaque());
    EXPECT_EQ(getHex(shelf, 2, 2), "#FF07112F");
    EXPECT_EQ(getHex(shelf, 100, 50), "#FFFF0000");
    // The disc takes half of its document, which takes half of the height.
    EXPECT_EQ(getHex(shelf, 100 + 16, 50), "#FF07112F");
}

TEST_F(IconDrawerTest, ASilhouetteKeepsTheShapeInWhite) {
    const graphics::Image shape = IconDrawer::draw({.color = {}, .cover = {}, .icon = writeDisc(), .options = {.width = 64, .height = 64, .silhouette = true}});

    EXPECT_EQ(getHex(shape, 32, 32), "#FFFFFFFF");
    EXPECT_EQ(getAlpha(shape, 4, 4), 0);
}

TEST_F(IconDrawerTest, AnIconThatIsNoLargeSquareNamesItsFileAndItsSize) {
    writeIcon("wide.png", graphics::Image(kSide, 300, math::Color::white()));
    writeIcon("small.png", graphics::Image(64, 64, math::Color::white()));
    test::TestFiles::write(folder.getPath() / "wide.svg", std::string_view(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 20 10"><rect width="20" height="10"/></svg>)"));

    const std::array refused{std::pair{"wide.png", "is 1024 by 300 pixels"}, std::pair{"small.png", "is 64 by 64 pixels"}, std::pair{"wide.svg", "is 20 by 10 units"}, std::pair{"none.png", "could not be read"}};
    for (const auto& [name, reason] : refused) {
        std::ostringstream output;
        std::ostringstream errors;
        const std::vector<std::string> arguments{"icon", "--icon", (folder.getPath() / name).generic_string(), "--output", (folder.getPath() / "out.png").generic_string()};
        EXPECT_NE(ModelTool(output, errors).run(arguments), 0);
        EXPECT_NE(errors.str().find(std::string(name) + "\" " + reason), std::string::npos) << errors.str();
        EXPECT_FALSE(std::filesystem::exists(folder.getPath() / "out.png"));
    }
}

} // namespace haylen::tools::model
