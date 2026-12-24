#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"

namespace haylen::text {

// Reads each input as the markup of a rich text, which an app may take from the messages of other people: it lays the text out in a narrow and in a wide block, moves its effects and its reveal, and draws it. Markup may fail only with the error of markup that the reader, the layout or an effect refuses, and what they take has every glyph, box, image and line at a finite place.
class RichTextFuzzer final {
  public:
    static void read(std::string_view markup) {
        static RichTextFuzzer* const fuzzer = new RichTextFuzzer();
        fuzzer->draw(markup);
    }

  private:
    static constexpr math::Vec2 kScreen{640.0F, 360.0F};
    static constexpr float kNarrow = 40.0F;
    static constexpr float kWide = 600.0F;
    static constexpr float kStep = 0.4F;

    // The device, the renderer and the font live for the whole run, which the process ends without destroying them.
    RichTextFuzzer() : jobs(&RichTextFuzzer::failJob), device(std::make_unique<gpu::NullDevice>(), jobs), composer(device, jobs), registry(std::make_shared<RichTextRegistry>()) {
        const std::span<const std::uint8_t> bytes = core::EmbeddedFiles::getDefaultFont();
        const auto font = std::make_shared<TrueTypeFont>(device, std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
        family = std::make_shared<FontFamily>(FontFamily::Faces{.regular = font});
        static_cast<void>(registry->addIcon("icon", {.texture = device.getWhiteTexture()}));
        viewport.update(kScreen, kScreen, viewport::ScalingPolicy::Fit);
        renderer.start(device, jobs, composer);
        composer.addSource(renderer);
    }

    // A failure of a job of the run stops the fuzzer with its message.
    static void failJob(const std::string& message) {
        throw std::runtime_error(message);
    }

    void draw(std::string_view markup) {
        composer.beginFrame(viewport, math::Color::black());
        renderer.beginScreen();
        try {
            RichText text(std::string(markup), makeOptions(), registry);
            check(text.getLayout(kNarrow));
            check(text.getLayout());
            text.update(kStep);
            check(text.getFrame());
            renderer.drawRichText(text, {});
        } catch (const std::invalid_argument&) {}

        composer.endFrame(false);
        device.collectGarbage();
    }

    // Names a family and an image that the text has, and none for any other name.
    [[nodiscard]] RichTextOptions makeOptions() const {
        RichTextOptions options{.family = family, .size = 24.0F, .maxWidth = kWide, .revealSpeed = 30.0F};
        // clang-format off
        options.fonts = [this](std::string_view name) {
            return name == "font" ? family : nullptr;
        };
        options.images = [this](std::string_view path) {
            return path == "image" ? device.getWhiteTexture() : graphics::Texture{};
        };
        // clang-format on
        return options;
    }

    static void check(const Layout& layout) {
        const auto finite = [](const auto& part) { return isFinite(part.rect); };
        const bool glyphs = std::ranges::all_of(layout.glyphs, [](const Layout::Glyph& glyph) { return glyph.position.isFinite() && glyph.size.isFinite(); });
        const bool lines = std::ranges::all_of(layout.lines, [](const Layout::Line& line) { return isFinite(line.box); });
        const bool characters = std::ranges::all_of(layout.characters, [](const Layout::Character& character) { return isFinite(character.box); });
        const bool parts = std::ranges::all_of(layout.boxes, finite) && std::ranges::all_of(layout.images, finite) && std::ranges::all_of(layout.links, finite) && std::ranges::all_of(layout.hints, finite);
        if (!glyphs || !lines || !characters || !parts || !layout.size.isFinite()) {
            std::cerr << "The layout of the markup holds a place that is no finite number.\n";
            std::abort();
        }
    }

    [[nodiscard]] static bool isFinite(const math::Rect2D& rect) noexcept {
        return rect.getPosition().isFinite() && rect.getSize().isFinite();
    }

    core::JobSystem jobs;
    graphics::Device device;
    graphics::FrameComposer composer;
    graphics2d::Renderer2D renderer;
    graphics::Viewport viewport;
    std::shared_ptr<RichTextRegistry> registry;
    std::shared_ptr<FontFamily> family;
};

} // namespace haylen::text

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::text::RichTextFuzzer::read({reinterpret_cast<const char*>(data), size});
    return 0;
}
