#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace haylen::animation {

// The clips that an animator crossfades out of, the oldest first, each with the `progress` of the fade that brings in the clip after it, which for the newest one is the clip that plays. The pose is the oldest clip with each clip after it blended over it by its fade, so a crossfade that starts while others go on takes over from the pose that shows, and a clip leaves for good once the fade over it or over a later one ends. An animator keeps at most `kMaxCount` of them, so one that starts a crossfade in every update samples no more clips than that.
template <typename Clip> class LeavingClips final {
  public:
    static constexpr std::size_t kMaxCount = 8;

    // The part of the pose that a clip holds, and the share by which it moves a value that the clips after it blended already toward its own.
    struct Part {
        float weight = 0.0F;
        float share = 0.0F;
    };

    [[nodiscard]] bool isEmpty() const noexcept {
        return clips.empty();
    }
    [[nodiscard]] std::vector<Clip>& getClips() noexcept {
        return clips;
    }
    [[nodiscard]] const std::vector<Clip>& getClips() const noexcept {
        return clips;
    }

    // The share of the clip after the one of the index. An easing that goes past its ends does so only while one crossfade goes on, since the shares of several ones have to add up to one.
    [[nodiscard]] float getMix(std::size_t index) const noexcept {
        const float mix = clips[index].progress.getMix();
        return clips.size() == 1 ? mix : std::clamp(mix, 0.0F, 1.0F);
    }

    // The part of the pose that the playing clip holds.
    [[nodiscard]] float getPlayingWeight() const noexcept {
        return clips.empty() ? 1.0F : getMix(clips.size() - 1);
    }

    // Calls the visitor with each clip and its part, the newest first.
    template <typename Visitor> void visit(Visitor&& visitor) const {
        float covered = getPlayingWeight();
        float left = 1.0F - covered;
        for (std::size_t index = clips.size(); index-- > 0;) {
            const float weight = index > 0 ? left * getMix(index - 1) : left;
            covered += weight;
            left -= weight;
            visitor(clips[index], Part{.weight = weight, .share = covered > 0.0F ? weight / covered : 0.0F});
        }
    }

    // Adds the clip that leaves now. When that is one too many, it takes out the clip that holds the least of the pose and hands it back, and the clip before it goes on under the fade of the one that went.
    std::optional<Clip> add(Clip clip) {
        clips.push_back(std::move(clip));
        if (clips.size() <= kMaxCount) {
            return std::nullopt;
        }

        const std::size_t faintest = findFaintest();
        std::optional<Clip> taken(std::move(clips[faintest]));
        if (faintest > 0) {
            clips[faintest - 1].progress = taken->progress;
        }

        clips.erase(clips.begin() + static_cast<std::ptrdiff_t>(faintest));
        return taken;
    }

    // Moves every fade on, and returns how many of the oldest clips left the pose for good, which the caller takes out.
    [[nodiscard]] std::size_t advance(float seconds) noexcept {
        std::size_t gone = 0;
        for (std::size_t index = 0; index < clips.size(); ++index) {
            clips[index].progress.elapsed += seconds;
            gone = clips[index].progress.isOver() ? index + 1 : gone;
        }

        return gone;
    }

    void removeOldest(std::size_t count) {
        clips.erase(clips.begin(), clips.begin() + static_cast<std::ptrdiff_t>(count));
    }
    void clear() noexcept {
        clips.clear();
    }

  private:
    [[nodiscard]] std::size_t findFaintest() const {
        std::size_t faintest = 0;
        float least = 0.0F;
        std::size_t index = clips.size();
        // clang-format off
        visit([&](const Clip&, Part part) {
            --index;
            if (index + 1 == clips.size() || part.weight < least) {
                faintest = index;
                least = part.weight;
            }
        });
        // clang-format on
        return faintest;
    }

    std::vector<Clip> clips;
};

} // namespace haylen::animation
