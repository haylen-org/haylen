#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class MediaViewTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A picture of 40 by 20 pixels, which fits a view of 200 by 200 units at 5 units for each pixel.
    MediaViewTest() : UiFixture({{"content/art/wide.png", test::TestFiles::toText(test::TestFiles::pngImage(40, 20, 0xFFFFFFFFU))}}) {}

    std::shared_ptr<Gui> mountView(const std::string& properties) {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "imageView", "id": "view", "image": "art/wide.png", "width": 200, "height": 200)" + properties + "}]}");
        for (int frame = 0; frame < 60 && inspect(getUi()).images.empty(); ++frame) {
            frames();
        }

        return gui;
    }

    [[nodiscard]] DrawList::Image getDrawn() {
        const std::vector<DrawList::Image> images = inspect(getUi()).images;
        EXPECT_EQ(images.size(), 1U);
        return images.empty() ? DrawList::Image{} : images.front();
    }
};

// The image fits the view, the wheel zooms in around the place under the pointer, a drag moves the zoomed image, and the view reports the pixel under the pointer.
TEST_F(MediaViewTest, ZoomsAroundThePointerDragsAndReportsThePixel) {
    auto gui = mountView("");
    const math::Rect2D view = getBounds(*gui, "view");
    EXPECT_EQ(getDrawn().area, math::Rect2D(view.x, view.y + 50.0F, 200.0F, 100.0F));
    EXPECT_TRUE(hasClip(getUi(), view));

    // Ten pixels from the left edge of the image stay under the pointer while the zoom doubles, so the image now spans 400 units from 50 units left of the view.
    wheel({view.x + 50.0F, view.getCenter().y}, 120.0F, 0.0F, true);
    frames(2);
    EXPECT_NEAR(findLastEvent("zoom").value.at("zoom").get<double>(), 2.0, 0.01);
    const math::Rect2D zoomed = getDrawn().area;
    EXPECT_NEAR(zoomed.x, view.x - 50.0F, 0.5F);
    EXPECT_NEAR(zoomed.y, view.y, 0.5F);
    EXPECT_NEAR(zoomed.width, 400.0F, 0.5F);

    drag(view.getCenter(), view.getCenter() + math::Vec2{30.0F, 0.0F});
    EXPECT_NEAR(getDrawn().area.x, view.x - 20.0F, 0.5F);

    pointer(platform::Event::Type::MouseMove, view.getCenter() + math::Vec2{1.0F, 1.0F});
    frames(2);
    const test::RecordedEvent& pixel = findLastEvent("pixel");
    EXPECT_EQ(pixel.value.at("x").get<int>(), 12);
    EXPECT_EQ(pixel.value.at("y").get<int>(), 10);
}

// The fit "cover" fills the view and keeps the image in the middle along the axis it spills over, and a channel tints the image to that channel alone.
TEST_F(MediaViewTest, CoversTheViewAndShowsOneChannel) {
    auto gui = mountView(R"(, "fit": "cover", "channel": "red")");
    const math::Rect2D view = getBounds(*gui, "view");
    const DrawList::Image drawn = getDrawn();
    EXPECT_EQ(drawn.area, math::Rect2D(view.x - 100.0F, view.y, 400.0F, 200.0F));
    EXPECT_EQ(drawn.tint.r, 1.0F);
    EXPECT_EQ(drawn.tint.g, 0.0F);
    EXPECT_EQ(drawn.tint.b, 0.0F);
}

} // namespace haylen::ui
