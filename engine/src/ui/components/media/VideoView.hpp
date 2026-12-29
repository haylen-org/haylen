#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/media/MediaControls.hpp"

namespace haylen::graphics {
class Video;
}

namespace haylen::ui {

// Shows a video file and plays it with its sound, such as a clip that a tool previews or a trailer in a menu. The picture fits the view, and a bar of controls along its bottom holds a button that plays and pauses the video and a track that shows and moves the playhead, while a press on the picture plays and pauses it too. The decoder of the platform decodes the video ahead of the playback on the task pool, and the sound plays through the bus that the view names until the view stops drawing or its node ends. A video that the platform cannot decode shows the reason in the view.
class VideoView final : public Component {
  public:
    // How the picture fits the view: whole inside it, or filling it with what spills over hidden.
    enum class Fit : std::uint8_t {
        Contain,
        Cover,
    };

    // Whether the video plays, after the person pressed it or its button, the video played to its end or the view stopped drawing.
    struct Toggled {
        static constexpr std::string_view kName = "play";

        bool playing = false;

        static void describe(core::TypeBuilder<Toggled>& type) {
            type.name("VideoViewToggled").category(core::TypeDescriptor::Category::Event).field<&Toggled::playing>("playing");
        }
    };

    // The time in seconds that the person moved the playhead to.
    struct Sought {
        static constexpr std::string_view kName = "seek";

        double time = 0.0;

        static void describe(core::TypeBuilder<Sought>& type) {
            type.name("VideoViewSought").category(core::TypeDescriptor::Category::Event).field<&Sought::time>("time");
        }
    };

    // The video could not play, with its path, the code of `graphics::Video::getErrorCode` and the sentence of the reason.
    struct Failed {
        static constexpr std::string_view kName = "fail";

        std::string path;
        std::string code;
        std::string message;

        static void describe(core::TypeBuilder<Failed>& type) {
            type.name("VideoViewFailed").category(core::TypeDescriptor::Category::Event).field<&Failed::path>("path").field<&Failed::code>("code").field<&Failed::message>("message");
        }
    };

    VideoView() : Component(makeLeftToRightDefaults()) {}

    static void describe(KindBuilder<VideoView>& builder);

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context& context) override;

  private:
    // Where the picture draws, the part of the view above the controls that a press plays and pauses, the bar of controls along the bottom, the button at its start and the track after it.
    struct Parts {
        math::Rect2D picture;
        math::Rect2D screen;
        math::Rect2D bar;
        math::Rect2D button;
        math::Rect2D track;
    };

    // The share of the video that a left or right key moves the playhead by, the height of the track and the side of its knob.
    static constexpr double kKeyShare = 0.05;
    static constexpr float kTrackHeight = 4.0F;
    static constexpr float kKnobSize = 12.0F;

    [[nodiscard]] Parts getParts(const Context& context, const math::Rect2D& bounds) const;
    [[nodiscard]] double getShare() const noexcept;

    // Opens the video of the file that the view shows, once the file changed, and lets go of the one before it.
    void followFile(Context& context);
    // Moves the playhead under a press on the track and tells whether the press holds it.
    [[nodiscard]] bool followSeek(Context& context, const Parts& parts);
    void seekTo(Context& context, double value);
    void toggle(Context& context);
    // Keeps the video as the view asks: it plays, pauses and moves where the view does, and the view follows where it plays.
    void followVideo(Context& context, bool seeking);
    void closeVideo(Context& context);

    std::string video;
    std::string bus = "music";
    bool playing = false;
    double time = 0.0;
    bool loop = false;
    bool muted = false;
    double volume = 1.0;
    bool controls = true;
    Fit fit = Fit::Contain;
    TextValue text;

    // The video of the file that the view shows, its file, its texture and size that the paint was recorded with, and the place of the playhead that the video last heard.
    std::shared_ptr<graphics::Video> playback;
    std::string opened;
    graphics::Texture picture;
    math::Vec2 natural;
    double duration = 0.0;
    double heard = 0.0;

    // Whether the view let the video play in its last frame, so a video that stands at its end since then just played to it, and one that stood there plays again from the start.
    bool running = false;
    std::string failure;

    // Whether the view told its listeners that the video it shows arrived.
    bool loadTold = false;
    InteractionState buttonState{};
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::VideoView::Fit> : EnumTable<haylen::ui::VideoView::Fit> {
    static constexpr std::array<Entry, 2> kNames{{{"contain", Value::Contain}, {"cover", Value::Cover}}};
};

} // namespace haylen::core
