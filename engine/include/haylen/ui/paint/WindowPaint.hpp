#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"

namespace haylen::ui {

// The paint that the GUIs record into the windows of Dear ImGui they draw in, which keep only the ids, the focus and the stacking of what the GUIs draw, so a GUI paints nothing into the draw list of its window. Each window keeps its commands in the order the GUIs recorded them, each with the clip of the window at that point and the indices that ImGui had drawn into the window, and a frame replays them where the window stacks, between the triangles that ImGui draws there itself, such as the text of an immediate window under its scroll bars. The storage of the windows and their commands is reused by the next frames, so a frame that records what the frame before recorded allocates nothing.
class WindowPaint final {
  public:
    // What a command does: replay a segment of a draw list, fade or group what follows until its pop, or clip it by the clip of an effect.
    enum class Kind : std::uint8_t {
        Segment,
        PushFade,
        PopFade,
        PushGroup,
        PopGroup,
        PushEffectClip,
        PopEffectClip,
    };

    // A command with the place of its segment, fade or effect among those of the frame, the clip of the window where it was recorded, in UI coordinates, and the count of the indices that ImGui had drawn into the window then, which draw before it.
    struct Command {
        Kind kind = Kind::Segment;
        std::size_t index = 0;
        math::Rect2D clip{};
        std::size_t meshEnd = 0;
    };

    // Forgets the commands of the last frame and the windows that recorded none in it, which ImGui may have dropped since.
    void beginFrame() noexcept;

    // Adds a command to the window that the draw list belongs to, which names the window and is never read.
    void record(const void* window, const Command& command);

    // The commands of the window that the draw list belongs to in this frame, or none when its GUIs recorded none.
    [[nodiscard]] std::span<const Command> find(const void* window) const noexcept;

  private:
    struct Window {
        const void* key = nullptr;
        std::vector<Command> commands;
    };

    std::vector<Window> windows;
};

} // namespace haylen::ui
