#include <gtest/gtest.h>

#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/StudioFixture.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics {

class VectorFormatsServiceTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr const char* kDocument = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 6 4"><rect width="6" height="4" fill="#0000FF"/></svg>)";

    VectorFormatsServiceTest() : UiFixture(std::make_unique<test::StudioFixture>()) {}

    [[nodiscard]] VectorImage open(const char* document) {
        return getEngine().getService<VectorFormats>().open(test::TestFiles::bytes(document));
    }
};

TEST_F(VectorFormatsServiceTest, DrawsTheFilesOfAFormatOfAPluginInCWhichAlsoReadsSvgWhileItsOwnerLasts) {
    const math::Color red = math::Color::fromHex(0xFF0000FFU);
    const VectorImage badge = getEngine().getAssets().load<VectorImage>("vectorImage", "studio/logo.badge");
    EXPECT_EQ(badge.getSize(), math::Vec2(20.0F, 10.0F));
    EXPECT_EQ(badge.rasterize(2.0F).getPixel(39, 19), red);
    const std::vector<VectorImage::Area> areas = badge.getAreas();
    ASSERT_EQ(areas.size(), 1U);
    EXPECT_EQ(areas.front().color, red);

    const std::shared_ptr<ui::Gui> gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "badge", "image": "studio/logo.badge", "scale": 2}, {"kind": "image", "id": "logo", "image": "studio/logo.svg"}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "badge").width > 0.0F && getBounds(*gui, "logo").width > 0.0F; }));
    EXPECT_EQ(getBounds(*gui, "badge").getSize(), math::Vec2(40.0F, 20.0F));
    EXPECT_EQ(getBounds(*gui, "logo").getSize(), math::Vec2(20.0F, 10.0F));

    EXPECT_EQ(open(kDocument).getSize(), math::Vec2(20.0F, 10.0F));
    static_cast<test::StudioFixture&>(getFixture()).retire();
    EXPECT_EQ(open(kDocument).getSize(), math::Vec2(6.0F, 4.0F));
}

TEST_F(VectorFormatsServiceTest, RefusesAFileThatAFormatOfAPluginInCOpensWithoutItsPicture) {
    std::string refusal;
    try {
        static_cast<void>(getEngine().getAssets().load<VectorImage>("vectorImage", "studio/empty.badge"));
    } catch (const std::exception& failure) {
        refusal = failure.what();
    }

    EXPECT_NE(refusal.find("The call \"open\" of \"haylen.graphics.VectorFormat\" succeeded without the object that it has to return."), std::string::npos) << refusal;
}

} // namespace haylen::graphics
