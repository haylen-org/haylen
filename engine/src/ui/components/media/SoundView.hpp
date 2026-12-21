#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::audio {
class Sound;
class Waveform;
} // namespace haylen::audio

namespace haylen::ui {

// Shows a sound file with its waveform and plays it, such as a file that a tool previews or a recording that the person checks. A button plays and pauses the sound, the playhead moves along the waveform as it plays, and a press or a drag on the waveform moves the playhead there, as the left and right keys do. The waveform measures on the task pool once the sound loaded, and the voice plays through the bus that the view names until the view stops drawing or its node ends.
class SoundView final : public Component {
  public:
    // Whether the sound plays, after the person pressed the button, the sound played to its end or the view stopped drawing.
    struct Toggled {
        static constexpr std::string_view kName = "play";

        bool playing = false;

        static void describe(core::TypeBuilder<Toggled>& type) {
            type.name("SoundViewToggled").category(core::TypeDescriptor::Category::Event).field<&Toggled::playing>("playing");
        }
    };

    // The time in seconds that the person moved the playhead to.
    struct Sought {
        static constexpr std::string_view kName = "seek";

        double position = 0.0;

        static void describe(core::TypeBuilder<Sought>& type) {
            type.name("SoundViewSought").category(core::TypeDescriptor::Category::Event).field<&Sought::position>("position");
        }
    };

    static void describe(KindBuilder<SoundView>& builder);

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
    // The button at the start of the view and the waveform after it.
    struct Parts {
        math::Rect2D button;
        math::Rect2D wave;
    };

    // The height of the view in control heights, the width and the gap of the bars of the waveform, and the share of the sound that a left or right key moves the playhead by.
    static constexpr float kHeightInControls = 1.5F;
    static constexpr float kBarWidth = 2.0F;
    static constexpr float kBarGap = 1.0F;
    static constexpr double kKeyShare = 0.05;

    [[nodiscard]] Parts getParts(const Context& context, const math::Rect2D& bounds) const;
    // The share of the sound from 0 to 1 at a point across the waveform, which grows toward the left in a right-to-left UI.
    [[nodiscard]] double toShare(const Context& context, const math::Rect2D& wave, float x) const noexcept;
    [[nodiscard]] float toPoint(const Context& context, const math::Rect2D& wave, double share) const noexcept;
    [[nodiscard]] double getShare() const noexcept;

    // Moves the playhead under a press on the waveform and tells whether the press holds it.
    [[nodiscard]] bool followSeek(Context& context, const Parts& parts);
    void seekTo(Context& context, double value);
    // Keeps the voice as the view asks: it starts, pauses and moves where the view does, and the view follows where it plays.
    void followVoice(Context& context, const audio::Sound& file, bool seeking);
    void stopVoice(Context& context);
    // Draws the bars of the waveform whose middles lie from `from` to `to` as shares of the sound.
    void paintBars(Painter& painter, const Context& context, const math::Rect2D& wave, double from, double to, math::Color color) const;
    // Writes seconds as minutes and seconds, such as `3:07`.
    static void appendClock(std::string& value, double seconds);
    static void paintButton(Painter& painter, const math::Rect2D& button, bool playing, math::Color fill, math::Color icon);

    std::string sound;
    std::string bus = "ui";
    bool playing = false;
    double position = 0.0;
    bool loop = false;
    TextValue text;

    // The sound that the voice plays, its length in seconds, the waveform that the paint was recorded with, and the place of the playhead that the voice last heard.
    std::string played;
    double duration = 0.0;
    std::shared_ptr<const audio::Waveform> painted;
    double heard = 0.0;
    audio::Mixer::VoiceId voice = 0;
    InteractionState buttonState{};
};

} // namespace haylen::ui
