#include <gtest/gtest.h>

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
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "platform/headless/HeadlessHost.hpp"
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

} // namespace haylen::ui
