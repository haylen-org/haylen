#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "support/FakeVideoDecoder.hpp"
#include "support/TestDevice.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class MediaViewTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A picture of 40 by 20 pixels, which fits a view of 200 by 200 units at 5 units for each pixel, a sound of one second whose first half is loud and whose second half is silent, and two video files, whose decoder the test sets.
    MediaViewTest() : UiFixture({{"content/art/wide.png", test::TestFiles::toText(test::TestFiles::pngImage(40, 20, 0xFFFFFFFFU))}, {"content/art/glass.png", test::TestFiles::toText(test::TestFiles::pngImage(40, 20, 0x80FFFFFFU))}, {"content/audio/half.wav", test::TestFiles::toText(makeHalfLoud())}, {"content/videos/clip.mp4", "not a real video"}, {"content/videos/broken.mp4", "broken"}}) {}

    static std::vector<std::uint8_t> makeHalfLoud() {
        std::vector<float> samples(48000, 0.0F);
        for (std::size_t frame = 0; frame < 24000; ++frame) {
            samples[frame] = frame % 2 == 0 ? 0.5F : -0.5F;
        }

        return test::TestFiles::wav(48000, 1, samples);
    }

    // Mounts a sound view and runs frames until its waveform drew, whose loud bars stand taller than ten units, as the playhead alone does before.
    std::shared_ptr<Gui> mountSound() {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "soundView", "id": "view", "sound": "audio/half.wav", "width": 300}]})");
        for (int frame = 0; frame < 120 && countTallBars() < 2; ++frame) {
            frames();
        }

        return gui;
    }

    [[nodiscard]] std::size_t countTallBars() {
        const std::vector<graphics2d::Shape2D> shapes = inspect(getUi()).shapes;
        return static_cast<std::size_t>(std::ranges::count_if(shapes, [](const graphics2d::Shape2D& shape) { return shape.bounds.height > 10.0F && shape.bounds.width < 3.0F; }));
    }

    // Opens every video with a fake decoder of a second of 4 by 2 pixels at 10 frames a second, and the file `videos/broken.mp4` with an error.
    void useDecoder() {
        // clang-format off
        getFixture().device().setVideoOpener([log = videoLog](std::shared_ptr<io::PackageReader>, std::string_view path) -> std::unique_ptr<platform::NativeVideoDecoder> {
            if (path == "videos/broken.mp4") {
                throw std::runtime_error("The file is no video this platform decodes.");
            }

            return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
        });
        // clang-format on
    }

    // The kind of the view that the file preview `preview` shows its file with.
    [[nodiscard]] static std::string getShownKind(const Gui& gui) {
        const Component* preview = gui.find("preview");
        return preview == nullptr || preview->getChildren().empty() ? std::string() : std::string(preview->getChildren().front()->getKind());
    }

    [[nodiscard]] static double getTime(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("view");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("time").get<double>() : -1.0;
    }

    std::shared_ptr<test::FakeVideoDecoder::Log> videoLog = std::make_shared<test::FakeVideoDecoder::Log>();

    std::shared_ptr<Gui> mountView(const std::string& properties, const std::string& image = "art/wide.png") {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "imageView", "id": "view", "width": 200, "height": 200, "image": ")" + image + "\"" + properties + "}]}");
        for (int frame = 0; frame < 60 && inspect(getUi()).images.empty(); ++frame) {
            frames();
        }

        return gui;
    }

    [[nodiscard]] bool wasReported(std::string_view event) const {
        return countEvents("view:" + std::string(event)) > 0;
    }

    // Runs frames until the view reported the pixel at a place of the image, which a read from the GPU hands to a worker that decodes it.
    const test::RecordedEvent& waitForPixel(int x, int y) {
        EXPECT_TRUE(getFixture().frameUntil([&] { return wasReported("pixel") && findLastEvent("pixel").value.at("x") == x && findLastEvent("pixel").value.at("y") == y; }));
        return findLastEvent("pixel");
    }

    [[nodiscard]] graphics2d::DrawList2D::Image getDrawn() {
        const std::vector<graphics2d::DrawList2D::Image> images = inspect(getUi()).images;
        EXPECT_EQ(images.size(), 1U);
        return images.empty() ? graphics2d::DrawList2D::Image{} : images.front();
    }
};

// The image fits the view, the wheel zooms in around the place under the pointer, a drag moves the zoomed image, and the view reports the pixel under the pointer with its color, which the GPU hands back later for an image whose pixels the CPU does not keep.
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
    frames();
    const test::RecordedEvent& pixel = waitForPixel(12, 10);
    EXPECT_EQ(pixel.value.at("color").get<std::string>().size(), 9U);
    EXPECT_TRUE(pixel.value.at("delayed").get<bool>());
}

// The color of a pixel comes from the CPU in the same frame while the app keeps the image loaded as an `image` asset.
TEST_F(MediaViewTest, ReadsTheColorOfAPixelThatTheAppKeepsOnTheCpu) {
    const auto kept = getEngine().getAssets().load<std::shared_ptr<graphics::Image>>("image", "art/wide.png");
    auto gui = mountView("");
    const math::Rect2D view = getBounds(*gui, "view");
    pointer(platform::Event::Type::MouseMove, view.getCenter());
    frames(2);
    const test::RecordedEvent& pixel = findLastEvent("pixel");
    EXPECT_EQ(pixel.value.at("x").get<int>(), 20);
    EXPECT_EQ(pixel.value.at("color").get<std::string>(), "#FFFFFFFF");
    EXPECT_FALSE(pixel.value.at("delayed").get<bool>());
    EXPECT_NE(kept, nullptr);
}

// Two fingers that move apart scale the image around the middle between them, and a finger moves the image that is larger than the view.
TEST_F(MediaViewTest, PinchesWithTwoFingersAndMovesWithOne) {
    auto gui = mountView("");
    const math::Rect2D view = getBounds(*gui, "view");
    const math::Vec2 middle = view.getCenter();
    touch(platform::Event::Type::TouchBegan, 1, middle - math::Vec2{20.0F, 0.0F});
    frames();
    touch(platform::Event::Type::TouchBegan, 2, middle + math::Vec2{20.0F, 0.0F});
    frames();
    touch(platform::Event::Type::TouchMoved, 1, middle - math::Vec2{40.0F, 0.0F});
    touch(platform::Event::Type::TouchMoved, 2, middle + math::Vec2{40.0F, 0.0F});
    frames(2);
    EXPECT_NEAR(findLastEvent("zoom").value.at("zoom").get<double>(), 2.0, 0.01);
    EXPECT_NEAR(getDrawn().area.width, 400.0F, 0.5F);
    EXPECT_NEAR(getDrawn().area.getCenter().x, middle.x, 0.5F);

    touch(platform::Event::Type::TouchEnded, 2, middle + math::Vec2{40.0F, 0.0F});
    touch(platform::Event::Type::TouchEnded, 1, middle - math::Vec2{40.0F, 0.0F});
    frames();
    swipe(middle, middle + math::Vec2{60.0F, 0.0F});
    EXPECT_GT(getDrawn().area.getCenter().x, middle.x + 30.0F);
}

// The fit "cover" fills the view and keeps the image in the middle along the axis it spills over, the alpha shows as gray through a filter, and a background takes the place of the checkerboard.
TEST_F(MediaViewTest, CoversTheViewAndShowsTheAlphaOverTheBackground) {
    auto gui = mountView(R"(, "fit": "cover", "channel": "alpha")", "art/glass.png");
    const math::Rect2D view = getBounds(*gui, "view");
    EXPECT_EQ(getDrawn().area, math::Rect2D(view.x - 100.0F, view.y, 400.0F, 200.0F));
    EXPECT_GT(inspect(getUi()).shapes.size(), 100U);

    const std::vector<graphics2d::Filter2D::ColorMatrix> filters = inspect(getUi()).filters;
    ASSERT_EQ(filters.size(), 1U);
    EXPECT_EQ(filters.front().values[3], 1.0F);
    EXPECT_EQ(filters.front().values[0], 0.0F);
    EXPECT_EQ(filters.front().values[18], 1.0F);

    gui->set("view", {{"background", "#FF000000"}, {"channel", "all"}});
    frames(2);
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    const auto black = std::ranges::count_if(drawn.shapes, [](const graphics2d::Shape2D& shape) { return shape.color == math::Color::black(); });
    EXPECT_EQ(black, 1);
    EXPECT_LT(drawn.shapes.size(), 10U);
    EXPECT_TRUE(drawn.filters.empty());
}

// Nothing under an opaque image shows, so the view draws no checkerboard there, which a fade of an area around it would let through.
TEST_F(MediaViewTest, DrawsNothingUnderAnOpaqueImage) {
    const auto opaque = mountView("");
    EXPECT_LT(inspect(getUi()).shapes.size(), 10U);
    getUi().unmount(*opaque);

    const auto glass = mountView("", "art/glass.png");
    EXPECT_GT(inspect(getUi()).shapes.size(), 100U);
}

// The waveform draws tall bars where the sound is loud and flat ones where it is silent, the button plays the sound, a press on the waveform moves the playhead there, and the view stops at the start once the sound played to its end.
TEST_F(MediaViewTest, PlaysASoundAndSeeksAlongItsWaveform) {
    auto gui = mountSound();
    const math::Rect2D view = getBounds(*gui, "view");
    const float side = getMetric(Theme::Metric::ControlHeight);
    const float spacing = getMetric(Theme::Metric::ItemSpacing);
    const math::Rect2D wave{view.x + side + spacing, view.y, view.width - side - spacing, view.height};
    const std::vector<graphics2d::Shape2D> shapes = inspect(getUi()).shapes;
    const auto loud = std::ranges::count_if(shapes, [&wave](const graphics2d::Shape2D& shape) { return shape.bounds.x < wave.getCenter().x && shape.bounds.height > 10.0F; });
    const auto silent = std::ranges::count_if(shapes, [&wave](const graphics2d::Shape2D& shape) { return shape.bounds.x > wave.getCenter().x + 2.0F && shape.bounds.height > 2.0F && shape.bounds.width < 3.0F; });
    EXPECT_GT(loud, 30);
    EXPECT_EQ(silent, 0);

    click({view.x + side * 0.5F, view.getCenter().y});
    EXPECT_TRUE(findLastEvent("change").value.at("playing").get<bool>());
    frames(12);
    EXPECT_GT(getTime(*gui), 0.05);

    click({wave.x + wave.width * 0.75F, wave.getCenter().y});
    EXPECT_NEAR(findLastEvent("seek").value.at("time").get<double>(), 0.75, 0.01);
    frames(3);
    EXPECT_GT(getTime(*gui), 0.75);

    frames(30);
    EXPECT_FALSE(findLastEvent("change").value.at("playing").get<bool>());
    EXPECT_EQ(getTime(*gui), 0.0);
    EXPECT_EQ(getEngine().getService<audio::Audio>().getMixer().getVoiceCount(), 0U);
}

// Media plays from left to right in every interface, as the triangle of its button points, unless the app mirrors the view itself.
TEST_F(MediaViewTest, KeepsTheTrackOfMediaFromLeftToRight) {
    getUi().setDirection(text::Direction::RightToLeft);
    auto gui = mountSound();
    const math::Rect2D view = getBounds(*gui, "view");
    click({view.getRight() - 4.0F, view.getCenter().y});
    EXPECT_GT(findLastEvent("seek").value.at("time").get<double>(), 0.9);

    gui->set("view", {{"direction", "inherit"}});
    frames(2);
    click({view.x + 4.0F, view.getCenter().y});
    EXPECT_GT(findLastEvent("seek").value.at("time").get<double>(), 0.9);
}

// Every node that shows a picture tells once that it arrived, with its size, or why it did not, however often the node paints it, and a view of a video does the same.
TEST_F(MediaViewTest, TellsWhichPicturesArrivedAndWhichFailed) {
    useDecoder();
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "image", "id": "cover", "image": "art/wide.png"},
        {"kind": "avatar", "id": "face", "image": "art/none.png"},
        {"kind": "list", "id": "songs", "items": [{"id": "one", "text": "One", "image": "art/glass.png"}, {"id": "two", "text": "Two", "image": "art/none.png"}]},
        {"kind": "videoView", "id": "view", "video": "videos/clip.mp4"}
    ]})");
    // clang-format on
    for (const std::string_view id : {"cover", "face", "songs", "view"}) {
        gui->listen(id, Component::Notice::Load, true);
        gui->listen(id, Component::Notice::Fail, true);
    }

    ASSERT_TRUE(getFixture().frameUntil([this] { return countEvents("view:load") == 1 && countEvents("songs:load") == 1 && countEvents("songs:fail") == 1; }));
    gui->set("cover", {{"tint", "#FF0000"}});
    frames(5);
    EXPECT_EQ(countEvents("cover:load"), 1U);
    EXPECT_EQ(countEvents("cover:fail"), 0U);
    EXPECT_EQ(countEvents("face:fail"), 1U);
    EXPECT_EQ(countEvents("songs:load"), 1U);
    for (const test::RecordedEvent& event : getEvents()) {
        if (event.id == "cover") {
            EXPECT_EQ(event.value, (core::Json{{"path", "art/wide.png"}, {"width", 40.0F}, {"height", 20.0F}}));
        } else if (event.name == "fail") {
            EXPECT_EQ(event.value.at("path"), "art/none.png");
            EXPECT_EQ(event.value.at("code"), "notFound");
            EXPECT_FALSE(event.value.at("message").get<std::string>().empty());
        }
    }

    // Another picture tells itself, also one that the library holds already.
    clearEvents();
    gui->set("cover", {{"image", "art/glass.png"}});
    frames(3);
    EXPECT_EQ(countEvents("cover:load"), 1U);
    EXPECT_EQ(findLastEvent("load").value.at("path"), "art/glass.png");
}

TEST_F(MediaViewTest, NamesTheMissingDecoderOfAVideoAndTheMissingBusOfASound) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "videoView", "id": "view", "video": "videos/clip.mp4"}, {"kind": "soundView", "id": "tone", "sound": "audio/half.wav", "bus": "nowhere"}]})");
    ASSERT_TRUE(getFixture().frameUntil([this] { return wasReported("fail"); }));
    EXPECT_EQ(findLastEvent("fail").value.at("code"), "unsupported");
    EXPECT_EQ(findLastEvent("fail").value.at("message"), "This platform has no decoder of video files.");

    gui->set("tone", {{"playing", true}});
    ASSERT_TRUE(getFixture().frameUntil([this] { return getEngine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The sound view plays through the audio bus \"nowhere\", which does not exist."), std::string_view::npos);
}

// The picture of a video fits the view above its bar of controls, a press on the picture plays it, a press on the track moves the playhead, the end of the video pauses the view, and a file that the platform cannot decode shows its reason.
TEST_F(MediaViewTest, PlaysAVideoWithItsControlsAndShowsWhyAVideoFails) {
    useDecoder();
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "videoView", "id": "view", "video": "videos/clip.mp4", "width": 320, "height": 180}]})");
    ASSERT_TRUE(getFixture().frameUntil([this] { return !inspect(getUi()).images.empty(); }));

    const math::Rect2D view = getBounds(*gui, "view");
    const std::vector<graphics2d::DrawList2D::Image> images = inspect(getUi()).images;
    ASSERT_EQ(images.size(), 1U);
    EXPECT_EQ(images.front().area, math::Rect2D(view.x, view.y + 10.0F, 320.0F, 160.0F));

    click({view.getCenter().x, view.y + 40.0F});
    EXPECT_TRUE(findLastEvent("change").value.at("playing").get<bool>());
    EXPECT_TRUE(getFixture().frameUntil([&gui] { return getTime(*gui) > 0.1; }));

    const float spacing = getMetric(Theme::Metric::ItemSpacing);
    const float bar = getMetric(Theme::Metric::ControlHeight);
    const float trackStart = view.x + spacing * 0.5F + (bar - spacing) + spacing;
    const float trackWidth = view.getRight() - spacing - trackStart;
    click({trackStart + trackWidth * 0.75F, view.getBottom() - bar * 0.5F});
    EXPECT_NEAR(findLastEvent("seek").value.at("time").get<double>(), 0.75, 0.01);

    ASSERT_TRUE(getFixture().frameUntil([this] { return !findLastEvent("change").value.at("playing").get<bool>(); }));
    EXPECT_NEAR(getTime(*gui), 1.0, 0.01);

    // The next press plays the video again from its start.
    click({view.getCenter().x, view.y + 40.0F});
    EXPECT_TRUE(getFixture().frameUntil([&gui] { return getTime(*gui) > 0.1 && getTime(*gui) < 0.9; }));
    EXPECT_TRUE(findLastEvent("change").value.at("playing").get<bool>());

    gui->set("view", {{"video", "videos/broken.mp4"}});
    ASSERT_TRUE(getFixture().frameUntil([this] { return wasReported("fail"); }));

    const test::RecordedEvent& failed = findLastEvent("fail");
    EXPECT_NE(failed.value.at("message").get<std::string>().find("no video this platform decodes"), std::string::npos);
    EXPECT_EQ(failed.value.at("code").get<std::string>(), "failed");
}

// A file preview shows each file with the view of its asset type, the view that a plugin adds for a type in place of the one of the engine while it lasts, and the name of a file of a type without a view.
TEST_F(MediaViewTest, ShowsEachFileWithTheViewOfItsAssetType) {
    useDecoder();
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "filePreview", "id": "preview", "file": "art/wide.png", "width": 320, "height": 180}]})");
    EXPECT_EQ(getShownKind(*gui), "imageView");

    gui->set("preview", {{"file", "audio/half.wav"}});
    frames();
    EXPECT_EQ(getShownKind(*gui), "soundView");

    gui->set("preview", {{"file", "videos/clip.mp4"}});
    frames();
    EXPECT_EQ(getShownKind(*gui), "videoView");

    core::LifetimeSource plugin;
    core::Connection added = getUi().getComponents().getFilePreviews().add("video", {.kind = "label", .property = "text"}, plugin.getLifetime());
    gui->set("preview", {{"file", "videos/broken.mp4"}});
    frames();
    EXPECT_EQ(getShownKind(*gui), "label");

    added.disconnect();
    gui->set("preview", {{"file", "notes/plan.txt"}, {"noPreviewText", "Nothing to show."}});
    frames(2);
    EXPECT_EQ(getShownKind(*gui), "column");
    std::vector<std::string> texts;
    for (const DrawListPlayer::DrawnText& text : inspect(getUi()).texts) {
        texts.push_back(text.content);
    }

    EXPECT_NE(std::ranges::find(texts, "plan.txt"), texts.end());
    EXPECT_NE(std::ranges::find(texts, "Nothing to show."), texts.end());
}

} // namespace haylen::ui
