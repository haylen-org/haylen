#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/SidewaysScroll.hpp"

namespace haylen::ui {

class Painter;

// Tracks of clips and keys along a span of time under a ruler, with a playhead, such as the editor of an animation or of a sequence of sounds. A press or a drag on the ruler moves the playhead, the mouse drags a clip, either end of a clip or a key past the slop and a finger after a long press, and every drag snaps to the step of `snap`. The lanes scroll sideways under the wheel, the trackpad and a finger while `zoom` makes them longer than the timeline, and they fade along the edges past which they continue. The timeline takes the focus as one control: up and down pick the playhead or a clip or key in reading order, and left and right move what is picked by one step. Each change shows at once and reports an event, so the app keeps its own data in step.
class Timeline final : public Component {
  public:
    // The time the person moved the playhead to, in seconds.
    struct Seeked {
        static constexpr std::string_view kName = "seek";

        double time = 0.0;

        static void describe(core::TypeBuilder<Seeked>& type) {
            type.name("TimelineSeeked").category(core::TypeDescriptor::Category::Event).field<&Seeked::time>("time");
        }
    };

    // The clip that the person moved, the track it lies on now and where it starts.
    struct ClipMoved {
        static constexpr std::string_view kName = "moveClip";

        std::string clip;
        std::string track;
        double start = 0.0;

        static void describe(core::TypeBuilder<ClipMoved>& type) {
            type.name("TimelineClipMoved").category(core::TypeDescriptor::Category::Event).field<&ClipMoved::clip>("clip").field<&ClipMoved::track>("track").field<&ClipMoved::start>("start");
        }
    };

    // The clip that the person resized from one of its ends, with its new start and length.
    struct ClipResized {
        static constexpr std::string_view kName = "resizeClip";

        std::string clip;
        double start = 0.0;
        double length = 0.0;

        static void describe(core::TypeBuilder<ClipResized>& type) {
            type.name("TimelineClipResized").category(core::TypeDescriptor::Category::Event).field<&ClipResized::clip>("clip").field<&ClipResized::start>("start").field<&ClipResized::length>("length");
        }
    };

    // The key that the person moved along its track and its new time.
    struct KeyMoved {
        static constexpr std::string_view kName = "moveKey";

        std::string key;
        std::string track;
        double time = 0.0;

        static void describe(core::TypeBuilder<KeyMoved>& type) {
            type.name("TimelineKeyMoved").category(core::TypeDescriptor::Category::Event).field<&KeyMoved::key>("key").field<&KeyMoved::track>("track").field<&KeyMoved::time>("time");
        }
    };

    static constexpr std::size_t kMaxTracks = 256;
    static constexpr std::size_t kMaxItems = 10000;
    static constexpr double kMaxDuration = 1.0e6;
    static constexpr double kMaxZoom = 1000.0;

    Timeline() : Component(makeLeftToRightDefaults()) {}

    static void describe(KindBuilder<Timeline>& builder);

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    // Up from the playhead and down from the last clip or key leave the timeline, so the directions of a gamepad or a remote reach what lies around it.
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        if (direction == FocusDirection::Up) {
            return picked.has_value();
        }

        return direction != FocusDirection::Down || !lastPicked || picked != endPick;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    struct Clip {
        std::string id;
        double start = 0.0;
        double length = 0.0;
        TextValue text;
        std::optional<math::Color> color;
    };

    struct Key {
        std::string id;
        double time = 0.0;
        TextValue text;
    };

    struct Track {
        std::string id;
        TextValue text;
        std::vector<Clip> clips;
        std::vector<Key> keys;
    };

    // What a press holds: the body of a clip, one of its ends or a key, by its track and its place in the clips or keys of the track.
    enum class Grip : std::uint8_t {
        Clip,
        ClipStart,
        ClipEnd,
        Key,
    };

    struct Target {
        Grip grip = Grip::Clip;
        std::size_t track = 0;
        std::size_t index = 0;

        friend bool operator==(const Target&, const Target&) = default;
    };

    // A drag in progress, with the time under the pointer where it began and the values that it shows until the press ends.
    struct Drag {
        Target target;
        double grabbed = 0.0;
        std::size_t track = 0;
        double start = 0.0;
        double length = 0.0;
        bool moved = false;
    };

    // The colors that clips without a color of their own take in turn, track by track.
    static constexpr std::array<Theme::Color, 4> kPalette{Theme::Color::Accent, Theme::Color::Success, Theme::Color::Warning, Theme::Color::Information};

    // The steps of the ruler in seconds, of which it takes the first whose marks lie at least `kTickSpacing` apart.
    static constexpr std::array<double, 17> kTickSteps{0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 3600.0};
    static constexpr float kTickSpacing = 64.0F;
    static constexpr float kGripWidth = 8.0F;
    static constexpr std::size_t kFocusSteps = 100;

    // The share of the duration by which a clip may pass its end, which the rounding of its start and its length takes.
    static constexpr double kRounding = 1.0e-9;

    void readTracks(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeTracks(std::string_view name) const;
    void readClips(const PropertyReader& reader, std::string_view name, const core::Json& entry, Track& track) const;
    void readKeys(const PropertyReader& reader, std::string_view name, const core::Json& entry, Track& track) const;

    [[nodiscard]] float getRowHeight(Context& context) const;
    [[nodiscard]] math::Rect2D getRuler(Context& context, const math::Rect2D& bounds) const;
    [[nodiscard]] math::Rect2D getLanes(Context& context, const math::Rect2D& bounds) const;
    [[nodiscard]] math::Rect2D getRow(Context& context, const math::Rect2D& lanes, std::size_t track) const;
    [[nodiscard]] float getContentWidth(const math::Rect2D& lanes) const noexcept;
    [[nodiscard]] float toX(Context& context, const math::Rect2D& lanes, double time) const;
    [[nodiscard]] double toTime(Context& context, const math::Rect2D& lanes, float x) const;
    [[nodiscard]] double snapTime(double time) const noexcept;
    [[nodiscard]] double getStep() const noexcept;

    [[nodiscard]] const std::string& getItemId(const Target& target) const noexcept;
    [[nodiscard]] std::optional<Target> findItem(Grip grip, std::string_view itemId) const;
    [[nodiscard]] static Target toPicked(const Target& target) noexcept;
    [[nodiscard]] bool isDragged(const Target& target) const noexcept;

    // The track, the start and the length of a clip, or the track and the time of a key, as it shows, which a drag changes until it ends.
    [[nodiscard]] std::size_t getShownTrack(const Target& target) const noexcept;
    [[nodiscard]] double getShownStart(const Target& target) const noexcept;
    [[nodiscard]] double getShownLength(const Target& target) const noexcept;

    [[nodiscard]] math::Rect2D getClipRect(Context& context, const math::Rect2D& lanes, const Target& target) const;
    [[nodiscard]] math::Rect2D getKeyRect(Context& context, const math::Rect2D& lanes, const Target& target) const;
    [[nodiscard]] std::optional<Target> findTarget(Context& context, const math::Rect2D& lanes, math::Vec2 point) const;
    [[nodiscard]] std::vector<Target> listTargets() const;

    void followPan(Context& context, const math::Rect2D& lanes, const math::Rect2D& area);
    void followPress(Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes);
    void followDrag(Context& context, const math::Rect2D& lanes, math::Vec2 grabbed, math::Vec2 position);
    void finishDrag(Context& context);
    void followKeys(Context& context, FocusDirection direction);
    void moveTarget(Context& context, const Target& target, double by);
    void seek(Context& context, double value);
    void reveal(Context& context, const math::Rect2D& lanes, double start, double end);
    void describeParts(Context& context, const math::Rect2D& lanes);

    void paintRuler(Painter& painter, Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes);
    void paintTracks(Painter& painter, Context& context, const math::Rect2D& bounds, const math::Rect2D& lanes);
    void paintClip(Painter& painter, Context& context, const math::Rect2D& lanes, const Target& target);
    void paintKey(Painter& painter, Context& context, const math::Rect2D& lanes, const Target& target);
    void paintPlayhead(Painter& painter, Context& context, const math::Rect2D& ruler, const math::Rect2D& lanes);

    std::vector<Track> tracks;
    double duration = 10.0;
    double time = 0.0;
    double zoom = 1.0;
    double snap = 0.0;
    float labelWidth = 120.0F;
    TextValue text;

    // The zoom that the offset of the lanes was measured at, and how much the offset grows once the lanes take the length of a new zoom, so the time at the start of the lanes stays in place.
    double shownZoom = 1.0;
    double zoomScale = 1.0;

    SidewaysScroll pan;
    std::optional<Target> picked;

    // What down picked last, or nothing on tracks without clips and keys, and whether it got there.
    std::optional<Target> endPick;
    bool lastPicked = false;
    std::optional<Target> pressed;
    std::optional<Drag> drag;
    bool scrubbing = false;

    // Whether the timeline knows what the press of the pointer landed on.
    bool following = false;
    float paintedOffset = 0.0F;

    // Where the ruler and the lanes drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D drawnRuler;
    math::Rect2D drawnLanes;

    // The points of a key or of the handle of the playhead while they paint, whose storage the next recording reuses.
    std::vector<math::Vec2> points;
};

} // namespace haylen::ui
