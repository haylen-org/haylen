#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/Source.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/FakeAssetSource.hpp"
#include "support/LogListener.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ImageLibraryTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr std::string_view kBadge = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 12"><rect width="24" height="12" rx="6" fill="#FF3366"/><circle cx="6" cy="6" r="4" fill="currentColor"/></svg>)";
    static constexpr std::string_view kSquare = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#3366FF"/></svg>)";

    ImageLibraryTest() : UiFixture({{"content/icons/badge.svg", std::string(kBadge)}, {"content/icons/square.svg", std::string(kSquare)}, {"content/icons/broken.svg", "not a picture"}, {"plugins/ocean-kit/plugin.json", "{}"}, {"plugins/ocean-kit/content/icons/buoy.svg", std::string(kBadge)}}) {}

    [[nodiscard]] Context& getContext() {
        return getUi().getContext();
    }

    // The pixels a picture drawn over a size in UI units covers on the screen.
    [[nodiscard]] math::Vec2 toPixels(math::Vec2 size) {
        return size * getUi().getBackend().getDensity();
    }

    // Returns the box the pictures of a tint the GUIs drew in the last frame cover, in UI units.
    [[nodiscard]] math::Rect2D findColorBox(math::Color color) {
        const std::uint32_t packed = color.toRgba8();
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        math::Vec2 minimum{1e9F, 1e9F};
        math::Vec2 maximum{-1e9F, -1e9F};
        for (const graphics2d::DrawList2D::Image& image : drawn.images) {
            if (image.tint.toRgba8() == packed) {
                minimum = math::Vec2::min(minimum, image.area.getMin());
                maximum = math::Vec2::max(maximum, image.area.getMax());
            }
        }

        return math::Rect2D::fromMinMax(minimum, maximum);
    }

    // Tells whether a list paints rounded corners of the radius, as a rounded shape or a rounded clip.
    [[nodiscard]] static bool roundsCorners(const DrawList& list, float radius) {
        // clang-format off
        return std::ranges::any_of(list.getDraws().getCommands(), [radius](const graphics2d::DrawList2D::Command& command) {
            const auto* const clip = std::get_if<graphics2d::DrawList2D::PushClip>(&command);
            const auto* const shape = std::get_if<graphics2d::DrawList2D::Shape>(&command);
            return (clip != nullptr && clip->radius == radius) || (shape != nullptr && shape->shape.radii[0] == radius);
        });
        // clang-format on
    }
};

TEST_F(ImageLibraryTest, ShowsThePicturesOfTheContentOfAPlugin) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "buoy", "image": "@ocean-kit/icons/buoy.svg"}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "buoy").width > 0.0F || getEngine().getError() != nullptr; }));
    EXPECT_EQ(getBounds(*gui, "buoy").getSize(), math::Vec2(24.0F, 12.0F));
}

// A frame that leaves the place of a picture empty while it loads is not complete, and the first complete frame shows the picture.
TEST_F(ImageLibraryTest, CompletesTheFrameOnceEveryPictureItShowsArrived) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "square", "image": "icons/square.svg", "width": 64, "height": 64}]})");
    frames(1);
    EXPECT_FALSE(getEngine().isFrameComplete());
    ASSERT_TRUE(getFixture().frameUntil([&] { return getEngine().isFrameComplete(); }));
    EXPECT_TRUE(getContext().getImage("icons/square.svg", {64.0F, 64.0F}).isValid());
}

TEST_F(ImageLibraryTest, RastersSvgDocumentsForThePixelsTheyCover) {
    const auto raster = [&](math::Vec2 size) { return getContext().getImage("icons/badge.svg", size); };
    ASSERT_TRUE(getFixture().frameUntil([&] { return raster({96.0F, 48.0F}).isValid(); }));

    // A raster covers the pixels of the draw and is at most a quarter of an octave larger.
    const math::Vec2 pixels = toPixels({96.0F, 48.0F});
    const math::Vec2 size = raster({96.0F, 48.0F}).getSize();
    EXPECT_GE(size.x, std::floor(pixels.x));
    EXPECT_LE(size.x, std::ceil(pixels.x * std::exp2(0.25F)) + 1.0F);
    EXPECT_NEAR(size.x / size.y, 2.0F, 0.1F);
    EXPECT_EQ(raster({96.0F, 48.0F}).getOptions().filter, graphics::Texture::Filter::Linear);

    // A larger draw rasters again, and the raster it has stands in until the new one arrives.
    const graphics::Texture small = raster({96.0F, 48.0F});
    EXPECT_EQ(raster({960.0F, 480.0F}), small);
    ASSERT_TRUE(getFixture().frameUntil([&] { return raster({960.0F, 480.0F}) != small; }));
    EXPECT_GE(raster({960.0F, 480.0F}).getSize().x, std::floor(toPixels({960.0F, 480.0F}).x));
    EXPECT_EQ(raster({96.0F, 48.0F}), small);
}

// A transform that scales a picture rasterizes it for the pixels it covers once scaled, so it stays sharp while it grows.
TEST_F(ImageLibraryTest, RastersPicturesForTheScaleOfTheirTransforms) {
    // clang-format off
    const auto scaled = [&] {
        getContext().pushReshape({.scale = {3.0F, 3.0F}}, {});
        const graphics::Texture texture = getContext().getImage("icons/badge.svg", {96.0F, 48.0F});
        getContext().popReshape();
        return texture;
    };
    // clang-format on
    ASSERT_TRUE(getFixture().frameUntil([&] { return scaled().getSize().x >= std::floor(toPixels({288.0F, 144.0F}).x); }));
}

TEST_F(ImageLibraryTest, DrawsSvgPicturesInEveryComponentThatShowsOne) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "icon", "image": "icons/badge.svg", "size": 48, "color": "accent"},
        {"kind": "button", "id": "cart", "text": "Cart", "icon": "icons/badge.svg", "variant": "toolbar"},
        {"kind": "avatar", "image": "icons/square.svg", "size": 64},
        {"kind": "emptyState", "image": "icons/square.svg", "title": "Nothing"},
        {"kind": "list", "items": [{"id": "one", "text": "One", "image": "icons/badge.svg"}]},
        {"kind": "slotGrid", "slots": [{"id": "slot", "image": "icons/square.svg"}]}
    ]})");
    // clang-format on
    frames(30);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_GT(getBounds(*gui, "cart").width, 0.0F);
}

TEST_F(ImageLibraryTest, RoundsTheCornersOfImages) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "photo", "image": "icons/square.svg", "width": 200, "height": 120, "fit": "cover"}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getContext().getImage("icons/square.svg", {200.0F, 200.0F}).isValid(); }));
    frames(2);
    EXPECT_FALSE(roundsCorners(getComponent(*gui, "photo").getPaint(), 24.0F));
    gui->set("photo", {{"radius", 24}});
    frames(2);
    EXPECT_TRUE(roundsCorners(getComponent(*gui, "photo").getPaint(), 24.0F));

    EXPECT_THROW(gui->set("photo", {{"radius", -1}}), std::invalid_argument);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A photo that fills a card with rounded corners shows only a part of itself, which costs one draw in the pass of the GUI and no image as large as the screen.
TEST_F(ImageLibraryTest, RoundsAPartOfAPictureInThePassOfTheGui) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "photo", "image": "icons/square.svg", "width": 200, "height": 120, "fit": "cover", "radius": 24}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getContext().getImage("icons/square.svg", {200.0F, 200.0F}).isValid(); }));
    frames(2);

    const DrawListPlayer::Drawn drawn = inspect(getUi());
    const auto photo = std::ranges::find_if(drawn.shapes, [](const graphics2d::Shape2D& shape) { return shape.radii[0] == 24.0F; });
    ASSERT_NE(photo, drawn.shapes.end());
    const math::Vec2 size = photo->texture.getSize();
    EXPECT_NEAR(photo->source.width, size.x, 0.01F);
    EXPECT_NEAR(photo->source.height, size.y * 0.6F, 0.01F);
    EXPECT_EQ(getFixture().device().getGpu().getLastFrame().passes.size(), 1U);
}

TEST_F(ImageLibraryTest, PlacesTheIconOfAButtonAboveItsLabelOrWithTheContentAtTheStart) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "alignItems": "start", "children": [
        {"kind": "button", "id": "tab", "text": "Home", "icon": "icons/badge.svg", "iconColor": "danger", "iconPlacement": "top"},
        {"kind": "button", "id": "search", "text": "Search", "icon": "icons/badge.svg", "iconColor": "success", "justify": "start", "width": 600}
    ]})");
    // clang-format on
    ASSERT_TRUE(getFixture().frameUntil([&] { return getContext().getImage("icons/badge.svg", {36.0F, 36.0F}).isValid(); }));
    frames(2);
    const Theme& theme = getUi().getTheme();
    const float iconSize = theme.getMetric(Theme::Metric::IconSize);

    // The icon stands above the label, in the middle of a button taller than a control.
    const math::Rect2D tab = getBounds(*gui, "tab");
    const math::Rect2D tabIcon = findColorBox(theme.getColor(Theme::Color::Danger));
    EXPECT_GT(tab.height, theme.getMetric(Theme::Metric::ControlHeight));
    EXPECT_NEAR(tabIcon.getCenter().x, tab.getCenter().x, 1.0F);
    EXPECT_LT(tabIcon.y, tab.getCenter().y - iconSize * 0.5F);
    EXPECT_NEAR(tabIcon.width, iconSize, 1.0F);

    // The content of the search bar starts after the padding of the control.
    const math::Rect2D search = getBounds(*gui, "search");
    const math::Rect2D searchIcon = findColorBox(theme.getColor(Theme::Color::Success));
    EXPECT_NEAR(searchIcon.x, search.x + theme.getMetric(Theme::Metric::ControlPaddingX), 1.0F);
    EXPECT_NEAR(searchIcon.getCenter().y, search.getCenter().y, 1.0F);

    gui->set("search", {{"justify", "end"}});
    frames(2);
    EXPECT_GT(findColorBox(theme.getColor(Theme::Color::Success)).x, search.getCenter().x);
    EXPECT_THROW(gui->set("tab", {{"iconPlacement", "bottom"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("tab", {{"justify", "spaceBetween"}}), std::invalid_argument);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A picture that fails leaves its place empty instead of ending the app, the log names it once however often it fails, and it shows once a later try brings it, such as a picture of the network that was away for a moment.
TEST_F(ImageLibraryTest, LeavesThePlaceOfAPictureThatFailedEmptyUntilALaterTryBringsIt) {
    std::size_t named = 0;
    // clang-format off
    const test::LogListener listener([&named](core::Log::Level, std::string_view line) {
        named += line.find("The UI image \"icons/broken.svg\" could not be loaded") != std::string_view::npos ? 1U : 0U;
    });
    // clang-format on
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "broken", "image": "icons/broken.svg"}]})");
    ImageLibrary& images = getUi().getImages();
    const auto findFailure = [&images] { return images.findFailure("icons/broken.svg", graphics::Texture::Filter::Linear); };
    ASSERT_TRUE(getFixture().frameUntil([&] { return findFailure() != nullptr; }));
    frames(2);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_TRUE(getEngine().isFrameComplete());
    EXPECT_EQ(getBounds(*gui, "broken").width, 0.0F);

    images.retryFailures();
    frames(4);
    EXPECT_NE(findFailure(), nullptr);
    EXPECT_EQ(named, 1U);

    getFixture().package().setFile("content/icons/broken.svg", {kBadge.begin(), kBadge.end()});
    images.retryFailures();
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "broken").width == 24.0F; }));
    EXPECT_EQ(findFailure(), nullptr);
}

// While a picture of the network is on its way, the GUIs lay out once as it arrives and not in every frame before, and every one of those frames still counts as incomplete.
TEST_F(ImageLibraryTest, LaysOutOnceForAPictureThatIsLongOnItsWay) {
    assets::Source::Completion arrive;
    // clang-format off
    const auto source = std::make_shared<test::FakeAssetSource>([](std::string_view path) { return path != "icons/badge.svg"; }, [&arrive](const std::vector<std::string>&, const assets::Source::Progress&, assets::Source::Completion done) {
        arrive = std::move(done);
    });
    // clang-format on
    const core::ScopedConnection added(getEngine().getAssets().addSource(source));
    const auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "text": "Friends"}, {"kind": "image", "id": "late", "image": "icons/badge.svg"}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return arrive != nullptr; }));
    frames(2);

    for (int frame = 0; frame < 10; ++frame) {
        frames(1);
        EXPECT_EQ(getContext().getLayoutStats().roots.environment, 0U) << "in frame " << frame;
        EXPECT_FALSE(getEngine().isFrameComplete()) << "in frame " << frame;
    }

    arrive({});
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "late").width == 24.0F; }));
    ASSERT_TRUE(getFixture().frameUntil([&] { return getEngine().isFrameComplete(); }));
}

// A picture that takes longer than three seconds holds the splash screen no longer, and it still shows once it arrives.
TEST_F(ImageLibraryTest, CompletesTheFrameWithoutAPictureThatTakesTooLong) {
    assets::Source::Completion arrive;
    // clang-format off
    const auto source = std::make_shared<test::FakeAssetSource>([](std::string_view path) { return path != "icons/badge.svg"; }, [&arrive](const std::vector<std::string>&, const assets::Source::Progress&, assets::Source::Completion done) {
        arrive = std::move(done);
    });
    // clang-format on
    const core::ScopedConnection added(getEngine().getAssets().addSource(source));
    const auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "late", "image": "icons/badge.svg"}]})");
    frames(1);
    const double start = getEngine().getFrames().getTime();
    while (!getEngine().isFrameComplete() && getEngine().getFrames().getTime() - start < 10.0) {
        getFixture().frames(1, 0.125);
    }

    EXPECT_NEAR(getEngine().getFrames().getTime() - start, 3.0, 0.3);
    ASSERT_TRUE(getFixture().frameUntil([&] { return arrive != nullptr; }));
    arrive({});
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "late").width == 24.0F; }));
}

TEST_F(ImageLibraryTest, ReleasesThePicturesThatNothingShowsPastTheBudget) {
    static constexpr std::size_t kSmall = std::size_t{100} * 100U * 4U;
    static constexpr std::size_t kLarge = std::size_t{200} * 200U * 4U;
    ImageLibrary library(getEngine().getAssets(), getEngine().getGraphics(), getEngine().getJobs(), 64U * 1024U);
    const auto raster = [&](float scale) { return library.getTexture("icons/square.svg", graphics::Texture::Filter::Linear, scale); };
    // clang-format off
    const auto look = [&] {
        for (std::uint64_t frame = 0; frame < ImageLibrary::kReleaseFrames; ++frame) {
            library.beginFrame(0.0);
        }
    };
    // clang-format on

    // A picture that nothing shows stays for the next screen while it fits the budget.
    ASSERT_TRUE(getFixture().frameUntil([&] { return raster(1.0F).isValid(); }));
    look();
    EXPECT_EQ(library.getBytes(), kSmall);

    // The larger raster starts while the first one stands in, and arrives frames later.
    static_cast<void>(raster(2.0F));
    ASSERT_TRUE(getFixture().frameUntil([&] { return library.getBytes() > kSmall; }));
    std::optional<graphics::Texture> shown = raster(2.0F);
    look();
    EXPECT_EQ(library.getBytes(), kSmall + kLarge);

    // A low memory warning takes what nothing shows, and what shows stays until it goes too.
    library.releaseUnshown();
    EXPECT_EQ(library.getBytes(), kLarge);
    shown.reset();
    look();
    EXPECT_EQ(library.getBytes(), 0U);

    // A picture that left comes back once a screen shows it again.
    EXPECT_TRUE(getFixture().frameUntil([&] { return raster(1.0F).isValid(); }));
}

// An app that goes from screen to screen shows pictures of its own on each one, and a low memory warning leaves only those of the screen that shows.
TEST_F(ImageLibraryTest, KeepsOnlyThePicturesThatShowAfterALowMemoryWarning) {
    for (const std::string_view path : {"icons/badge.svg", "icons/square.svg", "@ocean-kit/icons/buoy.svg"}) {
        const auto gui = mount(std::format(R"({{"kind": "column", "children": [{{"kind": "image", "id": "picture", "image": "{}"}}]}})", path));
        ASSERT_TRUE(getFixture().frameUntil([&] { return !inspect(getUi()).images.empty(); }));
        getEngine().handleEvent({.type = platform::Event::Type::LowMemory, .memoryLevel = platform::Event::MemoryLevel::Warning});
        getFixture().frames(1);
        EXPECT_FALSE(inspect(getUi()).images.empty());
        EXPECT_EQ(getUi().getImages().getBytes(), getContext().getImage(path, getBounds(*gui, "picture").getSize()).getResource()->getBytes());
        getUi().unmount(*gui);
    }

    getFixture().frames(1);
    getEngine().handleEvent({.type = platform::Event::Type::LowMemory, .memoryLevel = platform::Event::MemoryLevel::Warning});
    getFixture().frames(1);
    EXPECT_EQ(getUi().getImages().getBytes(), 0U);
}

// The icon of a button lies on whole pixels, as near to the middle of its text as they allow, at every density of the screen and every height of the button.
TEST_F(ImageLibraryTest, CentersTheIconOfAButtonOnItsText) {
    for (const float scale : {1.0F, 1.5F, 2.0F, 2.625F, 3.0F}) {
        getUi().setScaling({.mode = Scaling::Mode::Design, .factor = scale});
        frames(2);
        const float density = getUi().getBackend().getDensity().y;
        for (const int height : {60, 61, 62, 63}) {
            const std::shared_ptr<Gui> gui = mount(core::Json{{"kind", "column"}, {"children", {{{"kind", "button"}, {"text", "Save"}, {"icon", "icons/square.svg"}, {"height", height}, {"align", "start"}}}}}.dump());
            ASSERT_TRUE(getFixture().frameUntil([this] { return !inspect(getUi()).images.empty(); }));

            const math::Rect2D icon = inspect(getUi()).images.front().area;
            const DrawListPlayer::DrawnText text = findDrawnText(getUi(), "Save");
            const float middle = text.origin.y + text.family->layout("Save", text.style)->size.y * 0.5F;
            const std::string where = "At the scale " + std::to_string(scale) + " and the height " + std::to_string(height) + ".";
            EXPECT_LE(std::fabs(icon.getCenter().y - middle) * density, 0.52F) << where;
            EXPECT_NEAR(icon.y * density, std::round(icon.y * density), 1e-2F) << where;
            EXPECT_NEAR(icon.x * density, std::round(icon.x * density), 1e-2F) << where;
            EXPECT_TRUE(getUi().unmount(*gui));
        }
    }
}

} // namespace haylen::ui
