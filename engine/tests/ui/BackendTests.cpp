#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include "core/EmbeddedFiles.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/NineSlice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "platform/headless/HeadlessHost.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DamagedFonts.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "text/FontFile.hpp"

namespace haylen::ui {

class BackendTest : public ::testing::Test {
  protected:
    BackendTest() : backend(getEngine().getGraphics(), getEngine().getWindow(), getEngine().getSystem(), core::EmbeddedFiles::getDefaultFont(), core::EmbeddedFiles::getMonospaceFont()) {}

    core::Engine& getEngine() {
        return fixture.engine();
    }

    void frame(const std::function<void()>& build) {
        getEngine().getFrameComposer().beginFrame(getEngine().getViewport(), math::Color::black());
        backend.beginFrame(1.0F / 60.0F, getEngine().getViewport(), getEngine().getInput(), navigation);
        build();
        backend.render(getEngine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer());
        getEngine().getFrameComposer().endFrame(fixture.host().isFrameTransparent());
    }

    // The viewport of the fixture maps framebuffer pixels onto design units one to one at the scale of 1, so a point is in the units of the UI and of the framebuffer alike.
    void send(PointerEvent::Kind kind, math::Vec2 position = {}) {
        backend.handlePointer({.kind = kind, .position = position, .framebufferPosition = position});
    }

    [[nodiscard]] static std::vector<std::uint8_t> readFont(const std::string& name) {
        if (name == "default") {
            const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
            return {data.begin(), data.end()};
        }

        return test::FontCollection::read(name);
    }

    void touch(PointerEvent::Kind kind, math::Vec2 position) {
        backend.handlePointer({.id = 1, .kind = kind, .device = PointerEvent::Device::Touch, .position = position, .framebufferPosition = position});
    }

    // The pointer frame of the backend reads what the items of ImGui read in the frame: the place, the motion, the device and every button with its press, release, time held, place of the press and count of quick presses.
    void expectPointerAgreesWithImGui() const {
        const ImGuiIO& io = ImGui::GetIO();
        const PointerFrame& pointer = backend.getPointer();
        const std::optional<math::Vec2> position = pointer.getPosition();
        ASSERT_EQ(position.has_value(), ImGui::IsMousePosValid());
        if (position) {
            EXPECT_EQ(*position, (math::Vec2{io.MousePos.x, io.MousePos.y}));
        }

        EXPECT_EQ(pointer.getMotion(), (math::Vec2{io.MouseDelta.x, io.MouseDelta.y}));
        EXPECT_EQ(pointer.isTouch(), io.MouseSource == ImGuiMouseSource_TouchScreen);
        for (std::size_t index = 0; index < PointerFrame::kButtonCount; ++index) {
            const PointerFrame::Button& button = pointer.getButton(static_cast<input::MouseButton>(index));
            EXPECT_EQ(button.down, io.MouseDown[index]) << index;
            EXPECT_EQ(button.began, io.MouseClicked[index]) << index;
            EXPECT_EQ(button.lifted, io.MouseReleased[index]) << index;
            EXPECT_FLOAT_EQ(button.heldSeconds, io.MouseDownDuration[index]) << index;
            EXPECT_EQ(button.clicks, io.MouseClickedCount[index]) << index;
            EXPECT_EQ(button.series, io.MouseClickedLastCount[index]) << index;
            if (button.down || button.lifted) {
                EXPECT_EQ(button.start, (math::Vec2{io.MouseClickedPos[index].x, io.MouseClickedPos[index].y})) << index;
            }
        }
    }

    static void beginWindow(const char* name, math::Vec2 position, ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration) {
        ImGui::SetNextWindowPos({position.x, position.y});
        ImGui::SetNextWindowSize({400.0F, 200.0F});
        ImGui::Begin(name, nullptr, flags);
    }

    test::EngineFixture fixture;
    Backend backend;
    NavigationInput navigation;
};

TEST_F(BackendTest, DrawsMeshesAndReportsClicks) {
    int clicks = 0;
    // clang-format off
    const auto build = [&] {
        beginWindow("menu", {100.0F, 100.0F});
        clicks += ImGui::Button("Play", {200.0F, 60.0F}) ? 1 : 0;
        ImGui::End();
    };
    // clang-format on

    frame(build);
    EXPECT_GT(getEngine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer().getStats().vertices, 0U);
    EXPECT_GT(getEngine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer().getStats().indices, 0U);
    EXPECT_EQ(backend.getDisplayRect(), (math::Rect{0.0F, 0.0F, 1920.0F, 1080.0F}));
    EXPECT_EQ(backend.getSafeRect(), (math::Rect{0.0F, 0.0F, 1920.0F, 1080.0F}));

    send(PointerEvent::Kind::Move, {150.0F, 130.0F});
    frame(build);
    EXPECT_TRUE(backend.isUsingPointer());
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame(build);
    send(PointerEvent::Kind::Up, {150.0F, 130.0F});
    frame(build);
    frame(build);
    EXPECT_EQ(clicks, 1);

    send(PointerEvent::Kind::Move, {1500.0F, 900.0F});
    frame(build);
    frame(build);
    EXPECT_FALSE(backend.isUsingPointer());
}

// The curves ImGui draws itself, such as the corners and widgets of the windows of "haylen.imgui", stay within a fifth of a pixel of the true curve and fade over one pixel of the screen at every scale of the UI.
TEST_F(BackendTest, FadesCurvesOverOnePixelAtEveryScale) {
    constexpr math::Vec2 kCenter{200.0F, 150.0F};
    constexpr float kRadius = 16.0F;
    for (const float scale : {0.5F, 1.0F, 2.0F, 3.0F}) {
        backend.setScale(scale);
        const ImDrawList* list = nullptr;
        int first = 0;
        float pixels = 0.0F;
        // clang-format off
        frame([&] {
            beginWindow("curves", {0.0F, 0.0F});
            list = ImGui::GetWindowDrawList();
            first = list->VtxBuffer.Size;
            ImGui::GetWindowDrawList()->AddCircleFilled({kCenter.x, kCenter.y}, kRadius, IM_COL32_WHITE);
            pixels = ImGui::GetIO().DisplayFramebufferScale.x;
            ImGui::End();
        });
        // clang-format on

        // Every point of the outline has a vertex half a pixel inside it with the full color, all of them first, and one half a pixel outside it that is clear.
        ASSERT_NE(list, nullptr);
        const int count = (list->VtxBuffer.Size - first) / 2;
        ASSERT_GT(count, 8) << scale;
        for (int point = 0; point < count; ++point) {
            const ImDrawVert& inner = list->VtxBuffer[first + point];
            const ImDrawVert& outer = list->VtxBuffer[first + count + point];
            const float innerDistance = std::hypot(inner.pos.x - kCenter.x, inner.pos.y - kCenter.y);
            const float outerDistance = std::hypot(outer.pos.x - kCenter.x, outer.pos.y - kCenter.y);
            EXPECT_NEAR((outerDistance - innerDistance) * pixels, 1.0F, 0.05F) << scale;
            EXPECT_EQ(outer.col >> IM_COL32_A_SHIFT, 0U);
            EXPECT_EQ(inner.col >> IM_COL32_A_SHIFT, 255U);
        }

        const float stray = kRadius * (1.0F - std::cos(std::numbers::pi_v<float> / static_cast<float>(count)));
        EXPECT_LE(stray * pixels, 0.2F) << scale;
    }
}

TEST_F(BackendTest, TypesTextThroughKeyboardEvents) {
    std::string name;
    bool focus = true;
    // clang-format off
    const auto build = [&] {
        beginWindow("form", {0.0F, 0.0F});

        if (std::exchange(focus, false)) {
            ImGui::SetKeyboardFocusHere();
        }

        ImGui::InputText("##name", &name);
        ImGui::End();
    };
    // clang-format on
    frame(build);
    frame(build);

    for (const char32_t character : std::u32string(U"Ana é")) {
        backend.handleText({.kind = TextEvent::Kind::Character, .character = character});
        frame(build);
    }

    frame(build);
    EXPECT_EQ(name, "Ana \xC3\xA9");
    EXPECT_TRUE(backend.isUsingKeyboard());
    EXPECT_TRUE(fixture.host().isKeyboardVisible());
}

TEST_F(BackendTest, PassesThePointerThroughTransparentWindows) {
    // clang-format off
    const auto build = [&] {
        beginWindow("hud", {0.0F, 0.0F}, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground);
        backend.setTransparentWindow();
        ImGui::SetCursorScreenPos({300.0F, 100.0F});
        (void)ImGui::Button("Pause", {80.0F, 40.0F});
        backend.blockPointer({20.0F, 20.0F, 60.0F, 60.0F});
        ImGui::End();
    };
    // clang-format on

    send(PointerEvent::Kind::Move, {200.0F, 150.0F});
    frame(build);
    frame(build);
    EXPECT_FALSE(backend.isUsingPointer());

    send(PointerEvent::Kind::Move, {40.0F, 40.0F});
    frame(build);
    frame(build);
    EXPECT_TRUE(backend.isUsingPointer());

    send(PointerEvent::Kind::Move, {320.0F, 120.0F});
    frame(build);
    frame(build);
    EXPECT_TRUE(backend.isUsingPointer());
}

TEST_F(BackendTest, RecoversFromFramesLeftOpenAndReportsMisuse) {
    EXPECT_THROW(frame([] { ImGui::End(); }), std::logic_error);

    getEngine().getFrameComposer().beginFrame(getEngine().getViewport(), math::Color::black());
    backend.beginFrame(1.0F / 60.0F, getEngine().getViewport(), getEngine().getInput(), navigation);
    beginWindow("broken", {0.0F, 0.0F});
    EXPECT_TRUE(backend.isFrameActive());
    getEngine().getFrameComposer().endFrame(fixture.host().isFrameTransparent());

    bool drawn = false;
    // clang-format off
    frame([&] {
        beginWindow("fine", {0.0F, 0.0F});
        drawn = true;
        ImGui::End();
    });
    // clang-format on
    EXPECT_TRUE(drawn);
    EXPECT_FALSE(backend.isFrameActive());
}

TEST_F(BackendTest, ManagesFontsAndAppTextures) {
    EXPECT_TRUE(backend.hasFont(Backend::kDefaultFontName));
    EXPECT_THROW((void)backend.getFont("missing"), std::invalid_argument);
    EXPECT_THROW(backend.addFont("default", {}), std::invalid_argument);
    EXPECT_THROW(backend.addFont("broken", {.regular = {1, 2, 3}}), std::runtime_error);
    EXPECT_THROW(backend.addFont("broken", {.regular = readFont("default"), .fallbacks = {{1, 2, 3}}}), std::runtime_error);
    EXPECT_FALSE(backend.hasFont("broken"));

    const graphics::Texture& white = getEngine().getGraphics().getWhiteTexture();
    // clang-format off
    frame([&] {
        beginWindow("images", {0.0F, 0.0F});
        ImGui::Image(backend.getTextureReference(white), {32.0F, 32.0F});
        ImGui::End();
    });
    // clang-format on
    EXPECT_GE(getEngine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer().getStats().drawCalls, 1U);
}

// The atlas of the UI sends the GPU the box of the glyphs that a frame added to it, never the whole atlas again.
TEST_F(BackendTest, UploadsOnlyTheBoxOfTheGlyphsThatTheAtlasAdded) {
    fixture.frames(1);
    // clang-format off
    frame([&] {
        beginWindow("text", {0.0F, 0.0F});
        ImGui::TextUnformatted("A");
        ImGui::End();
    });
    // clang-format on
    const std::size_t created = fixture.host().getGpu().getLastFrame().imageWriteBytes;
    ASSERT_GT(created, 0U);

    // clang-format off
    frame([&] {
        beginWindow("text", {0.0F, 0.0F});
        ImGui::TextUnformatted("Quixotic jazz");
        ImGui::End();
    });
    // clang-format on
    EXPECT_EQ(fixture.host().getGpu().getLastFrame().imageWrites, 1);
    EXPECT_GT(fixture.host().getGpu().getLastFrame().imageWriteBytes, 0U);
    EXPECT_LT(fixture.host().getGpu().getLastFrame().imageWriteBytes, created);
}

// A child window draws at its place among the items of its parent, so what the parent draws after it, such as the GUIs above a scroll, covers it.
TEST_F(BackendTest, DrawsChildWindowsBetweenTheItemsAroundThem) {
    // Each mark replays a draw list with a nine-slice of a texture named after it at the cursor of the window, and the renderer tells the order of the textures it drew.
    graphics::Device& graphics = getEngine().getGraphics();
    std::deque<DrawList> marks;
    // clang-format off
    const auto mark = [&](const char* name) {
        const graphics::Texture texture = graphics.createTexture(4, 4, math::Color::white());
        graphics.setTextureLabel(texture, name);
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        DrawList& list = marks.emplace_back();
        Painter painter(list);
        painter.drawNineSlice(graphics2d::NineSlice::fromBorders(texture, {}, {}), {cursor.x, cursor.y, 4.0F, 4.0F}, math::Color::white(), 1.0F);
        backend.addSegment({.list = &list});
    };
    // clang-format on
    // clang-format off
    const auto build = [&] {
        beginWindow("page", {0.0F, 0.0F});
        mark("before");

        if (backend.beginChild("##list", {200.0F, 100.0F}, ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
            mark("list");

            if (backend.beginChild("##row", {100.0F, 40.0F}, ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
                mark("row");
            }

            ImGui::EndChild();
            mark("list end");
        }

        ImGui::EndChild();
        mark("after");
        ImGui::End();
    };
    // clang-format on

    std::vector<std::string> order;
    graphics2d::Renderer2D& renderer = getEngine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
    // clang-format off
    const std::uint64_t overlay = renderer.addCanvasOverlay([&order](graphics2d::Renderer2D& drawing) {
        order.clear();
        drawing.visitDrawn([&order](const graphics2d::Renderer2D::Drawn& drawn) {
            if (!drawn.label.empty() && (order.empty() || order.back() != drawn.label)) {
                order.emplace_back(drawn.label);
            }
        });
    });
    // clang-format on
    frame(build);
    renderer.removeCanvasOverlay(overlay);
    const std::vector<std::string> expected{"before", "list", "row", "list end", "after"};
    EXPECT_EQ(order, expected);
}

// Every face of a font draws the characters it lacks from the fallbacks, whose em squares match the em square of the face, and a style the font has no face for draws with the regular face.
TEST_F(BackendTest, DrawsMissingCharactersFromFallbacksAtTheEmSize) {
    ImFont* regular = backend.addFont("story", {.regular = readFont("default"), .bold = readFont("crimson-text-bold.ttf"), .fallbacks = {readFont("mplus-1p-regular.ttf"), readFont("noto-sans-symbols-2-regular.ttf")}});
    EXPECT_EQ(backend.getFont("story"), regular);
    EXPECT_NE(backend.getFont("story", true), regular);
    EXPECT_EQ(backend.getFont("story", true, true), backend.getFont("story", true));
    EXPECT_EQ(backend.getFont("story", false, true), regular);

    // ImGui sizes a face by its height from ascent to descent, which spans 2400 of the 2048 units to the em of the default font and 1331 of the 1024 of Crimson Text, and a Japanese character advances by one em in both.
    EXPECT_NEAR(backend.getFontHeight("story", 24.0F), 24.0F * 2400.0F / 2048.0F, 0.001F);
    EXPECT_NEAR(backend.getFontHeight("story", 24.0F, true), 24.0F * 1331.0F / 1024.0F, 0.001F);
    EXPECT_NEAR(backend.getFontHeight("story", 24.0F, false, true), backend.getFontHeight("story", 24.0F), 0.001F);
    // clang-format off
    frame([&] {
        for (const bool bold : {false, true}) {
            ImFont* face = backend.getFont("story", bold);
            EXPECT_TRUE(face->IsGlyphInFont(U'日'));
            EXPECT_TRUE(face->IsGlyphInFont(U'☀'));
            EXPECT_NEAR(face->GetFontBaked(backend.getFontHeight("story", 24.0F, bold))->GetCharAdvance(U'日'), 24.0F, 0.5F);
        }

        EXPECT_FALSE(backend.getFont(Backend::kDefaultFontName)->IsGlyphInFont(U'日'));
    });
    // clang-format on
}

// ImGui reads the fonts of the UI through HarfBuzz, so a glyph made of itself keeps its advance, an outline past the end of its table draws nothing and a character map that counts more segments than it holds maps no character.
TEST_F(BackendTest, DrawsDamagedFontsAsMissingGlyphs) {
    std::vector<std::uint8_t> itself = readFont("crimson-text-regular.ttf");
    const std::optional<text::FontFile> file = text::FontFile::read(itself);
    ASSERT_TRUE(file.has_value());
    const std::uint32_t glyph = file->findGlyph('A');
    test::DamagedFonts::makeGlyphOfItself(itself, glyph);
    std::vector<std::uint8_t> moved = readFont("crimson-text-regular.ttf");
    test::DamagedFonts::moveOutlinePastTheEnd(moved, glyph);
    std::vector<std::uint8_t> counted = readFont("crimson-text-regular.ttf");
    test::DamagedFonts::overcountSegments(counted);
    backend.addFont("itself", {.regular = std::move(itself)});
    backend.addFont("moved", {.regular = std::move(moved)});
    backend.addFont("counted", {.regular = std::move(counted)});

    // clang-format off
    frame([&] {
        beginWindow("damaged", {0.0F, 0.0F});

        for (const char* name : {"itself", "moved", "counted"}) {
            ImGui::PushFont(backend.getFont(name), 24.0F);
            ImGui::TextUnformatted("A quick fox");
            ImGui::PopFont();
        }

        ImGui::End();
    });
    // clang-format on
    EXPECT_GT(backend.getFont("itself")->GetFontBaked(24.0F)->GetCharAdvance(U'A'), 0.0F);
    EXPECT_FALSE(backend.getFont("moved")->GetFontBaked(24.0F)->FindGlyph(U'A')->Visible);
    EXPECT_FALSE(backend.getFont("counted")->IsGlyphInFont(U'A'));
}

// Every input of the pointer, whichever way the inputs of one frame mix, reaches the pointer frame in the same frame as it reaches the items of ImGui.
TEST_F(BackendTest, ReadsThePointerInTheFramesThatImGuiReadsIt) {
    int clicks = 0;
    // clang-format off
    const auto build = [&] {
        expectPointerAgreesWithImGui();
        beginWindow("menu", {100.0F, 100.0F});
        clicks += ImGui::Button("Play", {200.0F, 60.0F}) ? 1 : 0;
        ImGui::End();
    };
    const auto frames = [&](int count) {
        for (int index = 0; index < count; ++index) {
            frame(build);
        }
    };
    // clang-format on

    send(PointerEvent::Kind::Move, {150.5F, 130.5F});
    frames(2);
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    send(PointerEvent::Kind::Move, {170.0F, 140.0F});
    send(PointerEvent::Kind::Move, {180.0F, 150.0F});
    send(PointerEvent::Kind::Up, {180.0F, 150.0F});
    frames(4);
    backend.handleKey({.key = input::Key::A});
    send(PointerEvent::Kind::Move, {190.0F, 150.0F});
    backend.handleKey({.key = input::Key::A, .down = false});
    send(PointerEvent::Kind::Wheel, {190.0F, 150.0F});
    frames(4);
    backend.handlePointer({.kind = PointerEvent::Kind::Down, .position = {200.0F, 140.0F}, .framebufferPosition = {200.0F, 140.0F}, .button = input::MouseButton::Right});
    backend.handlePointer({.kind = PointerEvent::Kind::Up, .position = {200.0F, 140.0F}, .framebufferPosition = {200.0F, 140.0F}, .button = input::MouseButton::Right});
    send(PointerEvent::Kind::Leave);
    frames(4);
    touch(PointerEvent::Kind::Down, {160.0F, 130.0F});
    touch(PointerEvent::Kind::Move, {161.0F, 131.0F});
    touch(PointerEvent::Kind::Up, {161.0F, 131.0F});
    frames(5);
    EXPECT_EQ(clicks, 2);
}

// A press and a release that come between two frames press in one frame and let go in the next, so the item clicks once and the components see the press.
TEST_F(BackendTest, SpreadsAPressAndAReleaseOfOneFrameOverTwoFrames) {
    int clicks = 0;
    // clang-format off
    const auto build = [&] {
        beginWindow("menu", {100.0F, 100.0F});
        clicks += ImGui::Button("Play", {200.0F, 60.0F}) ? 1 : 0;
        ImGui::End();
    };
    // clang-format on

    frame(build);
    send(PointerEvent::Kind::Move, {150.0F, 130.0F});
    frame(build);
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    send(PointerEvent::Kind::Up, {150.0F, 130.0F});
    frame(build);
    EXPECT_TRUE(backend.getPointer().hasBegun());
    EXPECT_FALSE(backend.getPointer().hasLifted());
    EXPECT_EQ(backend.getPointer().getButton().clicks, 1);
    frame(build);
    EXPECT_TRUE(backend.getPointer().hasLifted());
    EXPECT_EQ(clicks, 1);
}

// A press where the pointer only arrives, as the click of a pen or a remote desktop that moves and presses at once, lands in the frame after the pointer arrived, so the item under the pointer hovers first and takes the press.
TEST_F(BackendTest, HoversWhereAPressArrivesBeforeThePressLands) {
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame([] {});
    EXPECT_EQ(backend.getPointer().getPosition(), (math::Vec2{150.0F, 130.0F}));
    EXPECT_FALSE(backend.getPointer().isDown());
    frame([] {});
    EXPECT_TRUE(backend.getPointer().hasBegun());
}

// A left press with the Control key of a Mac reads as a right press in the pointer frame, as ImGui reads it, and lets go as a right press after the key went up.
TEST_F(BackendTest, ReadsALeftPressWithControlOfAMacAsARightPress) {
    // clang-format off
    const auto build = [this] {
        expectPointerAgreesWithImGui();
    };
    // clang-format on

    frame([] { ImGui::GetIO().ConfigMacOSXBehaviors = true; });
    send(PointerEvent::Kind::Move, {150.0F, 130.0F});
    frame(build);
    backend.handleKey({.key = input::Key::LeftControl, .modifiers = {.control = true}});
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame(build);
    EXPECT_TRUE(backend.getPointer().hasBegun(input::MouseButton::Right));
    EXPECT_FALSE(backend.getPointer().isDown(input::MouseButton::Left));
    backend.handleKey({.key = input::Key::LeftControl, .down = false});
    frame(build);
    send(PointerEvent::Kind::Up, {150.0F, 130.0F});
    frame(build);
    EXPECT_TRUE(backend.getPointer().hasLifted(input::MouseButton::Right));
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame(build);
    EXPECT_TRUE(backend.getPointer().hasBegun(input::MouseButton::Left));
}

// Frames that move, press and release the pointer as other frames did allocate nothing for its inputs.
TEST_F(BackendTest, AllocatesNothingForThePointerOnceWarm) {
    // clang-format off
    const auto build = [] {
        beginWindow("menu", {100.0F, 100.0F});
        ImGui::Button("Play", {200.0F, 60.0F});
        ImGui::End();
    };
    // Each frame moves the pointer, presses, moves it while pressed or lets go, as a person can.
    const auto frames = [&](int count) {
        constexpr std::array kKinds{PointerEvent::Kind::Move, PointerEvent::Kind::Down, PointerEvent::Kind::Move, PointerEvent::Kind::Up};
        for (int index = 0; index < count; ++index) {
            const math::Vec2 place{150.0F + static_cast<float>((index / 2) % 3), 130.0F};
            send(kKinds[static_cast<std::size_t>(index % 4)], place);
            frame(build);
        }
    };
    // clang-format on

    frames(20);
    const test::AllocationTracker tracker;
    frames(40);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::ui
