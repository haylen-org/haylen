#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Tween.hpp"

namespace haylen::core {

// A tween that plays other tweens and callbacks at their places in time. It ends where its last item ends, also after a timeline inside it gains or loses items or the time scale of an item changes, while a timeline that completed stays completed. Appended items start a new step at the end, joined items run in parallel with the last step, and inserted items go at a time or a label. Timelines nest, repeat and turn back like any tween, and every tween inside renders from the timeline, so seeking and reversing a timeline moves everything in it.
class Timeline final : public Tween {
  public:
    // Where a stagger starts: from the first tween, from the last one or from the middle of the list outwards.
    enum class StaggerOrigin : std::uint8_t {
        Start,
        End,
        Center,
    };

    Timeline() = default;
    ~Timeline() override;

    // A tween joins a timeline before it starts, leaving the manager if it was playing there. Its delay pushes it further along the timeline.
    Timeline& append(std::shared_ptr<Tween> tween);
    Timeline& join(std::shared_ptr<Tween> tween);
    Timeline& insert(float at, std::shared_ptr<Tween> tween);
    Timeline& insert(std::string_view label, std::shared_ptr<Tween> tween);

    Timeline& appendInterval(float seconds);
    Timeline& appendCall(std::function<void()> call);
    Timeline& joinCall(std::function<void()> call);
    Timeline& insertCall(float at, std::function<void()> call);

    // Names a time, the end of the timeline by default, for `insert` and `seekLabel`.
    Timeline& addLabel(std::string name);
    Timeline& addLabel(std::string name, float at);
    [[nodiscard]] float getLabelTime(std::string_view name) const;
    void seekLabel(std::string_view name);

    // Appends the tweens as one step, each one starting `each` seconds after the previous one in the order the origin gives. It places none of them when one cannot join.
    Timeline& stagger(std::vector<std::shared_ptr<Tween>> tweens, float each, StaggerOrigin origin = StaggerOrigin::Start);

    [[nodiscard]] float getDuration() const noexcept override {
        return duration;
    }
    [[nodiscard]] std::size_t size() const noexcept;

  protected:
    void renderLoop(float loopTime, float previous, int loops, bool silent) override;
    void endChildren(bool timelineCompleted) override;
    bool cancelTarget(const Lifetime& target) override;
    void yieldTo(const PropertyTween& newer) override;
    void discard() noexcept override;

  private:
    friend class Tween;

    struct Child {
        std::shared_ptr<Tween> tween{};
        std::function<void()> call{};
        float start = 0.0F;

        // The time at which the item is over, which the timeline measures again when a duration changes.
        float end = 0.0F;
        int step = -1;
        bool removed = false;
    };

    // Guards the list of children while the timeline walks it, so tweens that leave during the walk are only erased once it ends.
    class WalkGuard final {
      public:
        explicit WalkGuard(Timeline& owner) noexcept;
        ~WalkGuard();

        WalkGuard(const WalkGuard&) = delete;
        WalkGuard& operator=(const WalkGuard&) = delete;

      private:
        Timeline& timeline;
    };

    // Throws unless the tween can join this timeline.
    void requireJoinable(const std::shared_ptr<Tween>& tween) const;
    static void requireTime(float at);
    static void requireCall(const std::function<void()>& call);
    void place(std::shared_ptr<Tween> tween, float at, int step);
    void placeCall(std::function<void()> call, float at, int step);
    void remove(const Tween& child);
    void compact();
    void updateDuration();
    [[nodiscard]] static float getExtent(const Tween& tween) noexcept;

    std::vector<Child> children;
    std::vector<float> stepEnds;
    std::map<std::string, float, std::less<>> labels;
    float duration = 0.0F;
    float lastStepStart = 0.0F;
    int walking = 0;
};

template <> struct EnumNames<Timeline::StaggerOrigin> : EnumTable<Timeline::StaggerOrigin> {
    static constexpr std::array<Entry, 3> kNames{{{"start", Value::Start}, {"end", Value::End}, {"center", Value::Center}}};
};

} // namespace haylen::core
